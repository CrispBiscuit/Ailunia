#include "calendar/lunar_calendar.h"
#include "tests/test_check.h"

#include <chrono>

int main() {
  using namespace std::chrono;
  using lunar_calendar::describe;
  // Hong Kong Observatory's Gregorian-Lunar conversion tables for 2025 and 2026.
  TEST_CHECK(describe(2026y/February/16).detail == "农历腊月廿九 · 除夕");
  TEST_CHECK(describe(2024y/February/9).detail == "农历腊月三十 · 除夕");
  TEST_CHECK(describe(2026y/February/17).detail == "农历正月初一 · 春节");
  TEST_CHECK(describe(2026y/March/3).caption == "元宵");
  TEST_CHECK(describe(2026y/April/5).detail.ends_with(" · 清明节"));
  TEST_CHECK(describe(2025y/July/25, true).detail == "農曆閏六月初一");
  TEST_CHECK(describe(2020y/June/25).detail.ends_with("端午节"));
  TEST_CHECK(!describe(2009y/June/27).detail.contains("端午")); // leap fifth month, day five
  TEST_CHECK(describe(2020y/October/1).detail == "农历八月十五 · 中秋节 · 国庆节");
  TEST_CHECK(describe(2026y/December/22).caption == "冬至");
  TEST_CHECK(describe(2026y/May/10).detail.ends_with("母亲节"));
  TEST_CHECK(describe(2033y/December/22).detail == "农历闰冬月初一");
  TEST_CHECK(describe(1900y/January/30).caption.empty());
  TEST_CHECK(describe(1900y/January/31).caption == "春节");
  TEST_CHECK(!describe(2100y/December/31).detail.empty());
  TEST_CHECK(describe(2101y/January/1).detail.empty());
  TEST_CHECK(describe(2026y/February/30).detail.empty());
}
