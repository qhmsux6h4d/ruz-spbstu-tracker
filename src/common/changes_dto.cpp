#include <common/changes_dto.hpp>

namespace common {

  void to_json(nlohmann::json& j, const ChangeItem& c) {
    j = nlohmann::json{
        {"change_id", c.change_id},
        {"week", c.week},
        {"days", c.days}};
    if (c.group.has_value()) j["group"] = *c.group;
    if (c.teacher.has_value()) j["teacher"] = *c.teacher;
  }

  void from_json(const nlohmann::json& j, ChangeItem& c) {
    c.change_id = j.value("change_id", 0);
    j.at("week").get_to(c.week);
    j.at("days").get_to(c.days);
    if (j.contains("group") && !j["group"].is_null()) {
      c.group = j["group"].get<TargetRef>();
    }
    if (j.contains("teacher") && !j["teacher"].is_null()) {
      c.teacher = j["teacher"].get<TargetRef>();
    }
  }

}