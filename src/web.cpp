// FS.h before anything else -- see provisioning.cpp.
#include <FS.h>
#include <SD.h>
#include <SHA2Builder.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "images.h"
#include "page.h"
#include "schedule.h"
#include "settings.h"
#include "web.h"

namespace web {
namespace {

WebServer server(80);
bool redraw = false;
bool activity = false;

struct Zone {
  const char *label;
  const char *tz;
};
constexpr Zone ZONES[] = {
    {"Eastern (New York)", "EST5EDT,M3.2.0,M11.1.0"},
    {"Central (Chicago)", "CST6CDT,M3.2.0,M11.1.0"},
    {"Mountain (Denver)", "MST7MDT,M3.2.0,M11.1.0"},
    {"Arizona (Phoenix)", "MST7"},
    {"Pacific (Los Angeles)", "PST8PDT,M3.2.0,M11.1.0"},
    {"Alaska (Anchorage)", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Hawaii (Honolulu)", "HST10"},
    {"UK and Ireland (London, Dublin)", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Portugal (Lisbon)", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Central Europe (Copenhagen, Madrid, Paris, Berlin, Rome)",
     "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Eastern Europe (Helsinki, Athens, Kyiv)", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Turkey (Istanbul)", "<+03>-3"},
    {"Mexico City", "CST6"},
    {"Buenos Aires", "<-03>3"},
    {"Philippines (Manila)", "PST-8"},
};

RTC_DATA_ATTR char randomPassword[9] = "";

bool authenticated() {
  return server.authenticate([](HTTPAuthMethod, String, String[]) {
    return new String(password());
  });
}

// Blocks cross-site posts: the browser must say the request came from
// this device's own page.
bool sameOrigin() {
  String host = server.hostHeader();
  return !host.isEmpty() && server.header("Origin") == "http://" + host;
}

// Login check for every request; `post` also requires same origin.
bool allowed(bool post) {
  if (!authenticated()) {
    server.requestAuthentication(BASIC_AUTH, "PictureCalendar",
                                 "Password required.");
    return false;
  }
  if (post && !sameOrigin()) {
    server.send(403, "text/plain", "Refused: cross-site request.");
    return false;
  }
  activity = true;
  return true;
}

void handleRoot() {
  if (allowed(false)) {
    // Always fetch the page afresh, so a firmware update shows at once.
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", PAGE_HTML);
  }
}

// Names are limited to [A-Za-z0-9_-] and the zones are constants, so
// neither needs JSON escaping.
void handleState() {
  if (!allowed(false))
    return;
  std::vector<String> names = images::list();
  int count = names.size();
  String json = String("{\"card\":") + (images::ready() ? "true" : "false") +
                ",\"images\":[";
  for (int i = 0; i < count; i++)
    json += String(i ? "," : "") + "\"" + names[i] + "\"";
  String kept = settings::keptImage();
  json += "],\"kept\":\"" + (images::exists(kept) ? kept : "") + "\"";
  const Layout &layout = settings::layout();
  if (images::ready())
    json += ",\"total\":" + String((uint64_t)SD.totalBytes()) +
            ",\"used\":" + String((uint64_t)SD.usedBytes());
  json += ",\"rotation\":" + String(settings::rotation());
  json += ",\"width\":" + String(layout.imageWidth);
  json += ",\"height\":" + String(layout.imageHeight);
  json += String(",\"locked\":") + (images::any() ? "true" : "false");
  json += ",\"pictureHours\":" + String(settings::pictureHours());
  json += ",\"refresh\":" + String(settings::refreshMinutes());
  json += String(",\"screenOff\":") +
          (settings::screenOffEnabled() ? "true" : "false");
  json += ",\"start\":" + String(settings::screenOffStartHour());
  json += ",\"end\":" + String(settings::screenOffEndHour());
  json += String(",\"climate\":") +
          (settings::showClimate() ? "true" : "false");
  json += ",\"awake\":" + String(settings::awakeMinutes());
  json += ",\"clockBattery\":" + String((int)settings::clockBattery());
  json += ",\"clockChecked\":" + String(settings::clockBatteryCheckedAt());
  json += ",\"lang\":" + String(settings::language());
  json += String(",\"qr\":") + (settings::showQr() ? "true" : "false");
  json += String(",\"unit\":\"") + (settings::fahrenheit() ? "F" : "C") + "\"";
  String tz = settings::timezone();
  String current;
  json += ",\"zones\":[";
  bool first = true;
  for (const Zone &z : ZONES) {
    json += String(first ? "" : ",") + "[\"" + z.label + "\",\"" + z.tz + "\"]";
    first = false;
    if (tz == z.tz)
      current = tz;
  }
  json += "],\"tz\":\"" + current + "\"}";
  server.send(200, "application/json", json);
}

// The picture-change period now; 0 without a valid time, as in main.cpp.
long currentSlot() {
  time_t t = time(nullptr);
  if (t < 1700000000)
    return 0;
  struct tm now;
  localtime_r(&t, &now);
  return schedule::pictureSlot(now, settings::pictureHours());
}

// Makes it `name`'s turn now; later pictures follow on from it.
void setTurn(const String &name) {
  std::vector<String> names = images::list();
  int count = names.size();
  long slot = currentSlot();
  for (int i = 0; i < count; i++)
    if (names[i].equalsIgnoreCase(name)) // as the card does
      settings::setPictureOffset((i - slot % count + count) % count);
}

void jumpTo(const String &name) {
  setTurn(name);
  settings::setKeptImage("");
}

// Turns go by position in the sorted list, so adding or deleting pictures
// would change whose turn it is. Take this before the change, and give it to
// keepTurn() afterwards.
struct Turn {
  std::vector<String> names;
  int current = 0;
};

Turn takeTurn() {
  Turn turn;
  turn.names = images::list();
  int count = turn.names.size();
  if (count == 0)
    return turn;
  turn.current = (currentSlot() + settings::pictureOffset()) % count;
  String kept = settings::keptImage();
  for (int i = 0; i < count; i++)
    if (turn.names[i] == kept)
      turn.current = i;
  return turn;
}

// Leaves the turn with the same picture, or, if that one is gone, with the
// next one that is still there.
void keepTurn(const Turn &turn) {
  int count = turn.names.size();
  for (int i = 0; i < count; i++) {
    const String &name = turn.names[(turn.current + i) % count];
    if (images::exists(name))
      return setTurn(name);
  }
}

// Upload state: handleUploadData() streams the file, handleUploadDone()
// answers once it's all in.
File uploadFile;
String uploadName;
String uploadError;
bool uploadOk = false;
size_t uploadSize = 0;

void failUpload(const char *why) {
  uploadError = why;
  if (uploadFile)
    uploadFile.close();
  SD.remove(images::UPLOAD_TMP);
}

// The preview that comes with a picture (a "<name>.jpg" part sent before its
// "<name>.bin"), or on its own to /thumb. It waits in THUMB_TMP until the
// picture is saved, or the request ends.
File thumbFile;
String thumbName;
String thumbError;
bool thumbOk = false;
size_t thumbSize = 0;

void thumbFailed(const char *why) {
  thumbError = why;
  Serial.printf("Preview of %s not saved: %s\n", thumbName.c_str(), why);
}

void dropThumb() {
  if (thumbFile)
    thumbFile.close();
  SD.remove(images::THUMB_TMP);
  thumbOk = false;
}

bool saveThumb(const String &name) {
  if (!thumbOk || thumbName != name || !images::exists(name))
    return false;
  thumbOk = false;
  SD.remove(images::thumbPath(name));
  bool ok = SD.rename(images::THUMB_TMP, images::thumbPath(name));
  if (!ok)
    Serial.printf("Preview of %s: rename failed\n", name.c_str());
  return ok;
}

void handleThumbData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    dropThumb();
    thumbError = "";
    thumbSize = 0;
    if (!authenticated() || !sameOrigin()) {
      thumbFailed("Refused.");
      return;
    }
    thumbName = up.filename;
    if (thumbName.endsWith(".jpg"))
      thumbName.remove(thumbName.length() - 4);
    if (!images::validName(thumbName) || !images::ready()) {
      thumbFailed("Bad preview name or no card.");
      return;
    }
    thumbFile = SD.open(images::THUMB_TMP, FILE_WRITE);
    if (!thumbFile)
      thumbFailed("Could not write to storage.");
    return;
  }
  if (thumbError.length())
    return;
  if (up.status == UPLOAD_FILE_WRITE) {
    thumbSize += up.currentSize;
    if (thumbSize > images::MAX_THUMB_BYTES ||
        thumbFile.write(up.buf, up.currentSize) != up.currentSize) {
      thumbFailed("Preview too large or storage full.");
      dropThumb();
    }
  } else if (up.status == UPLOAD_FILE_END) {
    thumbFile.close();
    thumbOk = thumbSize > 0;
    Serial.printf("Preview of %s received: %u bytes\n", thumbName.c_str(),
                  (unsigned)thumbSize);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    dropThumb();
  }
}

void handleUploadData() {
  HTTPUpload &up = server.upload();
  if (up.filename.endsWith(".jpg"))
    return handleThumbData();
  if (up.status == UPLOAD_FILE_START) {
    uploadOk = false;
    uploadError = "";
    uploadSize = 0;
    // Checked here too: the body arrives before the route handler runs.
    if (!authenticated() || !sameOrigin()) {
      uploadError = "Refused.";
      return;
    }
    uploadName = up.filename;
    if (uploadName.endsWith(".bin"))
      uploadName.remove(uploadName.length() - 4);
    if (!images::validName(uploadName))
      return failUpload("Bad picture name.");
    if (!images::ready())
      return failUpload("No microSD card. Insert one and press refresh.");
    if (!images::exists(uploadName) && !images::hasSpace())
      return failUpload("No room left. Delete a picture first.");
    uploadFile = SD.open(images::UPLOAD_TMP, FILE_WRITE);
    if (!uploadFile)
      failUpload("Could not write to storage.");
    return;
  }
  if (uploadError.length())
    return;
  if (up.status == UPLOAD_FILE_WRITE) {
    uploadSize += up.currentSize;
    if (uploadSize > settings::layout().imageBytes() ||
        uploadFile.write(up.buf, up.currentSize) != up.currentSize)
      failUpload("Could not save the picture (too large or storage full).");
  } else if (up.status == UPLOAD_FILE_END) {
    uploadFile.close();
    if (uploadSize != settings::layout().imageBytes())
      return failUpload("Wrong picture size. Reload the page and try again.");
    Turn turn = takeTurn();
    // FAT's rename() won't replace, so remove any picture of this name.
    images::remove(uploadName);
    if (!SD.rename(images::UPLOAD_TMP, images::path(uploadName)))
      return failUpload("Could not save the picture.");
    if (settings::keptImage().equalsIgnoreCase(uploadName))
      settings::setKeptImage(uploadName);
    keepTurn(turn);
    // Replaced the picture on the screen: show the new one.
    if (images::shown().equalsIgnoreCase(uploadName))
      redraw = true;
    saveThumb(uploadName); // best effort; the page can make it later
    uploadOk = true;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    failUpload("Upload was interrupted.");
  }
}

void handleUploadDone() {
  dropThumb(); // one that didn't belong to a saved picture
  if (!allowed(true))
    return;
  if (!uploadOk) {
    server.send(400, "text/plain",
                uploadError.length() ? uploadError : "No picture received.");
    return;
  }
  uploadOk = false;
  server.send(200, "text/plain", "OK");
}

// A preview on its own, for a picture that has none yet.
void handleThumbDone() {
  bool ok = saveThumb(thumbName);
  dropThumb();
  if (!allowed(true))
    return;
  if (!ok) {
    server.send(400, "text/plain", thumbError.length() ? thumbError : "No preview saved.");
    return;
  }
  server.send(200, "text/plain", "OK");
}

// Streams one picture file's preview or pixels to the page.
void sendFile(const String &path, const char *type, bool cache) {
  File f = SD.open(path, FILE_READ);
  if (!f) {
    server.send(404, "text/plain", "Not found.");
    return;
  }
  if (cache)
    server.sendHeader("Cache-Control", "private, max-age=3600");
  server.streamFile(f, type);
  f.close();
}

void handleThumbGet() {
  if (!allowed(false))
    return;
  String name = server.arg("name");
  if (!images::exists(name)) {
    server.send(404, "text/plain", "No such picture.");
    return;
  }
  sendFile(images::thumbPath(name), "image/jpeg", true);
}

void handleRaw() {
  if (!allowed(false))
    return;
  String name = server.arg("name");
  if (!images::exists(name)) {
    server.send(404, "text/plain", "No such picture.");
    return;
  }
  sendFile(images::path(name), "application/octet-stream", false);
}

// name + keep=1: always show it. name alone: show it now, then carry on.
// Neither: go back to taking turns.
void handleShow() {
  if (!allowed(true))
    return;
  String name = server.arg("name");
  if (name.length() && !images::exists(name)) {
    server.send(404, "text/plain", "No such picture.");
    return;
  }
  if (name.length() && server.arg("keep") != "1")
    jumpTo(name);
  else
    settings::setKeptImage(name);
  redraw = true;
  server.send(200, "text/plain", "OK");
}

void handleSchedule() {
  if (!allowed(true))
    return;
  if (server.hasArg("pictureHours"))
    settings::setPictureHours(server.arg("pictureHours").toInt());
  if (server.hasArg("refresh"))
    settings::setRefreshMinutes(server.arg("refresh").toInt());
  // An unchecked box is simply absent.
  settings::setScreenOffEnabled(server.hasArg("screenOff"));
  if (server.hasArg("start"))
    settings::setScreenOffStartHour(server.arg("start").toInt());
  if (server.hasArg("end"))
    settings::setScreenOffEndHour(server.arg("end").toInt());
  redraw = true;
  server.send(200, "text/plain", "OK");
}

// One or more "name" fields. Redraws only if the picture on the screen is
// one of them.
void handleDelete() {
  if (!allowed(true))
    return;
  Turn turn = takeTurn();
  String onScreen = images::shown();
  int asked = 0, deleted = 0;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) != "name")
      continue;
    asked++;
    String name = server.arg(i);
    if (!images::remove(name))
      continue;
    deleted++;
    if (name == onScreen)
      redraw = true;
    if (settings::keptImage() == name)
      settings::setKeptImage("");
  }
  if (deleted)
    keepTurn(turn);
  if (asked == 0 || deleted < asked) {
    server.send(404, "text/plain",
                "Deleted " + String(deleted) + " of " + String(asked) +
                    ". The rest could not be deleted.");
    return;
  }
  server.send(200, "text/plain", "OK");
}

void handleOrientation() {
  if (!allowed(true))
    return;
  String value = server.arg("rotation");
  if (value != "0" && value != "1" && value != "3") {
    server.send(400, "text/plain", "Unknown orientation.");
    return;
  }
  int rotation = value.toInt();
  // Turning a landscape screen the other way up keeps the picture size;
  // portrait <-> landscape doesn't, so needs an empty card.
  if ((rotation == 0) != (settings::rotation() == 0)) {
    if (!images::ready()) {
      server.send(409, "text/plain",
                  "No readable microSD card, so pictures can't be checked.");
      return;
    }
    if (images::any()) {
      server.send(409, "text/plain", "Delete all pictures first.");
      return;
    }
    settings::setKeptImage("");
  }
  settings::setRotation(rotation);
  redraw = true;
  server.send(200, "text/plain", "OK");
}

void handleClimate() {
  if (!allowed(true))
    return;
  String unit = server.arg("unit");
  if (unit != "F" && unit != "C") {
    server.send(400, "text/plain", "Unknown temperature unit.");
    return;
  }
  // An unchecked box is simply absent.
  settings::setShowClimate(server.hasArg("climate"));
  settings::setFahrenheit(unit == "F");
  redraw = true;
  server.send(200, "text/plain", "OK");
}

void handleQr() {
  if (!allowed(true))
    return;
  settings::setShowQr(server.arg("qr") == "1");
  redraw = true;
  server.send(200, "text/plain", "OK");
}

void handleLanguage() {
  if (!allowed(true))
    return;
  String v = server.arg("lang");
  if (v != "0" && v != "1" && v != "2" && v != "3" && v != "4") {
    server.send(400, "text/plain", "Unknown language.");
    return;
  }
  settings::setLanguage(v.toInt());
  redraw = true;
  server.send(200, "text/plain", "OK");
}

void handleAwake() {
  if (!allowed(true))
    return;
  String v = server.arg("awake");
  if (v != "5" && v != "30") {
    server.send(400, "text/plain", "Unknown value.");
    return;
  }
  settings::setAwakeMinutes(v.toInt()); // no redraw; the window restarts
  server.send(200, "text/plain", "OK");
}

void handleTimezone() {
  if (!allowed(true))
    return;
  for (const Zone &z : ZONES) {
    if (server.arg("tz") == z.tz) {
      settings::setTimezone(z.tz);
      redraw = true;
      server.send(200, "text/plain", "OK");
      return;
    }
  }
  server.send(400, "text/plain", "Unknown time zone.");
}

// Firmware update. The file is written to the spare app slot and only
// switched to if its SHA-256 matches.
bool updateAccepted = false;
String updateError;
String expectedSha256;
SHA256Builder updateHash;

bool isSha256Hex(const String &s) {
  if (s.length() != 64)
    return false;
  for (size_t i = 0; i < s.length(); i++)
    if (!isxdigit((unsigned char)s[i]))
      return false;
  return true;
}

void handleUpdatePage() {
  if (allowed(false))
    server.send_P(200, "text/html", UPDATE_HTML);
}

void handleUpdateData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateError = "";
    // Checked here too: the body arrives before the route handler runs.
    updateAccepted = authenticated() && sameOrigin();
    if (!updateAccepted)
      return;
    expectedSha256 = server.arg("sha256"); // sent before the file
    expectedSha256.trim();
    expectedSha256.toLowerCase();
    if (!isSha256Hex(expectedSha256)) {
      updateError = "The SHA-256 must be 64 hex characters.";
      return;
    }
    // A firmware still on trial can't be replaced; reaching this point
    // shows it works.
    esp_ota_mark_app_valid_cancel_rollback();
    updateHash.begin();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN))
      updateError = Update.errorString();
    return;
  }
  // Keep draining after a failure, just don't act on it.
  if (!updateAccepted || updateError.length())
    return;
  if (up.status == UPLOAD_FILE_WRITE) {
    updateHash.add(up.buf, up.currentSize);
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      updateError = Update.errorString();
      Update.abort();
    }
  } else if (up.status == UPLOAD_FILE_END) {
    updateHash.calculate();
    String actual = updateHash.toString();
    actual.toLowerCase();
    if (actual != expectedSha256) {
      updateError = "SHA-256 mismatch: the file is damaged, incomplete, or "
                    "not the one you meant.";
      Update.abort();
    } else if (!Update.end(true)) {
      updateError = Update.errorString();
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    updateError = "Upload was interrupted.";
    Update.abort();
  }
}

void handleUpdateDone() {
  if (!allowed(true)) {
    updateAccepted = false;
    return;
  }
  // A post with no file part never reaches handleUpdateData().
  if (!updateAccepted || (updateError.isEmpty() && !Update.isFinished()))
    updateError = "No firmware file was received.";
  updateAccepted = false;
  server.sendHeader("Connection", "close");
  if (updateError.length()) {
    Serial.printf("Firmware update failed: %s\n", updateError.c_str());
    server.send(400, "text/plain",
                "Update failed: " + updateError +
                    " The current firmware is still installed.");
    return;
  }
  Serial.println("Firmware update installed -- restarting.");
  server.send(200, "text/plain",
              "Update installed. Restarting now; the screen redraws in about "
              "a minute. A random password will have changed: read the new "
              "one from the screen.");
  delay(500); // let the response go out
  ESP.restart();
}

} // namespace

void begin() {
  static const char *headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/state", HTTP_GET, handleState);
  server.on("/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/thumb", HTTP_GET, handleThumbGet);
  server.on("/thumb", HTTP_POST, handleThumbDone, handleThumbData);
  server.on("/raw", HTTP_GET, handleRaw);
  server.on("/show", HTTP_POST, handleShow);
  server.on("/delete", HTTP_POST, handleDelete);
  server.on("/schedule", HTTP_POST, handleSchedule);
  server.on("/climate", HTTP_POST, handleClimate);
  server.on("/qr", HTTP_POST, handleQr);
  server.on("/language", HTTP_POST, handleLanguage);
  server.on("/orientation", HTTP_POST, handleOrientation);
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  server.on("/timezone", HTTP_POST, handleTimezone);
  server.on("/awake", HTTP_POST, handleAwake);
  server.begin();
  Serial.printf("Settings page: http://%s/\n",
                WiFi.localIP().toString().c_str());
}

void handleClient() { server.handleClient(); }

bool passwordIsRandom() { return strlen(CONFIG_PASSWORD) == 0; }

const char *password() {
  if (!passwordIsRandom())
    return CONFIG_PASSWORD;
  if (randomPassword[0] == '\0') {
    // No 0/O, 1/I/L: it gets read off a screen and typed on a phone.
    static const char chars[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    for (int i = 0; i < 8; i++)
      randomPassword[i] = chars[esp_random() % (sizeof(chars) - 1)];
    randomPassword[8] = '\0';
  }
  return randomPassword;
}

bool takeRedrawRequest() {
  bool r = redraw;
  redraw = false;
  return r;
}

bool takeActivity() {
  bool a = activity;
  activity = false;
  return a;
}

} // namespace web
