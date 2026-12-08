// Optional. Copy to include/secrets.h (gitignored) to change these.
// Without a secrets.h the firmware builds with the same empty values.
#pragma once

// Leave empty to set up Wi-Fi from the device's own setup network.
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

// Password for the settings web page (any user name). Leave empty for a
// random one, shown at the bottom of the screen.
#define CONFIG_PASSWORD ""

// Password for the "reTerminal-Setup" Wi-Fi network, 8+ characters.
// Leave empty for a random one, shown on the screen.
#define SETUP_AP_PASSWORD ""
