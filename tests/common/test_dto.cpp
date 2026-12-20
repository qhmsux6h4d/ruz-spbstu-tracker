#include <common/schedule_dto.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

using nlohmann::json;

TEST(Dto, LessonWithOnlyRequiredFieldsGetsDefaults) {
  auto lesson = json::parse(R"({"subject": "Physics", "time_start": "10:30",
                                "time_end": "12:00"})")
                    .get<common::LessonItem>();

  EXPECT_FALSE(lesson.typeObj.has_value());
  EXPECT_EQ(lesson.type, 0);
  EXPECT_EQ(lesson.parity, 0);
  EXPECT_TRUE(lesson.additional_info.empty());
  EXPECT_TRUE(lesson.groups.empty());
  EXPECT_TRUE(lesson.teachers.empty());
  EXPECT_TRUE(lesson.auditories.empty());
}

TEST(Dto, NullTypeObjAndNullListsAreTreatedAsMissing) {
  auto lesson = json::parse(R"({"subject": "Physics", "time_start": "10:30",
                                "time_end": "12:00", "typeObj": null, "groups": null,
                                "teachers": null, "auditories": null})")
                    .get<common::LessonItem>();

  EXPECT_FALSE(lesson.typeObj.has_value());
  EXPECT_TRUE(lesson.groups.empty());
  EXPECT_TRUE(lesson.teachers.empty());
  EXPECT_TRUE(lesson.auditories.empty());
}

TEST(Dto, AuditoryBuildingIsOptional) {
  auto without = json::parse(R"({"id": 1, "name": "123"})").get<common::AuditoryInfo>();
  auto with_null =
      json::parse(R"({"id": 1, "name": "123", "building": null})").get<common::AuditoryInfo>();
  auto with_building =
      json::parse(R"({"id": 1, "name": "123", "building": {"id": 4, "name": "Main"}})")
          .get<common::AuditoryInfo>();

  EXPECT_FALSE(without.building.has_value());
  EXPECT_FALSE(with_null.building.has_value());
  ASSERT_TRUE(with_building.building.has_value());
  EXPECT_EQ(with_building.building->name, "Main");
}

TEST(Dto, TargetNameFallsBackToFullName) {
  auto group = json::parse(R"({"id": 33, "name": "5130904/40105"})").get<common::TargetRef>();
  auto teacher = json::parse(R"({"id": 7, "full_name": "Ivanov I.I."})").get<common::TargetRef>();
  auto unnamed = json::parse(R"({"id": 9})").get<common::TargetRef>();

  EXPECT_EQ(group.name, "5130904/40105");
  EXPECT_EQ(teacher.name, "Ivanov I.I.");
  EXPECT_TRUE(unnamed.name.empty());
}
