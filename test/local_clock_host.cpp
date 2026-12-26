#include "local_clock_canvas.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>

int main(int argc, char **argv) {
  using namespace local_clock;
  assert(phrase(0, 0) == "Són les dotze en punt");
  assert(phrase(1, 0) == "És la una en punt");
  assert(phrase(10, 10) == "Falten cinc minuts per a un quart d'onze");
  assert(phrase(10, 15) == "És un quart d'onze");
  assert(phrase(12, 30) == "Són dos quarts d'una");
  assert(phrase(12, 32) == "Passen dos minuts de dos quarts d'una");
  assert(phrase(16, 41) == "Falten quatre minuts per a tres quarts de cinc");
  assert(phrase(23, 59) == "Falta un minut per a les dotze");
  for (int n = 0; n < 1440; ++n) {
    const auto lines = Canvas::wrap(phrase(n / 60, n % 60), large_font, 354);
    assert(!lines.empty() && lines.size() * large_font.height <= 174);
    for (const auto &line : lines) assert(Canvas::text_width(line, large_font) <= 354);
  }

  // Leap day round trip, untrustworthy RTC flags and invalid BCD/calendar.
  tm leap_day{}; leap_day.tm_year = 124; leap_day.tm_mon = 1; leap_day.tm_mday = 29;
  leap_day.tm_hour = 23; leap_day.tm_min = 59; leap_day.tm_sec = 59; leap_day.tm_wday = 4;
  const auto encoded = encode_rtc(leap_day);
  std::array<uint8_t, 9> registers{};
  std::copy(encoded.begin(), encoded.end(), registers.begin() + 2);
  int64_t epoch = 0;
  assert(decode_rtc(registers, epoch) && epoch == 1709251199LL);
  auto invalid = registers; invalid[2] |= 0x80; assert(!decode_rtc(invalid, epoch));
  invalid = registers; invalid[0] |= 0x20; assert(!decode_rtc(invalid, epoch));
  invalid = registers; invalid[5] = 0x30; assert(!decode_rtc(invalid, epoch));
  invalid = registers; invalid[3] = 0x6a; assert(!decode_rtc(invalid, epoch));
  invalid = registers; invalid[7] |= 0x80; assert(!decode_rtc(invalid, epoch));
  assert(!valid_epoch(0) && !valid_epoch(4102444800LL));
  assert(sleep_us(60, 0) == 60000000ULL);
  assert(sleep_us(119, 999999) == 1);
  assert(sleep_us(77, 500000) == 42500000ULL);

  setenv("TZ", madrid_tz, 1); tzset();
  auto local = [](time_t t) { tm result{}; localtime_r(&t, &result); return result; };
  // 2026-03-29 00:59 -> 01:00 UTC; 2026-10-25 00:59 -> 01:00 UTC.
  const auto spring_before = local(1774745940), spring_after = local(1774746000);
  assert(spring_before.tm_hour == 1 && spring_before.tm_min == 59 && spring_after.tm_hour == 3);
  const auto autumn_before = local(1792889940), autumn_after = local(1792890000);
  assert(autumn_before.tm_hour == 2 && autumn_before.tm_min == 59 && autumn_before.tm_isdst == 1);
  assert(autumn_after.tm_hour == 2 && autumn_after.tm_min == 0 && autumn_after.tm_isdst == 0);

  if (argc > 1) {
    const time_t now = time(nullptr); tm t{}; localtime_r(&now, &t);
    Canvas canvas; canvas.clock(&t);
    std::ofstream output(argv[1], std::ios::binary);
    output.write(reinterpret_cast<const char *>(canvas.bytes.data()), canvas.bytes.size());
  }
  std::cout << "PASS: wording, all 1440 layouts, RTC integrity/calendar, minute scheduling and Madrid DST\n";
}
