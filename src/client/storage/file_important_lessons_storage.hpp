#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <client/storage/important_lessons_storage.hpp>

namespace client {

  class FileImportantLessonsStorage : public IImportantLessonsStorage {
  public:
    explicit FileImportantLessonsStorage(std::filesystem::path custom_path = {});

    bool is_important(std::string_view key) const override;
    bool is_important(const common::LessonItem& lesson) const override;

    bool toggle_important(std::string_view key) override;
    bool toggle_important(const common::LessonItem& lesson) override;

    void set_important(std::string_view key, bool important) override;

    std::vector<std::string> get_all_important() const override;

    const std::filesystem::path& get_path() const noexcept { return path_; }
    static std::filesystem::path get_default_storage_path();

  private:
    void load_from_disk();
    void save_to_disk();

    std::filesystem::path path_;
    mutable std::mutex mutex_;
    std::unordered_set<std::string> important_keys_;
  };

}