#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <common/schedule_dto.hpp>

namespace client {

  class IImportantLessonsStorage {
  public:
    virtual ~IImportantLessonsStorage() = default;

    virtual bool is_important(std::string_view key) const = 0;
    virtual bool is_important(const common::LessonItem& lesson) const = 0;

    virtual bool toggle_important(std::string_view key) = 0;
    virtual bool toggle_important(const common::LessonItem& lesson) = 0;

    virtual void set_important(std::string_view key, bool important) = 0;

    virtual std::vector<std::string> get_all_important() const = 0;

    static std::string make_lesson_key(const common::LessonItem& lesson) {
      if (lesson.typeObj.has_value() && !lesson.typeObj->abbr.empty()) {
        return lesson.subject + " (" + lesson.typeObj->abbr + ")";
      }
      return lesson.subject;
    }
  };

}