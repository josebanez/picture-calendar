# reTerminal E1004 Picture Calendar

Calendar for the Seeed reTerminal E1004 (13.3" six-color ePaper, portrait)
that shows today's date, for example:

> Today is Saturday, December 5, 2026

below a picture. On Sundays the word "Sunday" is red. The time comes from NTP, and the
board's real-time clock carries it between syncs.

## Build and flash

You need a microSD card (FAT32) in the reTerminal for the pictures, and
[PlatformIO](https://platformio.org/). There is one build environment,
`reterminal_e1004`.

```sh
pio run                # compile
pio run -t upload      # flash over USB
pio device monitor     # serial log (115200 baud)
```

The first build downloads Seeed's ESP32-S3 platform package, the Arduino
framework, and the Seeed_GFX, Sensirion and WiFiManager libraries. Expect it
to take a while.

Changing `partitions.csv` needs a USB flash. Later firmware can be uploaded
from the settings page (see Firmware update).

### Optional settings: `secrets.h`

Nothing here is required. Copy the template and fill in what you want:

```sh
cp include/secrets.example.h include/secrets.h
```

| Setting | Effect when set | When empty |
|---|---|---|
| `WIFI_SSID`, `WIFI_PASSWORD` | Wi-Fi to join at boot | Set up Wi-Fi from the frame's own setup network (see First start) |
| `CONFIG_PASSWORD` | Password for the settings page (any user name) | A random one, shown at the bottom of the screen |
| `SETUP_AP_PASSWORD` | Password for the `reTerminal-Setup` network, 8+ characters | A random one, shown on the screen |

`include/secrets.h` is gitignored. Rebuild and flash after editing it.

### Flashing from VS Code (PlatformIO IDE)

1. Install VS Code, then **PlatformIO IDE** from its Extensions view
   (`Ctrl+Shift+X`). Restart VS Code when it asks. PlatformIO Core (the `pio`
   command) comes with it.
2. `File > Open Folder...` and choose the `picture-calendar` folder, the one
   with `platformio.ini` in it. The first open downloads the same toolchain
   and libraries as the first CLI build.
3. Connect the reTerminal with USB-C, straight to the computer rather than
   through an unpowered hub, which can undervoltage the upload. If the
   device is asleep or off, wake it first or flashing won't start.
4. Build with the checkmark (✓) in the blue status bar, then upload with the
   arrow (→) next to it. The plug icon opens the serial monitor; its baud
   rate is already set in `platformio.ini`.
5. If PlatformIO picks the wrong serial port, add `upload_port =
   /dev/ttyUSB0` (or `COM5` on Windows) under `[env:reterminal_e1004]` in
   `platformio.ini`.

### USB and serial drivers

The board talks to the computer through a CH340 USB-to-serial chip (USB ID
`1a86:7522`), not native USB, so the serial log goes through that chip
(the project sets `ARDUINO_USB_CDC_ON_BOOT=0`). Drivers:

- **Linux**: usually works out of the box (the `ch341` driver is in the
  kernel). It appears as `/dev/ttyUSB0`. If the port shows up but upload
  fails with a permissions error, add yourself to the `dialout` group, then
  log out and back in:

```sh
sudo usermod -a -G dialout $USER
```

- **Windows 11**: the driver is included. **Windows 10 or earlier, and
  macOS**: install the CH34x driver from WCH. On macOS, also allow it under
  *System Settings > Privacy & Security*.

## First start

If no Wi-Fi is saved, the screen shows a `reTerminal-Setup` network, its
password and a QR code. Join it and pick your network. The setup screen
gives up after 15 minutes, or when you press KEY0, and shows the date if
the clock already knows it.

The bottom of the screen shows when it was last redrawn, the settings
address and the battery level (as of that redraw).

To the left of "Last updated" are the temperature and relative humidity from
the built-in sensor, also as of that redraw. While they are shown, every
scheduled wake redraws the screen to update them. The settings page can turn them
off or switch from Fahrenheit (the default) to Celsius.

## Without Wi-Fi

The frame doesn't need Wi-Fi to work: the pictures are on the microSD card
and the board's battery-backed clock keeps the time. If it can't join the
saved network:

- **At power-on or restart** it opens the `reTerminal-Setup` network (see
  First start). After 15 minutes with nobody connected, or when you press
  KEY0, it draws the date if the clock knows it and goes to sleep.
- **On later wakes** it tries to reconnect for up to 15 seconds. If that
  fails it doesn't open the setup network (a failed connection is usually
  a brief outage). It redraws the date and picture from the clock and
  sleeps again.
- The clock isn't re-synced over NTP while offline, so it slowly drifts.
  The settings page can't be reached.
- With no valid time (the clock lost power, or has never synced) and no
  Wi-Fi, there is no date to show. KEY0 then restarts into setup.
- To get back to setup, hold KEY2 for 10 seconds (it forgets the saved
  Wi-Fi), or power-cycle while the network is unreachable.

## Orientation

Portrait (default) or landscape, either way up, chosen on the settings
page. Landscape puts the day and date on one line, and the two bottom lines on
one line. Switching between
portrait and landscape needs an empty `/calendar` folder, because pictures
are converted to fit one shape. The Wi-Fi setup screen is always portrait.

## Settings page

The page adapts to the screen: one column on a phone, and on a wider screen
the pictures on the left and the settings on the right.

Press KEY0 (or power on), then open the address at the bottom of the
screen. Any user name works. The password is `CONFIG_PASSWORD` from
`secrets.h`, or, if that is empty, the random one shown on the screen
(it changes after a power-off or restart). The page stays up for 5 minutes
after its last use (30 if you choose that under "Stay awake after use").

- **Add pictures**: any format your browser can open. Pick several files, or
  a whole folder (desktop browsers; non-image files are skipped). The browser
  fits each one to 1200x1390 (1600x1068 in landscape) and converts it to the
  panel's six colors before upload. If any would overwrite a picture of the
  same name (ignoring case), the page lists them and asks first: Overwrite,
  Skip existing (upload only the others, then list what was skipped), or
  Cancel (upload nothing).
  A picture that fails is reported and the rest carry on.
- **Pictures**: pictures take turns. "Show now" puts one up at once and the
  rotation carries on from it. "Always show" keeps one. Adding or deleting
  pictures doesn't redraw the screen or change whose turn it is. The
  exceptions: deleting the picture on the screen redraws it with the next one,
  and overwriting it redraws it with the new version.
  They are stored in the `/calendar` folder
  of the microSD card (FAT32), up to 500. Other files on the card are left
  alone.
  The page shows them as a gallery of previews (48 at a time). Click one for
  a larger view, with Show now, Always show, Delete and arrows to the next
  and previous picture. To delete several at once, tick "Delete" under
  each one (or press "Select all"), then "Delete selected". Each preview is a small JPEG the browser makes at
  upload and stores beside the picture as `<name>.jpg` (about 30 KB). For
  pictures added before this, the page makes the preview the first time it
  shows them, which downloads the picture once. Under the gallery, a bar
  shows how much of the microSD card is used, or says that no card is
  installed.
- **Backup**: "Download backup" saves every picture to your computer as
  `.zip` files of about 150 MB (uncompressed, in the frame's own picture
  format, so not viewable; the previews are not included and are made
  again). "Restore" takes those `.zip` files, or loose `.bin` files, and
  uploads the pictures back, asking first about any of the same name (as for adding pictures). A
  picture's
  size must fit the current orientation. If the card dies, put in a new
  FAT32 card, restore, and the page rebuilds the previews.
- **Schedule**: how often the picture changes (default daily, counted from
  midnight), how often the device wakes to check (default 6 hours), and
  quiet hours (default blank from 10 PM to 4 AM).
- **QR code**: a code on the portrait screen, beside the date, that opens this
  page from a phone. On by default.
- **Language of the date**: the "Today is …" and date lines in English
  (default), Danish, Spanish, Tagalog or Czech.
- **Stay awake after use**: how long the frame stays awake, with this page
  up, after the last thing you did: 5 minutes (default) or 30. Every use
  restarts the countdown, so pressing KEY0 again isn't needed while you
  choose pictures. 30 minutes uses more battery.
- **Time zone**: US, European and a few other zones; the default is Eastern.

The page uses plain HTTP, so use it only on a network you trust.

## Firmware update

After `pio run`, open "Firmware update" on the settings page, and give it
`.pio/build/reterminal_e1004/firmware.bin` and its `sha256sum`. A newly
uploaded firmware is on trial until it has run for 30 seconds after
starting up. If it crashes or hangs before that, the previous firmware comes
back. Don't switch the power off during the first two minutes, or it may go
back too. This protects only builds of this project: other Arduino firmware
marks itself good immediately. A change to `partitions.csv` also needs USB.

## Buttons

| Key | Action |
|---|---|
| KEY0 (GPIO5) | Redraw now and open the settings page |
| KEY1 (GPIO4), tap | Previous picture |
| KEY1, hold 3 s | Clear the screen (until KEY0, quiet hours, or the next day) |
| KEY2 (GPIO3), tap | Next picture |
| KEY2, hold 10 s | Forget Wi-Fi and restart into setup |

A tap is under a second; letting go later, but before the hold time, does
nothing.

## Power

The device sleeps between checks. It wakes for a new day, a picture
change, the start and end of quiet hours, and every refresh interval to
resync. With temperature and humidity shown (the default), each of these
wakes redraws the screen; with them off, it redraws only when something has
to change. During quiet hours
it sleeps until they end. KEY0 then shows the date until the settings
window closes. Powering on during quiet hours leaves the screen blank.
At 25% or less
the screen says "Please charge me", and the battery icon and percentage turn
red: ePaper keeps its last picture with a dead battery, so an old date would
otherwise stay on screen unnoticed.

A CR1220 coin cell lets the real-time clock keep time through a power-off.
The settings page shows "Clock battery (CR1220)", judged at the last start
that wasn't a wake from sleep:

- **Missing or drained**: the clock had lost its time.
- **No problem found**: it still had its time at power-on. This doesn't prove
  the cell is good: the clock may not have lost power (a very short
  switch-off, or a reset over USB), and a weak cell can still pass.

To test the cell, switch the frame off for 10 minutes, then on again. Do the
same after replacing it.

## License

GPL-3.0-or-later; see `LICENSE` and `THIRD_PARTY_NOTICES.md`.
