// Picture Calendar for the reTerminal E1004: shows today's date and a
// picture. The clock is set from NTP (and carried by the board's RTC).
//
// KEY0 (GPIO5)           redraw now, and open the settings page
// KEY1 (GPIO4)           tap: previous picture; hold 3s: clear the screen
// KEY2 (GPIO3)           tap: next picture; hold 10s: forget Wi-Fi and
//                        restart into setup
//
// Between checks the device deep-sleeps; each wake is a fresh pass
// through setup(). It wakes for a new day, a picture change, the start and
// end of quiet hours, and at least every refresh interval to resync. With
// temperature and humidity shown, each of those wakes redraws; otherwise
// only when something on screen has to change.

#include <Arduino.h>
#include <SensirionI2cSht4x.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_ota_ops.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <time.h>

#include "config.h"
#include "images.h"
#include "provisioning.h"
#include "render.h"
#include "rtc_clock.h"
#include "schedule.h"
#include "settings.h"
#include "web.h"

// Stops the Arduino core from marking a freshly uploaded firmware as good
// before it has run; confirmFirmware() does that. Until then, any reset
// (crash, watchdog, the deadline below) makes the bootloader go back to the
// previous firmware.
extern "C" bool verifyRollbackLater() { return true; }

namespace {

// A new firmware must have run this long in loop(), or reached deep sleep.
constexpr unsigned long CONFIRM_AFTER_MS = 30000;
// And if it hasn't managed either by now, it is stuck: restart (roll back).
constexpr uint64_t CONFIRM_DEADLINE_US = 5ULL * 60 * 1000000;

constexpr unsigned long TAP_MAX_MS = 1000;

// On the E1004, GPIO5 and GPIO3 are the other way round from the E1001
// (confirmed on the device).
constexpr int KEY_REFRESH = 5;
constexpr int KEY_CLEAR = 4;
constexpr int KEY_FORGET_WIFI = 3;
constexpr int KEYS[] = {KEY_REFRESH, KEY_CLEAR, KEY_FORGET_WIFI};
constexpr unsigned long CLEAR_HOLD_MS = 3000;
constexpr unsigned long FORGET_WIFI_HOLD_MS = 10000;

// E1004 pins, per Seeed's E-series peripherals cookbook.
constexpr int LED_PIN = 48; // active low
constexpr int BUZZER_PIN = 45;
constexpr int BATTERY_ADC_PIN = 1;
constexpr int BATTERY_ENABLE_PIN = 21;
constexpr int PANEL_ENABLE_PIN = TFT_ENABLE;
constexpr int SDA_PIN = 19;
constexpr int SCL_PIN = 20;

EPaper epaper;
SensirionI2cSht4x sht4x; // built in, on the same bus as the RTC

// Survive deep sleep. What's on screen: the date (year*1000 + day of
// year) and picture period it was drawn for, or why it's blank.
RTC_DATA_ATTR long shownDay = -1;
RTC_DATA_ATTR long shownSlot = -1;
RTC_DATA_ATTR bool quietBlank = false; // blanked for quiet hours
RTC_DATA_ATTR long clearedDay = -1;    // cleared with KEY1 on this day

bool displayStarted = false;
bool portalRunning = false;
bool serverStarted = false;
unsigned long portalStartedAt = 0;
unsigned long awakeUntil = 0;
float batteryVolts = 0;

esp_timer_handle_t confirmDeadline = nullptr;

// Starts the deadline if this is a newly uploaded, unconfirmed firmware.
void watchNewFirmware() {
  if (esp_ota_get_last_invalid_partition())
    Serial.println("Note: an uploaded firmware failed and was rolled back.");
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) !=
          ESP_OK ||
      state != ESP_OTA_IMG_PENDING_VERIFY)
    return;
  Serial.println("New firmware on trial.");
  esp_timer_create_args_t args = {};
  args.callback = [](void *) { esp_restart(); };
  args.name = "confirm";
  if (esp_timer_create(&args, &confirmDeadline) == ESP_OK)
    esp_timer_start_once(confirmDeadline, CONFIRM_DEADLINE_US);
}

void confirmFirmware() {
  if (!confirmDeadline)
    return;
  esp_timer_stop(confirmDeadline);
  esp_timer_delete(confirmDeadline);
  confirmDeadline = nullptr;
  esp_ota_mark_app_valid_cancel_rollback();
  Serial.println("New firmware confirmed.");
}

void beepAction() { tone(BUZZER_PIN, 1500, 120); }
void beepHoldStart() { tone(BUZZER_PIN, 900, 60); }

void startDisplay() {
  if (!displayStarted)
    epaper.begin();
  displayStarted = true;
}

void mountCard() {
  startDisplay(); // the card shares the display's SPI bus
  images::begin(TFT_eSPI::getSPIinstance());
}

float readBatteryVolts() {
  digitalWrite(BATTERY_ENABLE_PIN, HIGH);
  delay(5);
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++)
    mv += analogReadMilliVolts(BATTERY_ADC_PIN);
  digitalWrite(BATTERY_ENABLE_PIN, LOW);
  return mv / 16.0f / 1000.0f * 2.0f; // 2:1 divider
}

// Approximate LiPo charge in steps of 25%. 100% starts at 4.00 V because
// this E1004 reads 4.06-4.11 V after a long spell on USB power.
// -1 below 2.5 V: no battery or a bad reading. Reads 100% on USB power.
int batteryPercent(float volts) {
  if (volts < 2.5f) return -1;
  if (volts >= 4.00f) return 100;
  if (volts >= 3.88f) return 75;
  if (volts >= 3.77f) return 50;
  if (volts >= 3.62f) return 25;
  return 0;
}

// For example "72\u00B0F  45% RH"; empty if the sensor doesn't answer.
void formatClimate(char *out, size_t outSize) {
  float celsius = 0, humidity = 0;
  out[0] = '\0';
  if (sht4x.measureHighPrecision(celsius, humidity) != 0) {
    Serial.println("SHT4x read failed.");
    return;
  }
  bool f = settings::fahrenheit();
  snprintf(out, outSize, "%.0f\u00B0%c  %.0f%% RH",
           f ? celsius * 9 / 5 + 32 : celsius, f ? 'F' : 'C', humidity);
}

void applyTimezone() {
  setenv("TZ", settings::timezone().c_str(), 1);
  tzset();
}

// False until the clock has been set by the RTC or NTP.
bool localNow(struct tm &out) {
  time_t t = time(nullptr);
  if (t < 1700000000)
    return false;
  localtime_r(&t, &out);
  return true;
}

long dayKey(const struct tm &t) {
  return (t.tm_year + 1900L) * 1000L + t.tm_yday;
}

void seedClockFromRtc() {
  time_t t;
  if (rtc_clock::begin() && rtc_clock::read(t)) {
    struct timeval tv = {t, 0};
    settimeofday(&tv, nullptr);
    Serial.println("Clock set from the RTC.");
  } else {
    Serial.println("RTC has no valid time (it lost power) -- waiting for NTP.");
  }
}

// Dates the last clock battery check, once the time is known.
void dateClockCheck() {
  struct tm now;
  if (settings::clockBattery() != settings::NOT_CHECKED &&
      settings::clockBatteryCheckedAt() == 0 && localNow(now))
    settings::setClockBatteryCheckedAt(time(nullptr));
}

// Notes whether the clock kept its time without power, which needs the
// CR1220 coin cell. Call on a start that isn't a wake from sleep, before any
// NTP sync. Only a power-on can show that the clock kept it: after a restart
// it may never have lost power.
void checkClockBattery() {
  bool lost = false;
  if (!rtc_clock::readPowerLost(lost))
    settings::setClockBattery(settings::CLOCK_NO_ANSWER);
  else if (lost)
    settings::setClockBattery(settings::CLOCK_LOST);
  else if (esp_reset_reason() == ESP_RST_POWERON)
    settings::setClockBattery(settings::CLOCK_KEPT);
}

// Waits for an NTP sync and copies it into the RTC. The SNTP client only
// retries a lost request after 15 s, so allow longer than that, and start
// it afresh once if nothing arrives.
void syncNtp() {
  if (WiFi.status() != WL_CONNECTED)
    return;
  for (int attempt = 1; attempt <= 2; attempt++) {
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    configTzTime(settings::timezone().c_str(), NTP_SERVER);
    unsigned long start = millis();
    while (millis() - start < 20000) {
      if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        rtc_clock::write(time(nullptr));
        Serial.println("Clock synced from NTP.");
        dateClockCheck();
        return;
      }
      delay(100);
    }
    Serial.printf("NTP attempt %d got no answer.\n", attempt);
  }
}

void connectAndSync() {
  if (WiFi.status() != WL_CONNECTED)
    provisioning::reconnect(15000);
  syncNtp();
}

// The picture being kept, else whichever one's turn it is. nullptr if none.
// `name` is set to the one loaded.
uint8_t *loadCurrentImage(const struct tm *now, String &name) {
  std::vector<String> names = images::list();
  int count = names.size();
  if (count == 0)
    return nullptr;
  name = settings::keptImage();
  if (!images::exists(name)) {
    long slot =
        now ? schedule::pictureSlot(*now, settings::pictureHours()) : 0;
    name = names[(slot + settings::pictureOffset()) % count];
  }
  uint8_t *buffer = (uint8_t *)ps_malloc(settings::layout().imageBytes());
  if (buffer && images::load(name, buffer))
    return buffer;
  free(buffer);
  return nullptr;
}

void drawScreen() {
  struct tm now;
  bool haveTime = localNow(now);
  mountCard();
  String name;
  uint8_t *image = loadCurrentImage(haveTime ? &now : nullptr, name);

  char footer[96];
  if (WiFi.status() != WL_CONNECTED)
    snprintf(footer, sizeof(footer), "Not connected to Wi-Fi");
  else if (web::passwordIsRandom())
    snprintf(footer, sizeof(footer), "Settings: http://%s   Password: %s",
             WiFi.localIP().toString().c_str(), web::password());
  else
    snprintf(footer, sizeof(footer), "Settings: http://%s",
             WiFi.localIP().toString().c_str());

  char qrUrl[32] = "";
  if (settings::showQr() && WiFi.status() == WL_CONNECTED)
    snprintf(qrUrl, sizeof(qrUrl), "http://%s/", WiFi.localIP().toString().c_str());

  // Below 2.5 V means no battery or a bad reading (-1), not a low one.
  int percent = batteryPercent(batteryVolts);
  bool low = percent >= 0 && percent <= LOW_BATTERY_PERCENT;

  char climate[32] = "";
  if (settings::showClimate())
    formatClimate(climate, sizeof(climate));

  Serial.printf("Picture: %s, QR code: %s\n", image ? "loaded" : "none",
                qrUrl[0] ? qrUrl : "off");
  startDisplay();
  epaper.setRotation(settings::rotation());
  render::drawCalendar(epaper,
                       {haveTime ? &now : nullptr, &settings::layout(),
                        image, footer,
                        percent, low, climate, qrUrl, settings::language()});
  epaper.update(); // about 30 s on this panel
  images::setShown(image ? name : String());
  free(image);
  shownDay = haveTime ? dayKey(now) : -1;
  shownSlot =
      haveTime ? schedule::pictureSlot(now, settings::pictureHours()) : -1;
  quietBlank = false;
  clearedDay = -1;
  Serial.println("Screen updated.");
}

// Moves `step` pictures on from the one showing, and redraws. A picture set
// to "Always show" stays kept: the new one takes its place.
void stepPicture(int step) {
  connectAndSync(); // so the footer is right after a wake from sleep
  mountCard();
  std::vector<String> names = images::list();
  int count = names.size();
  if (count < 2) {
    Serial.println("No other picture to show.");
    return;
  }
  struct tm now;
  long slot = localNow(now)
                  ? schedule::pictureSlot(now, settings::pictureHours())
                  : 0;
  int current = (slot + settings::pictureOffset()) % count;
  String kept = settings::keptImage();
  bool keeping = false;
  for (int i = 0; i < count; i++)
    if (names[i] == kept) {
      current = i;
      keeping = true;
    }
  int next = (current + step + count) % count;
  if (keeping)
    settings::setKeptImage(names[next]);
  else
    settings::setPictureOffset((next - slot % count + count) % count);
  drawScreen();
}

void blankPanel() {
  startDisplay();
  epaper.fillScreen(TFT_WHITE);
  epaper.update();
  images::setShown("");
}

// KEY1: stays blank until KEY0, quiet hours, or the next day.
void clearScreen() {
  blankPanel();
  struct tm now;
  if (localNow(now))
    clearedDay = dayKey(now);
}

bool quietNow() {
  struct tm now;
  return settings::screenOffEnabled() && localNow(now) &&
         schedule::inQuietHours(now.tm_hour, settings::screenOffStartHour(),
                                settings::screenOffEndHour());
}

// Brings the screen in line with the clock. `refresh` redraws a screen
// showing the date even if neither it nor the picture has changed.
void updateScreen(bool refresh = false) {
  struct tm now;
  if (!localNow(now))
    return;
  if (quietNow()) {
    if (!quietBlank) {
      Serial.println("Quiet hours -- blanking the screen.");
      blankPanel();
      quietBlank = true;
    }
    return;
  }
  if (!quietBlank && clearedDay == dayKey(now))
    return;
  if (refresh || quietBlank || dayKey(now) != shownDay ||
      schedule::pictureSlot(now, settings::pictureHours()) != shownSlot)
    drawScreen();
}

void openSettingsWindow() {
  if (WiFi.status() != WL_CONNECTED)
    return;
  mountCard();
  if (!serverStarted) {
    web::begin();
    serverStarted = true;
  }
  awakeUntil = millis() + settings::awakeMinutes() * 60UL * 1000UL;
}

// Until the next thing that could change the screen, or the refresh
// interval. Quiet hours sleep straight through to their end.
long secondsToSleep() {
  struct tm now;
  if (!localNow(now))
    return 2 * 60; // keep trying for a correct time
  if (quietNow())
    return max(10L,
               schedule::secondsToHour(now, settings::screenOffEndHour()));
  long s = settings::refreshMinutes() * 60L;
  s = min(s, schedule::secondsToHour(now, 0)); // new day
  s = min(s, schedule::secondsToPictureChange(now, settings::pictureHours()));
  if (settings::screenOffEnabled())
    s = min(s, schedule::secondsToHour(now, settings::screenOffStartHour()));
  return max(10L, s);
}

void goToSleep() {
  confirmFirmware(); // got this far; a wake from sleep is a reset
  long seconds = secondsToSleep();
  Serial.printf("Deep sleep for %ld s.\n", seconds);
  Serial.flush();
  if (WiFi.status() == WL_CONNECTED)
    WiFi.disconnect(true);
  if (WiFi.getMode() != WIFI_OFF)
    WiFi.mode(WIFI_OFF);

  images::end();

  // Hold these off through sleep.
  const int offPins[][2] = {
      {BATTERY_ENABLE_PIN, LOW},
      {LED_PIN, HIGH},
      {PANEL_ENABLE_PIN, LOW},
      {SD_ENABLE_PIN, LOW}};
  for (auto &p : offPins) {
    pinMode(p[0], OUTPUT);
    digitalWrite(p[0], p[1]);
    gpio_hold_en((gpio_num_t)p[0]);
  }

  uint64_t mask = 0;
  for (int pin : KEYS)
    mask |= 1ULL << pin;
  esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  for (int pin : KEYS) {
    rtc_gpio_pullup_en((gpio_num_t)pin);
    rtc_gpio_pulldown_dis((gpio_num_t)pin);
  }
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  esp_deep_sleep_start();
}

// Tells a tap (released within TAP_MAX_MS) from a hold (down for holdMs).
// Each fires once per press; releasing in between does nothing.
struct Hold {
  enum Event { NONE, TAP, HELD };

  int pin;
  unsigned long holdMs;
  unsigned long start = 0;
  bool done = false;

  // The press that woke the device, which may be over already.
  void pressedAtWake() {
    start = max(1UL, millis());
    beepHoldStart();
  }

  Event poll() {
    if (digitalRead(pin) != LOW) {
      if (!start)
        return NONE;
      bool tap = !done && millis() - start < TAP_MAX_MS;
      delay(30); // contact bounce, not a release
      if (digitalRead(pin) == LOW)
        return NONE;
      digitalWrite(LED_PIN, HIGH);
      start = 0;
      done = false;
      if (!tap)
        return NONE;
      beepAction();
      return TAP;
    }
    if (!start) {
      start = max(1UL, millis());
      digitalWrite(LED_PIN, LOW);
      beepHoldStart();
    } else if (!done && millis() - start >= holdMs) {
      done = true;
      beepAction();
      digitalWrite(LED_PIN, HIGH);
      return HELD;
    }
    return NONE;
  }
};

Hold clearHold{KEY_CLEAR, CLEAR_HOLD_MS};
Hold forgetHold{KEY_FORGET_WIFI, FORGET_WIFI_HOLD_MS};

} // namespace

void setup() {
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  uint64_t wakeKeys = cause == ESP_SLEEP_WAKEUP_EXT1
                          ? esp_sleep_get_ext1_wakeup_status()
                          : 0;

  for (int pin :
       {BATTERY_ENABLE_PIN, LED_PIN, PANEL_ENABLE_PIN, SD_ENABLE_PIN})
    gpio_hold_dis((gpio_num_t)pin);
  for (int pin : KEYS) {
    rtc_gpio_deinit((gpio_num_t)pin);
    pinMode(pin, INPUT_PULLUP);
  }
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  pinMode(BATTERY_ENABLE_PIN, OUTPUT);
  digitalWrite(BATTERY_ENABLE_PIN, LOW);

  Serial.begin(115200);
  delay(200);
  Serial.println("reTerminal E1004 Picture Calendar starting...");
  watchNewFirmware();

  batteryVolts = readBatteryVolts(); // before the radio sags it
  Serial.printf("Battery: %.2f V\n", batteryVolts);
  Wire.begin(SDA_PIN, SCL_PIN);
  sht4x.begin(Wire, SHT40_I2C_ADDR_44);
  seedClockFromRtc();
  settings::begin();
  applyTimezone();
  if (cause == ESP_SLEEP_WAKEUP_UNDEFINED) {
    checkClockBattery();
    dateClockCheck();
  }

  if (cause == ESP_SLEEP_WAKEUP_EXT1) {
    if (wakeKeys & (1ULL << KEY_REFRESH)) {
      beepAction();
      struct tm now;
      connectAndSync();
      // With no time and no network, restart to reopen Wi-Fi setup.
      if (WiFi.status() != WL_CONNECTED && !localNow(now))
      {
        confirmFirmware(); // a deliberate restart, not a crash
        ESP.restart();
      }
      drawScreen();
      openSettingsWindow();
    } else {
      if (wakeKeys & (1ULL << KEY_CLEAR))
        clearHold.pressedAtWake();
      if (wakeKeys & (1ULL << KEY_FORGET_WIFI))
        forgetHold.pressedAtWake();
      awakeUntil = millis() + 500; // loop() tells a tap from a hold
    }
    return;
  }
  if (cause == ESP_SLEEP_WAKEUP_TIMER) {
    // No need for Wi-Fi if it turns out to be quiet hours.
    if (!quietNow())
      connectAndSync();
    // Every timer wake brings the sensor reading up to date.
    updateScreen(settings::showClimate());
    return;
  }

  // Power-on or restart.
  startDisplay();
  if (provisioning::begin(epaper)) {
    syncNtp();
    if (quietNow())
      updateScreen();
    else
      drawScreen();
    openSettingsWindow();
  } else {
    portalRunning = true;
    portalStartedAt = millis();
  }
}

void loop() {
  static const unsigned long loopStarted = millis();
  if (millis() - loopStarted >= CONFIRM_AFTER_MS)
    confirmFirmware();

  // The hold works during Wi-Fi setup too.
  Hold::Event key2 = forgetHold.poll();
  if (key2 == Hold::HELD) {
    confirmFirmware(); // a deliberate restart, not a crash
    provisioning::forgetWiFiAndRestart(); // does not return
  }

  if (portalRunning) {
    provisioning::process();
    if (WiFi.status() == WL_CONNECTED) {
      portalRunning = false;
      syncNtp();
      drawScreen();
      openSettingsWindow();
    } else {
      if (WiFi.softAPgetStationNum() > 0)
        portalStartedAt = millis(); // someone is using it
      if (digitalRead(KEY_REFRESH) != LOW &&
          millis() - portalStartedAt <
              SETUP_PORTAL_TIMEOUT_MINUTES * 60UL * 1000UL)
        return;
      // Timed out, or KEY0 pressed to skip setup: show the date if the
      // clock knows it, and sleep.
      portalRunning = false;
      drawScreen();
      while (digitalRead(KEY_REFRESH) == LOW)
        delay(10);
      goToSleep();
    }
  }

  if (serverStarted) {
    web::handleClient();
    if (web::takeActivity())
      openSettingsWindow(); // don't sleep while someone is using it
    if (web::takeRedrawRequest()) {
      applyTimezone();
      drawScreen();
      openSettingsWindow();
    }
  }

  // The screen is still waiting for the date: keep asking, and show it as
  // soon as it arrives.
  static unsigned long lastRetry = 0;
  if (shownDay == -1 && !quietBlank) {
    struct tm now;
    if (localNow(now)) {
      rtc_clock::write(time(nullptr));
      updateScreen();
    } else if (millis() - lastRetry >= 60000) {
      connectAndSync();
      lastRetry = millis();
    }
  }

  if (digitalRead(KEY_REFRESH) == LOW) {
    beepAction();
    connectAndSync();
    drawScreen();
    openSettingsWindow();
  }
  Hold::Event key1 = clearHold.poll();
  if (key1 == Hold::HELD)
    clearScreen();
  if (key1 == Hold::TAP || key2 == Hold::TAP) {
    stepPicture(key1 == Hold::TAP ? -1 : +1);
    openSettingsWindow();
  }

  bool keyDown = false;
  for (int pin : KEYS)
    keyDown = keyDown || digitalRead(pin) == LOW;
  if (!keyDown && (long)(millis() - awakeUntil) >= 0) {
    // Catches anything that came due while awake, and re-blanks after a
    // KEY0 press during quiet hours.
    updateScreen();
    goToSleep();
  }
  delay(10);
}
