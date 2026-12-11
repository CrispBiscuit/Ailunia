#include "calendar/lunar_calendar.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace lunar_calendar {
  namespace {
    using namespace std::chrono;
    using namespace std::literals;

    struct Year {
      uint8_t newYearOffset; // Days from January 1 to lunar New Year.
      uint8_t leapMonth;     // The regular month after which the extra month occurs, or zero.
      uint16_t longMonths;   // One bit per chronological lunar month; set for 30 days.
      std::array<uint8_t, 24> terms; // Civil day of each solar term, two per Gregorian month.
    };
    constexpr int firstYear = 1900;
    constexpr std::array<Year, 201> years{{
#include "calendar/lunar_years.inc"
    }};

    struct Name {
      std::string_view simplified;
      std::string_view traditional{};
      std::string_view text(bool hant) const { return hant && !traditional.empty() ? traditional : simplified; }
    };
    constexpr std::array<Name, 12> months{{
        {"正月"}, {"二月"}, {"三月"}, {"四月"}, {"五月"}, {"六月"}, {"七月"}, {"八月"}, {"九月"}, {"十月"},
        {"冬月"}, {"腊月", "臘月"},
    }};
    constexpr std::array<std::string_view, 30> days{
        "初一", "初二", "初三", "初四", "初五", "初六", "初七", "初八", "初九", "初十",
        "十一", "十二", "十三", "十四", "十五", "十六", "十七", "十八", "十九", "二十",
        "廿一", "廿二", "廿三", "廿四", "廿五", "廿六", "廿七", "廿八", "廿九", "三十",
    };
    constexpr std::array<Name, 24> terms{{
        {"小寒"}, {"大寒"}, {"立春"}, {"雨水"}, {"惊蛰", "驚蟄"}, {"春分"}, {"清明"}, {"谷雨", "穀雨"},
        {"立夏"}, {"小满", "小滿"}, {"芒种", "芒種"}, {"夏至"}, {"小暑"}, {"大暑"}, {"立秋"}, {"处暑", "處暑"},
        {"白露"}, {"秋分"}, {"寒露"}, {"霜降"}, {"立冬"}, {"小雪"}, {"大雪"}, {"冬至"},
    }};
    struct Festival {
      int month;
      int day;
      Name name;
      bool addFestivalSuffix = true;
    };
    constexpr Festival lunarFestivals[] = {
        {1, 1, {"春节", "春節"}, false}, {1, 15, {"元宵"}}, {2, 2, {"龙抬头", "龍抬頭"}, false},
        {5, 5, {"端午"}}, {7, 7, {"七夕"}}, {7, 15, {"中元"}}, {8, 15, {"中秋"}}, {9, 9, {"重阳", "重陽"}},
        {12, 8, {"腊八", "臘八"}}, {12, 23, {"北方小年"}, false}, {12, 24, {"南方小年"}, false},
    };
    constexpr Festival solarFestivals[] = {
        {1, 1, {"元旦"}, false}, {2, 14, {"情人"}}, {3, 8, {"妇女", "婦女"}}, {3, 12, {"植树", "植樹"}},
        {5, 1, {"劳动", "勞動"}}, {5, 4, {"青年"}}, {6, 1, {"儿童", "兒童"}}, {7, 1, {"建党", "建黨"}},
        {8, 1, {"建军", "建軍"}}, {9, 10, {"教师", "教師"}}, {10, 1, {"国庆", "國慶"}},
        {10, 31, {"万圣", "萬聖"}}, {12, 24, {"平安夜"}, false}, {12, 25, {"圣诞", "聖誕"}},
    };
  } // namespace

  Annotation describe(std::chrono::year_month_day date, bool traditional) {
    const int y = static_cast<int>(date.year());
    const unsigned m = static_cast<unsigned>(date.month());
    const unsigned d = static_cast<unsigned>(date.day());
    if (!date.ok() || y < firstYear || y >= firstYear + static_cast<int>(years.size())) {
      return {};
    }
    const Year& solar = years[static_cast<std::size_t>(y - firstYear)];
    auto newYear = [](int yearNumber) {
      return sys_days{year{yearNumber} / January / 1} + std::chrono::days{years[static_cast<std::size_t>(yearNumber - firstYear)].newYearOffset};
    };
    const sys_days civil{date};
    const int lunarYear = civil < newYear(y) ? y - 1 : y;
    if (lunarYear < firstYear) {
      return {};
    }
    const Year& lunar = years[static_cast<std::size_t>(lunarYear - firstYear)];
    int day = static_cast<int>((civil - newYear(lunarYear)).count()) + 1;
    int slot = 0;
    auto length = [&](int index) { return 29 + ((lunar.longMonths >> index) & 1); };
    while (day > length(slot)) {
      day -= length(slot++);
    }
    const bool leap = lunar.leapMonth != 0 && slot == lunar.leapMonth;
    const int month = slot + 1 - (lunar.leapMonth != 0 && slot >= lunar.leapMonth ? 1 : 0);
    std::string monthText = leap ? (traditional ? "閏" : "闰") : "";
    monthText += months[static_cast<std::size_t>(month - 1)].text(traditional);
    Annotation result;
    result.caption = day == 1 ? monthText : std::string(days[static_cast<std::size_t>(day - 1)]);
    result.detail = traditional ? "農曆" : "农历";
    result.detail += monthText;
    result.detail += days[static_cast<std::size_t>(day - 1)];

    auto add = [&](Name name, bool suffix) {
      const auto text = name.text(traditional);
      if (!result.special) {
        result.caption = text;
        if (text == "北方小年"sv || text == "南方小年"sv) {
          result.caption = "小年";
        }
      }
      result.special = true;
      result.detail += " · ";
      result.detail += text;
      if (suffix) result.detail += traditional ? "節" : "节";
    };
    if (!leap) {
      for (const auto& festival : lunarFestivals) {
        if (festival.month == month && festival.day == day) add(festival.name, festival.addFestivalSuffix);
      }
    }
    if (slot == (lunar.leapMonth ? 12 : 11) && day == length(slot)) add({"除夕"}, false);
    for (const auto& festival : solarFestivals) {
      if (festival.month == static_cast<int>(m) && festival.day == static_cast<int>(d)) {
        add(festival.name, festival.addFestivalSuffix);
      }
    }
    const weekday wd{civil};
    const unsigned occurrence = (d - 1) / 7 + 1;
    if (m == 5 && wd == Sunday && occurrence == 2) add({"母亲", "母親"}, true);
    if (m == 6 && wd == Sunday && occurrence == 3) add({"父亲", "父親"}, true);
    if (m == 11 && wd == Thursday && occurrence == 4) add({"感恩"}, true);
    for (unsigned index = (m - 1) * 2; index < m * 2; ++index) {
      if (d == solar.terms[index]) add(terms[index], index == 6); // Qingming is also a festival.
    }
    return result;
  }
} // namespace lunar_calendar
