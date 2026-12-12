#include <client/storage/file_token_storage.hpp>

#include <algorithm>
#include <cstdlib>
#include <fstream>

namespace client {

  namespace {

    std::string trim(std::string_view str) {
      auto start = std::find_if_not(str.begin(), str.end(),
          [](unsigned char ch) { return std::isspace(ch); });
      auto end = std::find_if_not(str.rbegin(), str.rend(), [](unsigned char ch) {
        return std::isspace(ch);
      }).base();

      return (start < end) ? std::string(start, end) : std::string{};
    }

  }

  FileTokenStorage::FileTokenStorage(std::filesystem::path custom_path) :
    path_(custom_path.empty() ? get_default_token_path() : std::move(custom_path)) {}

  std::filesystem::path FileTokenStorage::get_default_token_path() {
    std::filesystem::path base_dir;

#if defined(_WIN32)
    const char* appdata = std::getenv("APPDATA");
    if (appdata && *appdata) {
      base_dir = std::filesystem::path(appdata);
    } else {
      const char* userprofile = std::getenv("USERPROFILE");
      base_dir = (userprofile && *userprofile) ? std::filesystem::path(userprofile)
                                               : std::filesystem::current_path();
    }
#else
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) {
      base_dir = std::filesystem::path(xdg);
    } else {
      const char* home = std::getenv("HOME");
      base_dir = (home && *home) ? (std::filesystem::path(home) / ".config")
                                 : std::filesystem::current_path();
    }
#endif

    return base_dir / "ruz-spbstu-tracker" / "token";
  }

  std::optional<std::string> FileTokenStorage::load_token() {
    std::error_code ec;
    if (!std::filesystem::exists(path_, ec) ||
        !std::filesystem::is_regular_file(path_, ec)) {
      return std::nullopt;
    }

    std::ifstream file(path_);
    if (!file.is_open()) {
      return std::nullopt;
    }

    std::string token;
    std::getline(file, token);
    token = trim(token);

    if (token.empty()) {
      return std::nullopt;
    }

    return token;
  }

  bool FileTokenStorage::save_token(std::string_view token) {
    std::string cleaned_token = trim(token);
    if (cleaned_token.empty()) {
      return false;
    }

    std::error_code ec;
    auto parent_dir = path_.parent_path();
    if (!parent_dir.empty()) {
      std::filesystem::create_directories(parent_dir, ec);
      if (ec) {
        return false;
      }
    }

    std::ofstream file(path_, std::ios::trunc);
    if (!file.is_open()) {
      return false;
    }

    file << cleaned_token << "\n";
    return file.good();
  }

  bool FileTokenStorage::clear_token() {
    std::error_code ec;
    return std::filesystem::remove(path_, ec);
  }

  bool FileTokenStorage::has_token() const {
    std::error_code ec;
    return std::filesystem::exists(path_, ec) &&
           std::filesystem::is_regular_file(path_, ec) &&
           std::filesystem::file_size(path_, ec) > 0;
  }

}