#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

namespace local_clock {
constexpr const char *madrid_tz = "CET-1CEST,M3.5.0,M10.5.0/3";
inline bool valid_epoch(int64_t epoch) { return epoch >= 1704067200LL && epoch < 4102444800LL; }

inline std::string phrase(int hour, int minute) {
  const char *hours[] = {"dotze", "una", "dues", "tres", "quatre", "cinc", "sis", "set", "vuit", "nou", "deu", "onze"};
  const char *numbers[] = {"zero", "un", "dos", "tres", "quatre", "cinc", "sis", "set"};
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return "Hora pendent";
  const int quarter = (minute + 7) / 15;
  const int delta = minute - quarter * 15;
  const int h = (hour + (quarter != 0)) % 12;
  const std::string name = hours[h];
  const std::string article = h == 1 ? "la una" : "les " + name;
  const std::string link = (h == 1 || h == 11 ? "d'" : "de ") + name;
  const std::string reference = quarter == 0 || quarter == 4 ? article :
    (quarter == 1 ? "un quart " : quarter == 2 ? "dos quarts " : "tres quarts ") + link;
  if (delta == 0) {
    const bool singular = quarter == 1 || ((quarter == 0 || quarter == 4) && h == 1);
    return std::string(singular ? "És " : "Són ") + reference + (quarter == 0 ? " en punt" : "");
  }
  const int n = delta < 0 ? -delta : delta;
  const std::string minutes = std::string(numbers[n]) + (n == 1 ? " minut" : " minuts");
  if (delta < 0) return std::string(n == 1 ? "Falta " : "Falten ") + minutes + " per a " + reference;
  return std::string(n == 1 ? "Passa " : "Passen ") + minutes +
    (quarter == 1 ? " d'" : " de ") + reference;
}

inline std::string date(const tm &t) {
  const char *days[] = {"diumenge", "dilluns", "dimarts", "dimecres", "dijous", "divendres", "dissabte"};
  const char *months[] = {"gener", "febrer", "març", "abril", "maig", "juny", "juliol", "agost", "setembre", "octubre", "novembre", "desembre"};
  if (t.tm_wday < 0 || t.tm_wday > 6 || t.tm_mon < 0 || t.tm_mon > 11) return "";
  const bool elide = t.tm_mon == 3 || t.tm_mon == 7 || t.tm_mon == 9;
  return std::string(days[t.tm_wday]) + ", " + std::to_string(t.tm_mday) + (elide ? " d'" : " de ") + months[t.tm_mon];
}

inline int bcd(uint8_t value) { return (value & 15) > 9 || (value >> 4) > 9 ? -1 : (value >> 4) * 10 + (value & 15); }
inline uint8_t to_bcd(int n) { return static_cast<uint8_t>((n / 10) * 16 + n % 10); }
inline bool leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

// PCF8563 registers 00h..08h. This application marks its RTC as UTC in NVS;
// an unmarked factory clock is deliberately not trusted.
inline bool decode_rtc(const std::array<uint8_t, 9> &r, int64_t &epoch) {
  if ((r[0] & 0x20) || (r[2] & 0x80) || (r[7] & 0x80)) return false;
  const int s = bcd(r[2] & 0x7f), m = bcd(r[3] & 0x7f), h = bcd(r[4] & 0x3f);
  const int day = bcd(r[5] & 0x3f), month = bcd(r[7] & 0x1f), y = bcd(r[8]);
  if (s < 0 || s > 59 || m < 0 || m > 59 || h < 0 || h > 23 || y < 0 || month < 1 || month > 12 || (r[6] & 7) > 6) return false;
  const int year = 2000 + y;
  const int lengths[] = {31, 28 + leap(year), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (day < 1 || day > lengths[month - 1]) return false;
  int days = day - 1;
  for (int i = 2000; i < year; ++i) days += leap(i) ? 366 : 365;
  for (int i = 0; i < month - 1; ++i) days += lengths[i];
  epoch = 946684800LL + days * 86400LL + h * 3600 + m * 60 + s;
  return valid_epoch(epoch);
}

inline std::array<uint8_t, 7> encode_rtc(const tm &utc) {
  return {{to_bcd(utc.tm_sec), to_bcd(utc.tm_min), to_bcd(utc.tm_hour),
           to_bcd(utc.tm_mday), static_cast<uint8_t>(utc.tm_wday),
           to_bcd(utc.tm_mon + 1), to_bcd(utc.tm_year - 100)}};
}

// Wake on the next minute boundary, accounting for time spent rendering.
inline uint64_t sleep_us(int64_t seconds, int microseconds) {
  return static_cast<uint64_t>(60 - seconds % 60) * 1000000ULL - microseconds;
}
} // namespace local_clock
