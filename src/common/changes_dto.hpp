#pragma once

#include <cstdint>
#include <optional>
#include <vector>
#include <common/schedule_dto.hpp>
#include <nlohmann/json.hpp>

namespace common {

  struct ChangeItem {
    int64_t change_id = 0;
    WeekInfo week;
    std::vector<DaySchedule> days;
    std::optional<TargetRef> group;
    std::optional<TargetRef> teacher;
  };

  void to_json(nlohmann::json& j, const ChangeItem& c);
  void from_json(const nlohmann::json& j, ChangeItem& c);

}