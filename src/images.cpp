#include <FS.h>
#include <SD.h>
#include <SPI.h>

#include <algorithm>

#include "config.h"
#include "images.h"
#include "settings.h"

namespace images {
namespace {

bool mounted = false;
RTC_DATA_ATTR char shownName[33] = ""; // validName() allows 32

// A portrait picture of any size ever used.
bool portraitSize(size_t size) {
  for (size_t old : OLD_PORTRAIT_BYTES)
    if (size == old)
      return true;
  return size == PORTRAIT.imageBytes();
}

// A picture that can be shown in the current orientation.
bool rightSize(size_t size) {
  return settings::rotation() ? size == LANDSCAPE.imageBytes() ||
                                    size == OLD_LANDSCAPE_BYTES
                              : portraitSize(size);
}

} // namespace

bool begin(SPIClass &spi) {
  if (mounted)
    return true;
  pinMode(SD_ENABLE_PIN, OUTPUT);
  digitalWrite(SD_ENABLE_PIN, HIGH);
  pinMode(SD_DETECT_PIN, INPUT_PULLUP);
  delay(50);
  if (digitalRead(SD_DETECT_PIN) != LOW) {
    Serial.println("Images: no microSD card.");
    return false;
  }
  // As in Seeed's E1004 SD example: restart the bus the display set up.
  spi.end();
  spi.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, -1);
  if (!SD.begin(SD_CS_PIN, spi)) { // never formats
    Serial.println("Images: could not read the microSD card.");
    return false;
  }
  SD.mkdir("/calendar");
  SD.remove(UPLOAD_TMP); // left over from an interrupted upload
  SD.remove(THUMB_TMP);
  mounted = true;
  return true;
}

void end() {
  if (mounted)
    SD.end();
  mounted = false;
}

bool ready() { return mounted; }

bool validName(const String &name) {
  if (name.length() < 1 || name.length() > 32)
    return false;
  for (size_t i = 0; i < name.length(); i++) {
    char c = name[i];
    if (!isalnum((unsigned char)c) && c != '_' && c != '-')
      return false;
  }
  return true;
}

String path(const String &name) { return "/calendar/" + name + ".bin"; }
String thumbPath(const String &name) { return "/calendar/" + name + ".jpg"; }

std::vector<String> list() {
  std::vector<String> names;
  if (!mounted)
    return names;
  File dir = SD.open("/calendar");
  if (!dir)
    return names;
  for (File f = dir.openNextFile(); f && names.size() < MAX_IMAGES;
       f = dir.openNextFile()) {
    String file = f.name();
    if (!file.endsWith(".bin") || !rightSize(f.size()))
      continue;
    String name = file.substring(0, file.length() - 4);
    // Skips anything copied on by hand with a name the page can't handle.
    if (validName(name))
      names.push_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

bool any() {
  if (!mounted)
    return false;
  File dir = SD.open("/calendar");
  if (!dir)
    return false;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String file = f.name();
    // Not the "._name" files macOS leaves behind.
    if (file.endsWith(".bin") && !file.startsWith("."))
      return true;
  }
  return false;
}

bool exists(const String &name) {
  return mounted && validName(name) && SD.exists(path(name));
}

bool remove(const String &name) {
  if (!exists(name))
    return false;
  SD.remove(thumbPath(name)); // may not exist
  return SD.remove(path(name));
}

String shown() { return shownName; }

void setShown(const String &name) {
  strlcpy(shownName, name.c_str(), sizeof(shownName));
}

bool hasSpace() {
  return mounted && list().size() < MAX_IMAGES &&
         SD.totalBytes() - SD.usedBytes() >
             settings::layout().imageBytes() + 65536;
}

bool load(const String &name, uint8_t *buffer) {
  if (!exists(name))
    return false;
  File f = SD.open(path(name), FILE_READ);
  if (!f)
    return false;
  size_t size = f.size();
  if (!rightSize(size))
    return false;
  size_t full = settings::layout().imageBytes();
  memset(buffer, 0, full); // 0 is white
  return f.read(buffer + (full - size) / 2, size) == size;
}

} // namespace images
