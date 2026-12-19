#include <server/ruz_client.hpp>

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <string>

namespace {

  using namespace std::chrono_literals;

  [[nodiscard]] bool is_date(server::Date date, int year, unsigned month, unsigned day) {
    const std::chrono::year_month_day calendar(date);
    return calendar == std::chrono::year_month_day(std::chrono::year(year),
                           std::chrono::month(month), std::chrono::day(day));
  }

}

TEST(ServerDates, ParsesIsoDate) {
  EXPECT_TRUE(is_date(server::parse_date("2026-12-07"), 2026, 12, 7));
  EXPECT_TRUE(is_date(server::parse_date("2026-01-31"), 2026, 1, 31));
}

TEST(ServerDates, AcceptsLeapDayOnlyInLeapYears) {
  EXPECT_TRUE(is_date(server::parse_date("2024-02-29"), 2024, 2, 29));
  EXPECT_THROW((void)server::parse_date("2025-02-29"), std::invalid_argument);
}

TEST(ServerDates, RejectsWrongFormat) {
  for (const char* text : { "", "2026-12-7", "26-12-07", "2026/12/07", "2026.12.07",
         "20261207", "2026-12-07 ", " 2026-12-07", "2026-12-07T00", "abcd-ef-gh" }) {
    EXPECT_THROW((void)server::parse_date(text), std::invalid_argument) << "date: " << text;
  }
}

TEST(ServerDates, RejectsImpossibleDates) {
  for (const char* text : { "2026-13-01", "2026-00-10", "2026-12-00", "2026-12-32",
         "2026-02-30", "2026-04-31", "0000-01-01" }) {
    EXPECT_THROW((void)server::parse_date(text), std::invalid_argument) << "date: " << text;
  }
}

TEST(ServerDates, RejectsSignsInsideNumbers) {
  EXPECT_THROW((void)server::parse_date("-001-01-01"), std::invalid_argument);
  EXPECT_THROW((void)server::parse_date("+202-12-07"), std::invalid_argument);
  EXPECT_THROW((void)server::parse_date("2026--1-07"), std::invalid_argument);
}

TEST(ServerDates, CurrentRuzDateIsTodayInMoscow) {

  const auto moscow_day = [] {
    return std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now() + std::chrono::hours(3));
  };

  const auto before = moscow_day();
  const auto current = server::current_ruz_date();
  const auto after = moscow_day();

  EXPECT_TRUE(before <= current && current <= after);
}
