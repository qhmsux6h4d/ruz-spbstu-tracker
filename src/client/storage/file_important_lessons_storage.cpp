#include <client/storage/file_important_lessons_storage.hpp>

#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>

namespace client {

  FileImportantLessonsStorage::FileImportantLessonsStorage(std::filesystem::path custom_path) :
    path_(custom_path.empty() ? get_default_storage_path() : std::move(custom_path)) {
    load_from_disk();
  }

  std::filesystem::path FileImportantLessonsStorage::get_default_storage_path() {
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

    return base_dir / "ruz-spbstu-tracker" / "important_lessons.json";
  }

  bool FileImportantLessonsStorage::is_important(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return important_keys_.find(std::string(key)) != important_keys_.end();
  }

  bool FileImportantLessonsStorage::is_important(const common::LessonItem& lesson) const {
    std::lock_guard<std::mutex> lock(mutex_);

    if (important_keys_.find(make_lesson_key(lesson)) != important_keys_.end()) {
      return true;
    }
    return important_keys_.find(lesson.subject) != important_keys_.end();
  }

  bool FileImportantLessonsStorage::toggle_important(std::string_view key) {
    bool now_important = false;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      std::string k(key);
      auto it = important_keys_.find(k);
      if (it != important_keys_.end()) {
        important_keys_.erase(it);
        now_important = false;
      } else {
        important_keys_.insert(std::move(k));
        now_important = true;
      }
    }
    save_to_disk();
    return now_important;
  }

  bool FileImportantLessonsStorage::toggle_important(const common::LessonItem& lesson) {
    return toggle_important(make_lesson_key(lesson));
  }

  void FileImportantLessonsStorage::set_important(std::string_view key, bool important) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (important) {
        important_keys_.insert(std::string(key));
      } else {
        important_keys_.erase(std::string(key));
      }
    }
    save_to_disk();
  }

  std::vector<std::string> FileImportantLessonsStorage::get_all_important() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return std::vector<std::string>(important_keys_.begin(), important_keys_.end());
  }

  void FileImportantLessonsStorage::load_from_disk() {
    std::lock_guard<std::mutex> lock(mutex_);
    important_keys_.clear();

    std::error_code ec;
    if (!std::filesystem::exists(path_, ec) || !std::filesystem::is_regular_file(path_, ec)) {
      return;
    }

    std::ifstream file(path_);
    if (!file.is_open()) {
      return;
    }

    try {
      auto j = nlohmann::json::parse(file);
      if (j.contains("important_keys") && j["important_keys"].is_array()) {
        for (const auto& item : j["important_keys"]) {
          if (item.is_string()) {
            important_keys_.insert(item.get<std::string>());
          }
        }
      }
    } catch (...) {
    }
  }

  void FileImportantLessonsStorage::save_to_disk() {
    std::lock_guard<std::mutex> lock(mutex_);

    std::error_code ec;
    auto parent_dir = path_.parent_path();
    if (!parent_dir.empty()) {
      std::filesystem::create_directories(parent_dir, ec);
      if (ec) return;
    }

    std::ofstream file(path_, std::ios::trunc);
    if (!file.is_open()) return;

    nlohmann::json j;
    j["important_keys"] = std::vector<std::string>(important_keys_.begin(), important_keys_.end());

    file << j.dump(2) << "\n";
  }

}