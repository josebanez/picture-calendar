// Pictures on the microSD card, one file each: /calendar/<name>.bin, raw
// panel color indices, already sized and dithered by the browser
// (page.h). Other files on the card are left alone. Deliberately no
// Arduino FS types here -- see provisioning.cpp's comment on the
// TFT_eSPI/FS.h clash.
#pragma once

#include <Arduino.h>

#include <vector>

class SPIClass;

namespace images {

constexpr int MAX_IMAGES = 500;
constexpr const char *UPLOAD_TMP = "/calendar/upload.tmp";
// A small JPEG preview made by the browser, beside the picture:
// /calendar/<name>.jpg. Only the settings page's gallery uses it.
constexpr const char *THUMB_TMP = "/calendar/thumb.tmp";
constexpr size_t MAX_THUMB_BYTES = 200000;

// Mounts the card if it isn't already. `spi` is the display's bus, which
// the card shares, so the display must have been started first. False
// with no usable card.
bool begin(SPIClass &spi);
// Unmounts and powers the card down.
void end();
bool ready();
// Pictures that fit the current orientation, sorted, no extension.
std::vector<String> list();
// True if there is any picture file at all, whatever its size.
bool any();
bool validName(const String &name); // 1-32 of A-Z a-z 0-9 _ -
String path(const String &name);
String thumbPath(const String &name);
bool exists(const String &name);
bool remove(const String &name);
// The picture on the screen, "" if none. Kept through deep sleep.
String shown();
void setShown(const String &name);
// Room for one more picture.
bool hasSpace();
// Fills `buffer` (the layout's imageBytes()) with the picture.
bool load(const String &name, uint8_t *buffer);

} // namespace images
