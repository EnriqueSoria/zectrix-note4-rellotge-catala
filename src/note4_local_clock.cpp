#include "note4_local_clock.h"
#if defined(NOTE4_LOCAL_CLOCK) && defined(BOARD_ZECTRIX_NOTE4)

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WifiCaptive.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include "display.h"
#include "globals.h"
#include "local_clock_canvas.h"
#include "local_clock_logic.h"
#include "zectrix.h"

namespace {
constexpr uint8_t rtc_address = 0x51;
constexpr int up_pin = 39, ok_pin = 0, rtc_sda = 47, rtc_scl = 48;
RTC_DATA_ATTR unsigned retry_cycles = 0;
volatile bool fresh_ntp = false;
local_clock::Canvas canvas; // Heap/stack independent; never put the 16KiB canvas on the task stack.

bool rtc_write(uint8_t reg, const uint8_t *bytes, size_t size) {
  Wire.beginTransmission(rtc_address);
  Wire.write(reg);
  Wire.write(bytes, size);
  return Wire.endTransmission() == 0;
}

bool rtc_read(int64_t &epoch) {
  Wire.beginTransmission(rtc_address);
  Wire.write(0);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(rtc_address, uint8_t(9)) != 9) return false;
  std::array<uint8_t, 9> bytes;
  for (auto &byte : bytes) byte = Wire.read();
  return local_clock::decode_rtc(bytes, epoch);
}

bool rtc_set(time_t now) {
  tm utc{};
  gmtime_r(&now, &utc);
  const auto bytes = local_clock::encode_rtc(utc);
  const uint8_t stop = 0x20, start = 0;
  if (!rtc_write(0, &stop, 1)) return false;
  const bool written = rtc_write(2, bytes.data(), bytes.size());
  // Restart even if the calendar write failed; never leave a stopped oscillator.
  const bool restarted = rtc_write(0, &start, 1);
  int64_t check = 0;
  return written && restarted && rtc_read(check) && check >= now && check <= now + 2;
}

void on_ntp_sync(timeval *) { fresh_ntp = true; }

bool synchronize(Preferences &clock_state) {
  const auto saved = WifiCaptivePortal.getLastCredentials();
  if (saved.ssid.isEmpty()) {
    Serial.println("LOCAL_CLOCK sync=no_saved_wifi");
    return false;
  }
  WifiCaptivePortal.setHostname("note4-clock");
  if (WifiCaptivePortal.connect(saved).status != WL_CONNECTED) {
    WiFi.mode(WIFI_OFF);
    Serial.println("LOCAL_CLOCK sync=wifi_unavailable");
    return false;
  }
  String ntp;
  { Preferences data; data.begin("data", true); ntp = data.getString("ntp_server", "time.google.com"); data.end(); }
  if (ntp.isEmpty()) ntp = "time.google.com";
  esp_sntp_stop();
  fresh_ntp = false;
  esp_sntp_set_time_sync_notification_cb(on_ntp_sync);
  configTime(0, 0, ntp.c_str(), "pool.ntp.org");
  const uint32_t started = millis();
  while (!fresh_ntp && millis() - started < 12000) delay(50);
  const time_t now = time(nullptr);
  const bool success = fresh_ntp && local_clock::valid_epoch(now);
  esp_sntp_stop();
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_OFF);
  if (success) {
    const bool hardware_set = rtc_set(now);
    clock_state.putBool("rtc_utc", hardware_set);
    clock_state.putUInt("last_ntp", now);
    Serial.printf("LOCAL_CLOCK sync=ok hardware_rtc=%s\n", hardware_set ? "ok" : "unavailable");
  } else Serial.println("LOCAL_CLOCK sync=ntp_unavailable using_retained_time");
  return success;
}
} // namespace

bool note4_local_clock_start() {
  pinMode(up_pin, INPUT_PULLUP);
  pinMode(ok_pin, INPUT_PULLUP);
  Preferences clock_state;
  clock_state.begin("n4clock", false);
  bool enabled = clock_state.getBool("enabled", true);
  if (digitalRead(up_pin) == LOW) {
    delay(40);
    if (digitalRead(up_pin) == LOW) {
      enabled = !enabled;
      clock_state.putBool("enabled", enabled);
    }
  }
  if (!enabled) { clock_state.end(); return false; }

  Serial.begin(115200);
  Serial.println("LOCAL_CLOCK build=1.8.10-local.1 target=zectrix_note4_clock");
  Wire.begin(rtc_sda, rtc_scl, 100000);
  Wire.setTimeOut(100);
  const auto wake = esp_sleep_get_wakeup_cause();
  const bool button = wake == ESP_SLEEP_WAKEUP_EXT0;
  time_t now = time(nullptr);
  const char *source = "system";
  if (clock_state.getBool("rtc_utc", false)) {
    int64_t hardware_time = 0;
    if (rtc_read(hardware_time)) {
      timeval tv{static_cast<time_t>(hardware_time), 0};
      settimeofday(&tv, nullptr);
      now = time(nullptr);
      source = "pcf8563";
    }
  }

  const uint32_t last_sync = clock_state.getUInt("last_ntp", 0);
  const bool due = !local_clock::valid_epoch(now) || last_sync == 0 || now < last_sync || now - last_sync >= 86400;
  if (button || (due && retry_cycles == 0)) {
    retry_cycles = 60; // Retry after an hour if offline, rather than powering Wi-Fi every minute.
    if (synchronize(clock_state)) { retry_cycles = 0; source = "ntp"; }
  } else if (retry_cycles) --retry_cycles;
  clock_state.end();

  setenv("TZ", local_clock::madrid_tz, 1);
  tzset();
  now = time(nullptr);
  const bool valid = local_clock::valid_epoch(now);
  tm local{};
  if (valid) localtime_r(&now, &local);
  canvas.clock(valid ? &local : nullptr);
  preferences.begin("data", false);
  display_init();
  const bool refreshed = display_local_clock_bmp(canvas.bytes.data());
  display_sleep();
  preferences.end();
  Wire.end();
  WiFi.mode(WIFI_OFF);
  Serial.printf("LOCAL_CLOCK valid=%d source=%s refresh_ok=%d wake=%d server_requests=0\n",
                valid, valid ? source : "unset", refreshed, static_cast<int>(wake));

  // A held OK must not create an immediate deep-sleep wake loop.
  const uint32_t released_at = millis();
  while (digitalRead(ok_pin) == LOW && millis() - released_at < 10000) delay(20);
  if (digitalRead(ok_pin) == HIGH) {
    rtc_gpio_pullup_en(GPIO_NUM_0);
    rtc_gpio_pulldown_dis(GPIO_NUM_0);
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  }
  timeval tv{};
  gettimeofday(&tv, nullptr);
  const uint64_t sleep = valid ? local_clock::sleep_us(tv.tv_sec, tv.tv_usec) : 60000000ULL;
  esp_sleep_enable_timer_wakeup(sleep);
  zectrix_prepare_deep_sleep();
  Serial.printf("LOCAL_CLOCK sleep_us=%llu\n", static_cast<unsigned long long>(sleep));
  Serial.flush();
  esp_deep_sleep_start();
  return true; // Not reached.
}
#endif
