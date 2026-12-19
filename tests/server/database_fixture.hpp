#pragma once

#include <server/database.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <optional>
#include <random>
#include <sstream>
#include <string>

namespace server_test {

  [[nodiscard]] inline std::optional<std::string> database_url() {
    const char* url = std::getenv("RUZ_TEST_DATABASE_URL");
    if (url == nullptr || *url == '\0')
      return std::nullopt;
    return std::string(url);
  }

  [[nodiscard]] inline std::string random_token() {
    std::random_device device;
    std::mt19937_64 generator(device());
    std::ostringstream token;
    token << std::hex << std::setfill('0');
    for (int part = 0; part < 4; ++part)
      token << std::setw(16) << generator();
    return token.str();
  }

  [[nodiscard]] inline std::string unique_name(const std::string& prefix) {
    return prefix + "-" + random_token().substr(0, 16);
  }

  class DatabaseFixture : public testing::Test {
  protected:
    void SetUp() override {
      const auto url = database_url();
      if (!url)
        GTEST_SKIP() << "Set RUZ_TEST_DATABASE_URL to run the PostgreSQL tests";
      database.emplace(*url);
    }

    std::optional<server::Database> database;
  };

}
