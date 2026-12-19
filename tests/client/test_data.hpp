#pragma once

#include <common/directory_dto.hpp>
#include <common/favorites_dto.hpp>
#include <common/schedule_dto.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace client_test {

  [[nodiscard]] inline common::FavoriteItem favorite(
      int64_t id, std::string type, int64_t object_id, std::string name) {
    return common::FavoriteItem{ id, std::move(type),
      common::FavoriteObject{ object_id, std::move(name) } };
  }

  [[nodiscard]] inline common::FavoritesResponse favorites_response(
      std::vector<common::FavoriteItem> items) {
    return common::FavoritesResponse{ std::move(items) };
  }

  [[nodiscard]] inline common::ScheduleResponse schedule_for_week(std::string date_start) {
    common::ScheduleResponse schedule;
    schedule.week.date_start = std::move(date_start);
    return schedule;
  }

  [[nodiscard]] inline common::LessonItem lesson(std::string subject) {
    common::LessonItem item;
    item.subject = std::move(subject);
    return item;
  }

  [[nodiscard]] inline common::FacultyGroupEntry faculty_with_group(
      int64_t group_id, std::string group_name) {
    common::FacultyGroupEntry entry;
    entry.faculty = common::FacultyInfo{ 125, "Institute", "INS" };
    common::GroupItem group;
    group.id = group_id;
    group.name = std::move(group_name);
    entry.groups.push_back(std::move(group));
    return entry;
  }

}
