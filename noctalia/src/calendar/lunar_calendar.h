#pragma once

#include <chrono>
#include <string>

namespace lunar_calendar {

  struct Annotation {
    std::string caption; // Short month, day, festival or solar term for the grid.
    std::string detail;  // Full lunar date and all overlapping observances.
    bool special = false;
  };

  // Civil dates in the Chinese calendar. No conversion through the host time zone.
  // Returns empty strings outside the tabulated range.
  Annotation describe(std::chrono::year_month_day date, bool traditional = false);

} // namespace lunar_calendar
