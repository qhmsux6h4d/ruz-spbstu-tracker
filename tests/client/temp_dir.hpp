#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

namespace client_test {

  class TempDir {
  public:
    TempDir() {
      static std::atomic<int> counter{ 0 };
      const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
      const auto name =
          "ruz-test-" + std::to_string(stamp) + "-" + std::to_string(counter++);
      path_ = std::filesystem::temp_directory_path() / name;
      std::filesystem::create_directories(path_);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    ~TempDir() {
      std::error_code ec;
      std::filesystem::remove_all(path_, ec);
    }

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

  private:
    std::filesystem::path path_;
  };

}
