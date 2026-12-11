#include "shell/calendar/calendar_view.h"

#include "calendar/calendar_types.h"
#include "calendar/lunar_calendar.h"
#include "config/config_service.h"
#include "compositors/compositor_platform.h"
#include "core/deferred_call.h"
#include "core/ui_phase.h"
#include "cursor-shape-v1-client-protocol.h"
#include "i18n/i18n.h"
#include "net/url_open.h"
#include "render/core/color.h"
#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "time/time_format.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/grid_tile.h"
#include "ui/controls/grid_view.h"
#include "ui/controls/label.h"
#include "ui/controls/scroll_view.h"
#include "ui/controls/separator.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <ctime>
#include <format>
#include <linux/input-event-codes.h>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

  lunar_calendar::Annotation lunarAnnotation(calendar_view::Date date) {
    const auto civil = std::chrono::year{date.year} / std::chrono::month{static_cast<unsigned>(date.month + 1)}
        / std::chrono::day{static_cast<unsigned>(date.day)};
    return lunar_calendar::describe(civil, i18n::Service::instance().language() == "zh-Hant");
  }

  int daysInMonth(int year, int month) {
    const auto last =
        std::chrono::year{year} / std::chrono::month{static_cast<unsigned>(month + 1)} / std::chrono::last;
    return static_cast<int>(static_cast<unsigned>(last.day()));
  }

  std::string monthName(int month) {
    if (month < 0 || month > 11) {
      return {};
    }
    std::tm value{};
    value.tm_mon = month;
    value.tm_mday = 1;
#ifdef __GLIBC__
    return formatStrftime("%OB", value);
#else
    return formatStrftime("%B", value);
#endif
  }

  constexpr float kPassedEventAlpha = 0.55F;

  std::chrono::system_clock::time_point nextLocalMidnight(std::chrono::system_clock::time_point time) {
    const std::time_t raw = std::chrono::system_clock::to_time_t(time);
    std::tm local{};
    if (localtime_r(&raw, &local) == nullptr) {
      return time + std::chrono::hours{24};
    }
    local.tm_hour = 0;
    local.tm_min = 0;
    local.tm_sec = 0;
    ++local.tm_mday;
    local.tm_isdst = -1;
    const std::time_t next = std::mktime(&local);
    return next == static_cast<std::time_t>(-1) ? time + std::chrono::hours{24}
                                                : std::chrono::system_clock::from_time_t(next);
  }

  std::chrono::system_clock::time_point eventEndInstant(const CalendarEvent& event) {
    if (!event.allDay) {
      return std::max(event.end, event.start);
    }
    if (event.end > event.start) {
      return event.end;
    }
    return nextLocalMidnight(event.start);
  }

  int localDateKey(std::chrono::system_clock::time_point time) {
    const std::time_t raw = std::chrono::system_clock::to_time_t(time);
    std::tm value{};
    localtime_r(&raw, &value);
    return calendar_view::dateKey({.year = value.tm_year + 1900, .month = value.tm_mon, .day = value.tm_mday});
  }

  std::pair<int, int> eventDayRange(const CalendarEvent& event) {
    const int start = localDateKey(event.start);
    auto endTime = event.end;
    if (event.allDay && event.end > event.start) {
      endTime -= std::chrono::hours{24};
    }
    return {start, std::max(start, localDateKey(endTime))};
  }

  ColorSpec eventColor(const CalendarEvent& event, float alpha = 1.0F) {
    ColorSpec spec = colorSpecFromRole(ColorRole::Primary);
    if (Color color; !event.colorHex.empty() && tryParseHexColor(event.colorHex, color)) {
      spec = fixedColorSpec(color);
    } else if (const auto role = colorRoleFromToken(event.colorHex); role.has_value()) {
      spec = colorSpecFromRole(*role);
    }
    spec.alpha = alpha;
    return spec;
  }

  std::unique_ptr<Flex> spacer(float width, float height) {
    auto result = ui::column({});
    result->setSize(width, height);
    return result;
  }

} // namespace

namespace calendar_view {

  State stateForOffset(int monthOffset) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);

    State state;
    state.current = {.year = local.tm_year + 1900, .month = local.tm_mon, .day = local.tm_mday};

    const auto currentMonth =
        std::chrono::year{state.current.year} / std::chrono::month{static_cast<unsigned>(state.current.month + 1)};
    const auto displayDate =
        std::chrono::year_month_day((currentMonth + std::chrono::months{monthOffset}) / std::chrono::day{1});
    state.displayYear = static_cast<int>(static_cast<std::int32_t>(displayDate.year()));
    state.displayMonth = static_cast<int>(static_cast<unsigned>(displayDate.month())) - 1;
    state.displayWeekday = static_cast<int>(std::chrono::weekday(std::chrono::sys_days{displayDate}).c_encoding());
    state.isCurrentMonth = state.displayYear == state.current.year && state.displayMonth == state.current.month;
    return state;
  }

  bool showLunarDates(const ConfigService* config) {
    if (config && config->config().calendar.showLunarDates.has_value()) {
      return *config->config().calendar.showLunarDates;
    }
    return i18n::Service::instance().language().starts_with("zh");
  }

  int dateKey(Date date) noexcept { return date.year * 10000 + (date.month + 1) * 100 + date.day; }

  bool eventPassed(const CalendarEvent& event, std::chrono::system_clock::time_point now) {
    return eventEndInstant(event) < now;
  }

  bool eventHiddenAsPast(
      const CalendarEvent& event, std::chrono::system_clock::time_point now, bool hidePast, int thresholdMinutes
  ) {
    if (!hidePast) {
      return false;
    }
    return eventEndInstant(event) < now - std::chrono::minutes{std::max(thresholdMinutes, 0)};
  }

  int countHiddenPastEvents(
      const CalendarSnapshot& snapshot, Date selected, std::chrono::system_clock::time_point now, bool hidePast,
      int thresholdMinutes
  ) {
    const int selectedKey = dateKey(selected);
    if (!hidePast || selectedKey != localDateKey(now)) {
      return 0;
    }
    int count = 0;
    for (const CalendarEvent& event : snapshot.events) {
      const auto [start, end] = eventDayRange(event);
      if (selectedKey >= start && selectedKey <= end && eventHiddenAsPast(event, now, hidePast, thresholdMinutes)) {
        ++count;
      }
    }
    return count;
  }

  void rebuildMonth(const MonthBuildOptions& options) {
    uiAssertNotRendering("calendar_view::rebuildMonth");
    while (!options.grid.children().empty()) {
      options.grid.removeChild(options.grid.children().front().get());
    }

    const State state = stateForOffset(options.monthOffset);
    const int year = state.displayYear;
    const int month = state.displayMonth;
    options.monthLabel.setText(monthName(month) + " " + std::to_string(year));
    const bool focusedOnToday = options.monthOffset == 0 && options.selected == state.current;
    if (focusedOnToday) {
      options.monthLabel.clearTooltip();
    } else {
      options.monthLabel.setTooltip(i18n::tr("control-center.calendar.today"));
    }

    const MonthLayout& layout = options.layout;
    const float weekOverhead = options.showWeekNumbers
        ? layout.weekColumnWidth + layout.weekLaneInset + layout.weekDividerWidth + layout.weekDaysGap
        : 0.0F;
    const float dayGridWidth = std::max(0.0F, layout.width - weekOverhead);

    const int firstDayOfWeek = localeFirstDayOfWeek();
    std::array<std::string, 7> weekdays;
    for (int index = 0; index < 7; ++index) {
      std::tm value{};
      value.tm_wday = (firstDayOfWeek + index) % 7;
      value.tm_mday = 1;
      weekdays[static_cast<std::size_t>(index)] = formatStrftime("%a", value);
    }

    auto weekdayRow = std::make_unique<GridView>();
    weekdayRow->setColumns(weekdays.size());
    weekdayRow->setColumnGap(layout.gap);
    weekdayRow->setStretchItems(true);
    weekdayRow->setSize(dayGridWidth, layout.weekdayHeight);
    weekdayRow->setMinCellHeight(layout.weekdayHeight);
    for (std::size_t index = 0; index < weekdays.size(); ++index) {
      auto tile = std::make_unique<GridTile>();
      tile->setDirection(FlexDirection::Vertical);
      tile->setAlign(FlexAlign::Center);
      tile->setJustify(FlexJustify::Center);
      const int weekday = (firstDayOfWeek + static_cast<int>(index)) % 7;
      tile->addChild(
          ui::label({
              .text = weekdays[index],
              .fontSize = Style::fontSizeCaption * options.scale,
              .fontWeight = FontWeight::Medium,
              .fontFamily = options.fontFamily,
              .color =
                  colorSpecFromRole(weekday == 0 || weekday == 6 ? ColorRole::Secondary : ColorRole::OnSurfaceVariant),
              .maxLines = 1,
          })
      );
      weekdayRow->addChild(std::move(tile));
    }

    const int firstWeekdayOffset = (state.displayWeekday - firstDayOfWeek + 7) % 7;
    const int previousMonth = month == 0 ? 11 : month - 1;
    const int previousYear = month == 0 ? year - 1 : year;
    const int previousDays = daysInMonth(previousYear, previousMonth);
    const int monthDays = daysInMonth(year, month);
    const int nextMonth = month == 11 ? 0 : month + 1;
    const int nextYear = month == 11 ? year + 1 : year;

    std::array<std::vector<ColorSpec>, 32> eventDots;
    if (options.snapshot != nullptr) {
      const int firstKey = dateKey({.year = year, .month = month, .day = 1});
      const int lastKey = dateKey({.year = year, .month = month, .day = monthDays});
      const auto now = std::chrono::system_clock::now();
      for (const CalendarEvent& event : options.snapshot->events) {
        const auto [eventStart, eventEnd] = eventDayRange(event);
        if (eventEnd < firstKey || eventStart > lastKey) {
          continue;
        }
        const float eventAlpha = eventPassed(event, now) ? kPassedEventAlpha : 1.0F;
        const ColorSpec color = eventColor(event, eventAlpha);
        for (int day = 1; day <= monthDays; ++day) {
          const int key = dateKey({.year = year, .month = month, .day = day});
          auto& dots = eventDots[static_cast<std::size_t>(day)];
          if (key >= eventStart && key <= eventEnd && dots.size() < 3) {
            dots.push_back(color);
          }
        }
      }
    }

    auto dayGrid = std::make_unique<GridView>();
    dayGrid->setColumns(7);
    dayGrid->setColumnGap(layout.gap);
    dayGrid->setStretchItems(true);
    dayGrid->setSize(dayGridWidth, 6.0F * layout.dayCellHeight + 5.0F * layout.gap);
    dayGrid->setMinCellHeight(layout.dayCellHeight);

    int inMonthDay = 1;
    int trailingDay = 1;
    for (int index = 0; index < 42; ++index) {
      Date date{.year = year, .month = month};
      int monthShift = 0;
      bool inMonth = false;
      if (index < firstWeekdayOffset) {
        date.day = previousDays - firstWeekdayOffset + index + 1;
        date.year = previousYear;
        date.month = previousMonth;
        monthShift = -1;
      } else if (inMonthDay > monthDays) {
        date.day = trailingDay++;
        date.year = nextYear;
        date.month = nextMonth;
        monthShift = 1;
      } else {
        date.day = inMonthDay++;
        inMonth = true;
      }

      auto tile = std::make_unique<GridTile>();
      tile->setDirection(FlexDirection::Vertical);
      tile->setAlign(FlexAlign::Center);
      tile->setJustify(FlexJustify::Center);

      const auto lunar = options.showLunarDates ? lunarAnnotation(date) : lunar_calendar::Annotation{};
      const bool annotated = !lunar.caption.empty();
      const float columnWidth = (dayGridWidth - 6 * layout.gap) / 7;
      const float captionFont = Style::fontSizeMini * options.scale;
      tile->setGap(annotated ? 0.0F : layout.dotGap);
      // Fit the caption and the existing event dots within the same six-row grid.
      const float dayHeight = annotated
          ? std::min(layout.dayButtonSize, layout.dayCellHeight - std::ceil(captionFont * 1.4F) - layout.dotDiameter)
          : layout.dayButtonSize;
      auto button = ui::button({
          .text = std::to_string(date.day),
          .fontSize = annotated ? std::min(Style::fontSizeBody * options.scale, dayHeight * 0.8F)
                                : Style::fontSizeBody * options.scale,
          .contentAlign = ButtonContentAlign::Center,
          .variant = ButtonVariant::Ghost,
          .minWidth = layout.dayButtonSize,
          .minHeight = dayHeight,
          .padding = 0.0F,
          .styleRadius = Style::radiusMd,
          .styleRadiusScale = options.scale,
          .width = layout.dayButtonSize,
          .height = dayHeight,
      });
      if (annotated) {
        button->setControlHeight(dayHeight);
        button->setTooltip(lunar.detail);
      }
      if (button->label() != nullptr) {
        button->label()->setFontFamily(options.fontFamily);
      }

      if (!inMonth) {
        Button::ButtonPalette muted = Button::defaultPalette(ButtonVariant::Ghost);
        muted.normal.label = colorSpecFromRole(ColorRole::OnSurfaceVariant, 0.75F);
        button->setCustomPalette(muted);
      } else if (options.selected == date) {
        button->setVariant(ButtonVariant::Primary);
      } else {
        if (state.isCurrentMonth && date.day == state.current.day) {
          Button::ButtonPalette today = Button::defaultPalette(ButtonVariant::Ghost);
          today.normal.label = colorSpecFromRole(ColorRole::Primary);
          button->setCustomPalette(today);
        }
        if (button->label() != nullptr) {
          button->label()->setFontWeight(FontWeight::Bold);
        }
      }

      const auto selectDate = [callback = options.onDateSelected, date, monthShift] {
        if (callback) {
          callback(date, monthShift);
        }
      };
      button->setOnClick(selectDate);
      if (options.onDateRightClicked) {
        button->setOnRightClick([callback = options.onDateRightClicked, date] { callback(date); });
      }
      tile->addChild(std::move(button));

      if (annotated) {
        auto caption = ui::label({
            .text = lunar.caption, .fontSize = captionFont, .fontFamily = options.fontFamily,
            .color = colorSpecFromRole(lunar.special ? ColorRole::Primary : ColorRole::OnSurfaceVariant,
                                       inMonth ? 1.0F : 0.65F),
            .maxWidth = std::max(1.0F, columnWidth), .maxLines = 1, .textAlign = TextAlign::Center,
        });
        caption->setTooltip(lunar.detail);
        caption->setHitTestVisible(true);
        caption->setCursorShape(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER);
        caption->setAcceptedButtons(InputArea::buttonMask({BTN_LEFT, BTN_RIGHT}));
        caption->setOnClick([selectDate, rightClick = options.onDateRightClicked, date](const InputArea::PointerData& p) {
          if (p.button == BTN_LEFT) selectDate();
          if (p.button == BTN_RIGHT && rightClick) rightClick(date);
        });
        tile->addChild(std::move(caption));
      }

      auto dots = ui::row({
          .align = FlexAlign::Center,
          .justify = FlexJustify::Center,
          .gap = layout.dotGap,
      });
      dots->setSize(layout.dayButtonSize, layout.dotDiameter);
      if (inMonth) {
        for (const ColorSpec& color : eventDots[static_cast<std::size_t>(date.day)]) {
          dots->addChild(
              ui::box({
                  .fill = color,
                  .radius = layout.dotDiameter * 0.5F,
                  .width = layout.dotDiameter,
                  .height = layout.dotDiameter,
              })
          );
        }
      }
      auto dotArea = ui::inputArea({});
      dotArea->setSize(layout.dayButtonSize, layout.dotDiameter);
      dotArea->setOnClick([selectDate](const InputArea::PointerData&) { selectDate(); });
      dotArea->addChild(std::move(dots));
      tile->addChild(std::move(dotArea));
      dayGrid->addChild(std::move(tile));
    }

    const float gridHeight = layout.weekdayHeight + layout.gap + 6.0F * layout.dayCellHeight + 5.0F * layout.gap;
    auto days = ui::column({.gap = layout.gap});
    days->setSize(dayGridWidth, gridHeight);
    days->addChild(std::move(weekdayRow));
    days->addChild(std::move(dayGrid));

    if (options.showWeekNumbers) {
      auto weekColumn = ui::column({.align = FlexAlign::Center, .gap = layout.gap});
      weekColumn->addChild(spacer(layout.weekColumnWidth, layout.weekdayHeight));

      const int thursdayColumn = (4 - firstDayOfWeek + 7) % 7;
      const auto firstThursday =
          std::chrono::sys_days(std::chrono::year{year} / std::chrono::month{static_cast<unsigned>(month + 1)} / 1)
          - std::chrono::days{firstWeekdayOffset}
          + std::chrono::days{thursdayColumn};
      for (int row = 0; row < 6; ++row) {
        auto labelBox = ui::column({.align = FlexAlign::Center, .justify = FlexJustify::Center});
        labelBox->setSize(layout.weekColumnWidth, layout.dayButtonSize);
        labelBox->addChild(
            ui::label({
                .text = std::format("{:%V}", firstThursday + std::chrono::days{row * 7}),
                .fontSize = Style::fontSizeCaption * options.scale,
                .fontFamily = options.fontFamily,
                .color = colorSpecFromRole(ColorRole::OnSurfaceVariant, 0.7F),
                .maxLines = 1,
            })
        );
        auto weekCell = ui::column({
            .align = FlexAlign::Center,
            .justify = FlexJustify::Center,
            .gap = layout.dotGap,
        });
        weekCell->setSize(layout.weekColumnWidth, layout.dayCellHeight);
        weekCell->addChild(std::move(labelBox));
        weekCell->addChild(spacer(layout.weekColumnWidth, layout.dotDiameter));
        weekColumn->addChild(std::move(weekCell));
      }
      weekColumn->setSize(layout.weekColumnWidth, gridHeight);

      auto row = ui::row({.gap = 0.0F});
      row->setSize(layout.width, gridHeight);
      row->addChild(std::move(weekColumn));
      if (layout.weekLaneInset > 0.0F) {
        row->addChild(spacer(layout.weekLaneInset, gridHeight));
      }
      if (layout.weekDividerWidth > 0.0F) {
        row->addChild(
            ui::separator({
                .thickness = layout.weekDividerWidth,
                .orientation = SeparatorOrientation::VerticalRule,
                .width = layout.weekDividerWidth,
                .height = gridHeight,
            })
        );
      }
      if (layout.weekDaysGap > 0.0F) {
        row->addChild(spacer(layout.weekDaysGap, gridHeight));
      }
      row->addChild(std::move(days));
      options.grid.addChild(std::move(row));
    } else {
      options.grid.addChild(std::move(days));
    }
    options.grid.setSize(layout.width, gridHeight);
  }

  namespace {

    // Row at the top of the list: "Show N past events" / "Hide N past events"; clicking flips state->showHiddenPast.
    // Left-aligned with no resting fill so it reads like the event rows below it.
    std::unique_ptr<Flex> buildHiddenPastToggle(const EventListBuildOptions& options, int count, bool expanded) {
      const float scale = options.scale;
      const std::string text = i18n::trp(
          expanded ? "control-center.calendar.hide-past-events" : "control-center.calendar.show-past-events",
          static_cast<long>(count)
      );
      Flex* chip = nullptr;
      Label* label = nullptr;
      Glyph* glyph = nullptr;
      auto node = ui::row(
          {.out = &chip,
           .align = FlexAlign::Center,
           .justify = FlexJustify::Start,
           .gap = Style::spaceSm * scale,
           .paddingV = Style::spaceXs * scale,
           .styleRadius = Style::radiusSm,
           .styleRadiusScale = scale},
          ui::glyph({
              .out = &glyph,
              .glyph = expanded ? "chevron-up" : "chevron-down",
              .glyphSize = Style::fontSizeCaption * scale,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
              .flexGrow = 0.0F,
          }),
          ui::label({
              .out = &label,
              .text = text,
              .fontSize = Style::fontSizeCaption * scale,
              .fontFamily = options.fontFamily,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
              .maxLines = 1,
          })
      );

      auto area = ui::inputArea({});
      area->setParticipatesInLayout(false);
      area->setZIndex(1);
      area->setCursorShape(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER);
      const auto setHovered = [chip, label, glyph, requestRedraw = options.requestRedraw](bool hovered) {
        if (hovered) {
          chip->setFill(colorSpecFromRole(ColorRole::Hover));
        } else {
          chip->clearFill();
        }
        const ColorSpec color = colorSpecFromRole(hovered ? ColorRole::OnHover : ColorRole::OnSurfaceVariant);
        label->setColor(color);
        glyph->setColor(color);
        if (requestRedraw) {
          requestRedraw();
        }
      };
      area->setOnEnter([setHovered](const InputArea::PointerData&) { setHovered(true); });
      area->setOnLeave([setHovered] { setHovered(false); });
      area->setOnClick([state = options.state, toggle = options.onToggleHiddenPast](const InputArea::PointerData&) {
        state->showHiddenPast = !state->showHiddenPast;
        if (toggle) {
          toggle();
        }
      });
      options.state->linkOverlays.push_back({.row = chip, .area = area.get()});
      chip->addChild(std::move(area));
      return node;
    }

  } // namespace

  void rebuildEventList(const EventListBuildOptions& options) {
    uiAssertNotRendering("calendar_view::rebuildEventList");
    Flex* content = options.scroll.content();
    if (content == nullptr || !options.selected.valid()) {
      return;
    }
    content->setDirection(FlexDirection::Vertical);
    content->setAlign(FlexAlign::Stretch);
    content->setGap(Style::spaceSm * options.scale);
    if (options.state != nullptr) {
      options.state->linkOverlays.clear();
    }
    while (!content->children().empty()) {
      content->removeChild(content->children().front().get());
    }

    std::tm selected{};
    selected.tm_year = options.selected.year - 1900;
    selected.tm_mon = options.selected.month;
    selected.tm_mday = options.selected.day;
    selected.tm_isdst = -1;
    const std::time_t selectedRaw = std::mktime(&selected);
    if (options.title != nullptr) {
      options.title->setText(formatLocalUnixTime(static_cast<std::int64_t>(selectedRaw), options.dateFormat));
    }

    const float dotWidth = Style::spaceXs * options.scale;
    const float rowGap = Style::spaceSm * options.scale;
    const float textMaxWidth =
        std::max(40.0F, options.scroll.contentViewportWidth(options.reserveScrollbarGutter) - dotWidth - rowGap);
    if (options.showLunarDates) {
      const auto lunar = lunarAnnotation(options.selected);
      if (!lunar.detail.empty()) {
        content->addChild(ui::label({
            .text = lunar.detail, .fontSize = Style::fontSizeCaption * options.scale, .fontFamily = options.fontFamily,
            .color = colorSpecFromRole(ColorRole::Secondary), .maxWidth = textMaxWidth,
        }));
      }
    }
    const float linkGlyphSize = Style::fontSizeCaption * options.scale;
    const float linkGlyphGap = Style::spaceXs * options.scale;
    const int selectedKey = dateKey(options.selected);
    const auto now = std::chrono::system_clock::now();
    const bool selectedIsToday = selectedKey == localDateKey(now);
    bool hasEvents = false;
    const bool expanded = options.state != nullptr && options.state->showHiddenPast;
    if (options.snapshot != nullptr && options.state != nullptr) {
      const int hiddenCount = countHiddenPastEvents(
          *options.snapshot, options.selected, now, options.hidePastEvents, options.pastEventsThresholdMinutes
      );
      if (hiddenCount > 0) {
        content->addChild(buildHiddenPastToggle(options, hiddenCount, expanded));
      }
    }
    if (options.snapshot != nullptr) {
      for (const CalendarEvent& event : options.snapshot->events) {
        const auto [start, end] = eventDayRange(event);
        if (selectedKey < start || selectedKey > end) {
          continue;
        }
        if (selectedIsToday
            && !expanded
            && eventHiddenAsPast(event, now, options.hidePastEvents, options.pastEventsThresholdMinutes)) {
          continue;
        }
        hasEvents = true;
        const std::string& link = event.url.empty() ? event.webUrl : event.url;
        const bool hasLink = options.state != nullptr && !link.empty();
        const float timeMaxWidth =
            hasLink ? std::max(40.0F, textMaxWidth - linkGlyphSize - linkGlyphGap) : textMaxWidth;
        const float eventAlpha = eventPassed(event, now) ? kPassedEventAlpha : 1.0F;

        std::string timeText;
        if (event.allDay) {
          timeText = i18n::tr("control-center.calendar.all-day");
        } else {
          const std::time_t raw = std::chrono::system_clock::to_time_t(event.start);
          timeText = formatLocalUnixTime(static_cast<std::int64_t>(raw), options.timeFormat);
        }

        const bool showLocation = options.showEventsLocation
            && !event.location.empty()
            && event.location != link
            && !event.location.starts_with("http://")
            && !event.location.starts_with("https://");

        Label* locationLabel = nullptr;
        Label* timeLabel = nullptr;
        Glyph* linkGlyph = nullptr;
        Label* titleLabel = nullptr;
        auto time = ui::label({
            .out = &timeLabel,
            .text = timeText,
            .fontSize = Style::fontSizeCaption * options.scale,
            .fontFamily = options.fontFamily,
            .color = colorSpecFromRole(ColorRole::OnSurfaceVariant, eventAlpha),
            .maxWidth = timeMaxWidth,
            .maxLines = 1,
        });
        std::unique_ptr<Node> timeLine = std::move(time);
        if (hasLink) {
          timeLine = ui::row(
              {.align = FlexAlign::Center, .gap = linkGlyphGap}, std::move(timeLine),
              ui::glyph({
                  .out = &linkGlyph,
                  .glyph = "external-link",
                  .glyphSize = linkGlyphSize,
                  .color = colorSpecFromRole(ColorRole::OnSurfaceVariant, eventAlpha),
                  .flexGrow = 0.0F,
              })
          );
        }

        auto details = ui::column(
            {.align = FlexAlign::Start, .gap = Style::spaceXs * 0.5F * options.scale, .flexGrow = 1.0F},
            ui::label({
                .out = &titleLabel,
                .text = event.title.empty() ? i18n::tr("control-center.calendar.events") : event.title,
                .fontSize = Style::fontSizeBody * options.scale,
                .fontFamily = options.fontFamily,
                .color = colorSpecFromRole(ColorRole::OnSurface, eventAlpha),
                .maxWidth = textMaxWidth,
                .maxLines = 3,
            }),
            std::move(timeLine)
        );
        if (showLocation) {
          details->addChild(
              ui::label({
                  .out = &locationLabel,
                  .text = event.location,
                  .fontSize = Style::fontSizeCaption * options.scale,
                  .fontFamily = options.fontFamily,
                  .color = colorSpecFromRole(ColorRole::OnSurfaceVariant, eventAlpha),
                  .maxWidth = textMaxWidth,
                  .maxLines = 2,
              })
          );
        }

        Flex* eventRow = nullptr;
        auto eventRowNode = ui::row(
            {.out = &eventRow, .align = FlexAlign::Stretch, .gap = rowGap},
            ui::box({
                .fill = eventColor(event, eventAlpha),
                .radius = dotWidth * 0.5F,
                .width = dotWidth,
                .flexGrow = 0.0F,
            }),
            std::move(details)
        );
        if (hasLink && eventRow != nullptr) {
          auto area = ui::inputArea({});
          area->setParticipatesInLayout(false);
          area->setZIndex(1);
          area->setCursorShape(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER);
          area->setTooltip(link);

          Flex* row = eventRow;
          row->setStyleRadius(Style::radiusSm, options.scale);
          const auto setHovered = [row, titleLabel, timeLabel, locationLabel, linkGlyph, eventAlpha,
                                   requestRedraw = options.requestRedraw](bool hovered) {
            if (hovered) {
              row->setFill(colorSpecFromRole(ColorRole::Hover));
            } else {
              row->clearFill();
            }
            const ColorSpec titleColor =
                colorSpecFromRole(hovered ? ColorRole::OnHover : ColorRole::OnSurface, eventAlpha);
            const ColorSpec detailColor =
                colorSpecFromRole(hovered ? ColorRole::OnHover : ColorRole::OnSurfaceVariant, eventAlpha);
            titleLabel->setColor(titleColor);
            timeLabel->setColor(detailColor);
            if (locationLabel != nullptr) {
              locationLabel->setColor(detailColor);
            }
            linkGlyph->setColor(detailColor);
            if (requestRedraw) {
              requestRedraw();
            }
          };
          area->setOnEnter([setHovered](const InputArea::PointerData&) { setHovered(true); });
          area->setOnLeave([setHovered] { setHovered(false); });
          area->setOnClick([platform = options.platform, url = link](const InputArea::PointerData&) {
            // The token request dispatches Wayland events, which can destroy the input dispatcher running this click.
            DeferredCall::callLater([platform, url] {
              const std::string token = platform != nullptr
                  ? platform->requestActivationToken(platform->lastPointerSurface())
                  : std::string{};
              (void)net::openInBrowser(url, token);
            });
          });

          options.state->linkOverlays.push_back({.row = row, .area = area.get()});
          eventRow->addChild(std::move(area));
        }
        content->addChild(std::move(eventRowNode));
      }
    }

    if (!hasEvents) {
      content->addChild(
          ui::label({
              .text = i18n::tr("control-center.calendar.no-events"),
              .fontSize = Style::fontSizeBody * options.scale,
              .fontFamily = options.fontFamily,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
              .maxLines = 1,
          })
      );
    }
  }

  void layoutEventLinkOverlays(const EventListState& state) {
    for (const auto& [row, area] : state.linkOverlays) {
      if (row == nullptr || area == nullptr) {
        continue;
      }
      area->setPosition(0.0F, 0.0F);
      area->setFrameSize(row->width(), row->height());
    }
  }

} // namespace calendar_view
