// The password-protected settings page: upload, show and delete pictures,
// and pick the time zone.
#pragma once

namespace web {

void begin();
void handleClient();
// CONFIG_PASSWORD, or a random one that lasts until power-off/restart.
const char *password();
bool passwordIsRandom();
// True once if something changed that the screen should show.
bool takeRedrawRequest();
// True once if the page has been used since the last call.
bool takeActivity();

} // namespace web
