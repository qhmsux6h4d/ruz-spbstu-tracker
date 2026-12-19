#include <client/app/client_controller.hpp>
#include <client/storage/file_token_storage.hpp>

#include "fake_api_client.hpp"
#include "fake_token_storage.hpp"
#include "temp_dir.hpp"
#include "test_data.hpp"
#include "wait_until.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

using client::AppState;
using client::AuthStatus;
using client_test::failure;
using client_test::favorite;
using client_test::favorites_response;
using client_test::FakeApiClient;
using client_test::faculty_with_group;
using client_test::lesson;
using client_test::FakeTokenStorage;
using client_test::ok;
using client_test::schedule_for_week;
using client_test::token_error;
using client_test::token_ok;
using client_test::wait_until;

namespace {

  client::ClientConfig make_config() {
    client::ClientConfig config;
    config.host = "example.org";
    config.port = 9090;
    config.username = "kate";
    return config;
  }

  std::set<std::string> read_lines(const std::filesystem::path& path) {
    std::set<std::string> lines;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line))
      lines.insert(line);
    return lines;
  }

  class ClientControllerTest : public testing::Test {
  protected:
    void SetUp() override {
      fake = std::make_shared<FakeApiClient>();
      storage = std::make_shared<FakeTokenStorage>();
      async = std::make_shared<client::AsyncApiClient>(fake);
      controller.emplace(make_config(), storage, async);
    }

    void TearDown() override {
      fake->release();
      drain_async_queue();
    }

    // The worker runs tasks one by one, so once this marker task has been executed, every
    // earlier callback has fully returned. Note that the marker is recorded by the fake as
    // a "get_teachers" call.
    void drain_async_queue() {
      std::promise<void> done;
      async->get_teachers_async([&done](const auto&) { done.set_value(); });
      EXPECT_EQ(done.get_future().wait_for(std::chrono::seconds(3)),
          std::future_status::ready);
    }

    [[nodiscard]] bool wait_for_status(AuthStatus status) {
      return wait_until([&] { return controller->get_state().status == status; });
    }

    template <typename Predicate>
    [[nodiscard]] bool wait_for_state(Predicate predicate) {
      return wait_until([&] { return predicate(controller->get_state()); });
    }

    [[nodiscard]] bool wait_until_not_loading() {
      return wait_for_state([](const AppState& state) { return !state.is_loading; });
    }

    [[nodiscard]] bool wait_for_schedule() {
      return wait_for_state(
          [](const AppState& state) { return state.current_schedule.has_value(); });
    }

    // Members are destroyed in reverse order: the controller goes first,
    // the async client (and its worker thread) is stopped last.
    std::shared_ptr<FakeApiClient> fake;
    std::shared_ptr<FakeTokenStorage> storage;
    std::shared_ptr<client::AsyncApiClient> async;
    std::optional<client::ClientController> controller;
  };

}

// --- authorization ---

TEST_F(ClientControllerTest, InitialStateDescribesConfig) {
  const auto state = controller->get_state();

  EXPECT_EQ(state.status, AuthStatus::CheckingLocal);
  EXPECT_EQ(state.server_url, "example.org:9090");
  EXPECT_EQ(state.username, "kate");
  EXPECT_TRUE(state.token.empty());
  EXPECT_EQ(state.storage_path, "In-memory / Custom");
  EXPECT_FALSE(state.is_loading);
  EXPECT_TRUE(state.favorites.empty());
  EXPECT_FALSE(state.current_schedule.has_value());
  EXPECT_EQ(state.active_target_id, 0);
}

TEST_F(ClientControllerTest, ShowsPathOfFileStorage) {
  client_test::TempDir dir;
  const auto path = dir.path() / "token";
  auto file_storage = std::make_shared<client::FileTokenStorage>(path);
  client::ClientController file_controller(make_config(), file_storage, async);

  EXPECT_EQ(file_controller.get_state().storage_path, path.string());
}

TEST_F(ClientControllerTest, StartUsesSavedTokenWithoutAskingServer) {
  storage->set_token("saved-token");

  controller->start();

  const auto state = controller->get_state();
  EXPECT_EQ(state.status, AuthStatus::TokenLoaded);
  EXPECT_EQ(state.token, "saved-token");
  EXPECT_EQ(fake->get_auth_token(), "saved-token");
  EXPECT_TRUE(fake->calls().empty());
}

TEST_F(ClientControllerTest, StartRequestsAndStoresTokenWhenNoneSaved) {
  fake->set_token_result(token_ok("new-token"));

  controller->start();

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(controller->get_state().token, "new-token");
  EXPECT_EQ(storage->load_token().value_or(""), "new-token");
  EXPECT_EQ(fake->get_auth_token(), "new-token");
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "request_token:kate" }));
}

TEST_F(ClientControllerTest, ServerErrorLeadsToErrorStatusAndKeepsNothing) {
  fake->set_token_result(token_error("User not allowed", 403));

  controller->start();

  ASSERT_TRUE(wait_for_status(AuthStatus::Error));
  const auto state = controller->get_state();
  EXPECT_NE(state.status_message.find("User not allowed"), std::string::npos);
  EXPECT_TRUE(state.token.empty());
  EXPECT_FALSE(storage->has_token());
}

TEST_F(ClientControllerTest, StorageWriteFailureLeadsToErrorStatus) {
  storage->set_fail_save(true);

  controller->start();

  ASSERT_TRUE(wait_for_status(AuthStatus::Error));
  EXPECT_FALSE(controller->get_state().status_message.empty());
  EXPECT_FALSE(storage->has_token());
}

TEST_F(ClientControllerTest, ClearTokenForgetsTokenAndOpenedSchedule) {
  storage->set_token("saved-token");
  controller->start();
  controller->select_target("group", 33, "5130904/40105");
  ASSERT_TRUE(wait_for_schedule());

  controller->clear_token();

  const auto state = controller->get_state();
  EXPECT_EQ(state.status, AuthStatus::CheckingLocal);
  EXPECT_TRUE(state.token.empty());
  EXPECT_FALSE(storage->has_token());
  EXPECT_EQ(fake->get_auth_token(), "");
  EXPECT_FALSE(state.current_schedule.has_value());
  EXPECT_TRUE(state.favorites.empty());
  EXPECT_EQ(state.active_target_id, 0);
  EXPECT_TRUE(state.active_target_type.empty());
  EXPECT_TRUE(state.active_target_name.empty());
}

TEST_F(ClientControllerTest, CanRequestTokenAgain) {
  fake->set_token_result(token_ok("first"));
  controller->request_token_from_server();
  ASSERT_TRUE(wait_for_state([](const AppState& state) { return state.token == "first"; }));

  fake->set_token_result(token_ok("second"));
  controller->request_token_from_server();

  ASSERT_TRUE(
      wait_for_state([](const AppState& state) { return state.token == "second"; }));
  EXPECT_EQ(storage->load_token().value_or(""), "second");
  EXPECT_EQ(fake->calls().size(), 2u);
}

TEST_F(ClientControllerTest, NotifiesAboutEveryStateChange) {
  storage->set_token("saved-token");
  std::atomic<int> notifications{ 0 };
  controller->set_on_state_changed([&] { ++notifications; });

  controller->start();

  // CheckingLocal, then TokenLoaded
  EXPECT_EQ(notifications.load(), 2);
}

TEST_F(ClientControllerTest, HandleUnauthorizedDropsOldTokenAndRequestsNewOne) {
  storage->set_token("stale-token");
  controller->start();
  fake->set_token_result(token_ok("fresh-token"));

  controller->handle_unauthorized();

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(storage->load_token().value_or(""), "fresh-token");
  EXPECT_EQ(fake->get_auth_token(), "fresh-token");
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "request_token:kate" }));
}

TEST_F(ClientControllerTest, ResponseThatArrivesAfterDestructionIsIgnored) {
  fake->hold();
  fake->set_token_result(token_ok("late-token"));
  controller->request_token_from_server();
  ASSERT_TRUE(fake->wait_for_calls(1));

  controller.reset(); // the request is still in flight
  fake->release();
  drain_async_queue(); // waits until the late answer has been delivered

  EXPECT_FALSE(storage->has_token());
}

// --- favorites ---

TEST_F(ClientControllerTest, LoadFavoritesStoresListAndOpensTheFirstOne) {
  fake->set_favorites_result(ok(favorites_response({
      favorite(1, "group", 33, "5130904/40105"),
      favorite(2, "teacher", 7, "Ivanov I.I."),
  })));
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));

  controller->load_favorites();

  ASSERT_TRUE(wait_for_schedule());
  const auto state = controller->get_state();
  EXPECT_EQ(state.favorites.size(), 2u);
  EXPECT_EQ(state.active_target_type, "group");
  EXPECT_EQ(state.active_target_id, 33);
  EXPECT_EQ(state.active_target_name, "5130904/40105");
  EXPECT_EQ(state.current_date, "2026-12-07");
  EXPECT_FALSE(state.is_loading);
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_favorites", "get_group_schedule:33:" }));
}

TEST_F(ClientControllerTest, LoadFavoritesOpensTeacherWhenItIsFirst) {
  fake->set_favorites_result(ok(favorites_response({ favorite(1, "teacher", 7, "Ivanov I.I.") })));

  controller->load_favorites();

  ASSERT_TRUE(wait_for_schedule());
  EXPECT_EQ(controller->get_state().active_target_type, "teacher");
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_favorites", "get_teacher_schedule:7:" }));
}

TEST_F(ClientControllerTest, LoadFavoritesWithEmptyListOpensNothing) {
  controller->load_favorites();

  ASSERT_TRUE(wait_until_not_loading());
  const auto state = controller->get_state();
  EXPECT_TRUE(state.favorites.empty());
  EXPECT_EQ(state.active_target_id, 0);
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "get_favorites" }));
}

TEST_F(ClientControllerTest, LoadFavoritesKeepsAlreadyOpenedTarget) {
  controller->select_target("teacher", 7, "Ivanov I.I.");
  ASSERT_TRUE(wait_for_schedule());
  fake->set_favorites_result(ok(favorites_response({ favorite(1, "group", 33, "5130904/40105") })));

  controller->load_favorites();

  ASSERT_TRUE(wait_until_not_loading());
  const auto state = controller->get_state();
  EXPECT_EQ(state.favorites.size(), 1u);
  EXPECT_EQ(state.active_target_type, "teacher");
  EXPECT_EQ(state.active_target_id, 7);
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_teacher_schedule:7:", "get_favorites" }));
}

TEST_F(ClientControllerTest, LoadFavoritesFailureStopsLoadingAndShowsError) {
  fake->set_favorites_result(failure<common::FavoritesResponse>("boom", 500));

  controller->load_favorites();

  ASSERT_TRUE(wait_until_not_loading());
  const auto state = controller->get_state();
  EXPECT_NE(state.status_message.find("boom"), std::string::npos);
  EXPECT_TRUE(state.favorites.empty());
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "get_favorites" }));
}

TEST_F(ClientControllerTest, UnauthorizedFavoritesRefreshTheToken) {
  storage->set_token("old-token");
  controller->start();
  fake->set_favorites_result(failure<common::FavoritesResponse>("Unauthorized", 401));
  fake->set_token_result(token_ok("new-token"));

  controller->load_favorites();

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(storage->load_token().value_or(""), "new-token");
  EXPECT_EQ(fake->get_auth_token(), "new-token");
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_favorites", "request_token:kate" }));
}

TEST_F(ClientControllerTest, AddFavoriteReloadsFavoritesOnSuccess) {
  controller->add_favorite("group", 33);

  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "add_favorite:group:33", "get_favorites" }));
}

TEST_F(ClientControllerTest, AddFavoriteFailureDoesNotReload) {
  fake->set_add_favorite_result(failure<common::FavoriteItem>("Already added", 409));

  controller->add_favorite("group", 33);

  ASSERT_TRUE(fake->wait_for_calls(1));
  drain_async_queue(); // waits until the callback has finished

  // No "get_favorites" between the two: only the marker of drain_async_queue() follows.
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "add_favorite:group:33", "get_teachers" }));
  EXPECT_FALSE(controller->get_state().is_loading);
}

TEST_F(ClientControllerTest, RemoveFavoriteReloadsFavoritesOnSuccess) {
  controller->remove_favorite(5);

  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "delete_favorite:5", "get_favorites" }));
}

TEST_F(ClientControllerTest, UnauthorizedAddFavoriteRefreshesTheToken) {
  fake->set_add_favorite_result(failure<common::FavoriteItem>("Unauthorized", 401));
  fake->set_token_result(token_ok("new-token"));

  controller->add_favorite("group", 33);

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "add_favorite:group:33", "request_token:kate" }));
}

// --- catalog ---

TEST_F(ClientControllerTest, RefreshDataLoadsFavoritesAndCatalog) {
  fake->set_groups_result(ok(std::vector<common::FacultyGroupEntry>{
      faculty_with_group(40527, "5132703/20101") }));
  common::TeacherItem teacher;
  teacher.id = 7;
  teacher.full_name = "Ivanov I.I.";
  fake->set_teachers_result(ok(common::TeachersResponse{ { teacher } }));

  controller->refresh_data();

  ASSERT_TRUE(wait_for_state([](const AppState& state) {
    return !state.faculties.empty() && !state.teachers.empty();
  }));
  const auto state = controller->get_state();
  ASSERT_EQ(state.faculties.size(), 1u);
  EXPECT_EQ(state.faculties[0].groups.at(0).name, "5132703/20101");
  ASSERT_EQ(state.teachers.size(), 1u);
  EXPECT_EQ(state.teachers[0].full_name, "Ivanov I.I.");
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_favorites", "get_groups", "get_teachers", "get_changes" }));
}

TEST_F(ClientControllerTest, UnauthorizedCatalogRefreshesTheToken) {
  fake->set_groups_result(failure<std::vector<common::FacultyGroupEntry>>("Unauthorized", 401));
  fake->set_token_result(token_ok("new-token"));

  // Keep the first answer back until both catalog requests are queued, otherwise the
  // worker could handle the 401 (and queue the token request) before "get_teachers".
  fake->hold();
  controller->load_catalog();
  fake->release();

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_groups", "get_teachers", "request_token:kate" }));
}

// --- schedule ---

TEST_F(ClientControllerTest, LoadScheduleRequestsGroupScheduleForTheDate) {
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));

  controller->load_schedule("group", 33, "5130904/40105", "2026-12-07");

  ASSERT_TRUE(wait_for_schedule());
  const auto state = controller->get_state();
  EXPECT_EQ(state.current_schedule->week.date_start, "2026.12.07");
  EXPECT_FALSE(state.is_loading);
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_group_schedule:33:2026-12-07" }));
}

TEST_F(ClientControllerTest, LoadScheduleRequestsTeacherScheduleForTheDate) {
  controller->load_schedule("teacher", 7, "Ivanov I.I.", "2026-12-14");

  ASSERT_TRUE(wait_for_schedule());
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_teacher_schedule:7:2026-12-14" }));
}

TEST_F(ClientControllerTest, LoadScheduleFailureShowsErrorAndKeepsNoSchedule) {
  fake->set_group_schedule_result(failure<common::ScheduleResponse>("boom", 500));

  controller->load_schedule("group", 33, "5130904/40105", "");

  ASSERT_TRUE(wait_until_not_loading());
  const auto state = controller->get_state();
  EXPECT_NE(state.status_message.find("boom"), std::string::npos);
  EXPECT_FALSE(state.current_schedule.has_value());
}

TEST_F(ClientControllerTest, UnauthorizedScheduleRefreshesTheToken) {
  fake->set_group_schedule_result(failure<common::ScheduleResponse>("Unauthorized", 401));
  fake->set_token_result(token_ok("new-token"));

  controller->load_schedule("group", 33, "5130904/40105", "");

  ASSERT_TRUE(wait_for_status(AuthStatus::TokenObtained));
  EXPECT_EQ(fake->calls(),
      (std::vector<std::string>{ "get_group_schedule:33:", "request_token:kate" }));
}

TEST_F(ClientControllerTest, SelectTargetRemembersItAndLoadsItsSchedule) {
  controller->select_target("teacher", 7, "Ivanov I.I.");

  ASSERT_TRUE(wait_for_schedule());
  const auto state = controller->get_state();
  EXPECT_EQ(state.active_target_type, "teacher");
  EXPECT_EQ(state.active_target_id, 7);
  EXPECT_EQ(state.active_target_name, "Ivanov I.I.");
}

TEST_F(ClientControllerTest, ReloadCurrentScheduleAsksServerAgainForTheOpenedWeek) {
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));
  controller->select_target("group", 33, "5130904/40105");
  ASSERT_TRUE(wait_for_schedule());
  ASSERT_TRUE(wait_until_not_loading());

  controller->reload_current_schedule();

  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{
      "get_group_schedule:33:", "get_group_schedule:33:2026-12-07" }));
}

TEST_F(ClientControllerTest, ReloadWithoutOpenedTargetDoesNothing) {
  controller->reload_current_schedule();

  EXPECT_TRUE(fake->calls().empty());
  EXPECT_FALSE(controller->get_state().is_loading);
}

TEST_F(ClientControllerTest, WeekNavigationShiftsTheDateByOneWeek) {
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));
  controller->select_target("group", 33, "5130904/40105");
  ASSERT_TRUE(wait_for_schedule());
  ASSERT_EQ(controller->get_state().current_date, "2026-12-07");

  controller->next_week();
  EXPECT_EQ(controller->get_state().current_date, "2026-12-14");
  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());

  controller->prev_week();
  controller->prev_week();
  EXPECT_EQ(controller->get_state().current_date, "2026-11-30");
  ASSERT_TRUE(fake->wait_for_calls(4));
  ASSERT_TRUE(wait_until_not_loading());

  EXPECT_EQ(fake->calls(), (std::vector<std::string>{
                               "get_group_schedule:33:", "get_group_schedule:33:2026-12-14",
                               "get_group_schedule:33:2026-12-07", "get_group_schedule:33:2026-11-30" }));
}

TEST_F(ClientControllerTest, NextWeekCrossesTheYearBoundary) {
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.28")));
  controller->select_target("group", 33, "5130904/40105");
  ASSERT_TRUE(wait_for_schedule());

  controller->next_week();

  EXPECT_EQ(controller->get_state().current_date, "2027-01-04");
  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());
}

TEST_F(ClientControllerTest, ResetToCurrentWeekAsksServerWithoutDate) {
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));
  controller->select_target("group", 33, "5130904/40105");
  ASSERT_TRUE(wait_for_schedule());
  controller->next_week();
  ASSERT_TRUE(fake->wait_for_calls(2));
  ASSERT_TRUE(wait_until_not_loading());

  controller->reset_to_current_week();

  ASSERT_TRUE(fake->wait_for_calls(3));
  ASSERT_TRUE(wait_until_not_loading());
  EXPECT_EQ(fake->calls().back(), "get_group_schedule:33:");
  EXPECT_EQ(controller->get_state().current_date, "2026-12-07");
}

TEST_F(ClientControllerTest, WeekNavigationWithoutOpenedTargetDoesNotAskServer) {
  controller->next_week();
  controller->prev_week();
  controller->reset_to_current_week();

  EXPECT_TRUE(fake->calls().empty());
}

// --- important lessons ---

TEST_F(ClientControllerTest, ToggleImportantLessonTurnsItOnAndOff) {
  EXPECT_FALSE(controller->is_lesson_important(lesson("Math")));

  EXPECT_TRUE(controller->toggle_important_lesson(lesson("Math")));
  EXPECT_TRUE(controller->is_lesson_important(lesson("Math")));
  EXPECT_FALSE(controller->is_lesson_important(lesson("Physics")));

  EXPECT_FALSE(controller->toggle_important_lesson(lesson("Math")));
  EXPECT_FALSE(controller->is_lesson_important(lesson("Math")));
}

TEST_F(ClientControllerTest, ToggleImportantLessonNotifiesAboutTheChange) {
  std::atomic<int> notifications{ 0 };
  controller->set_on_state_changed([&] { ++notifications; });

  (void)controller->toggle_important_lesson(lesson("Math"));

  EXPECT_EQ(notifications.load(), 1);
}

TEST_F(ClientControllerTest, ImportantLessonsAreSavedNextToTheTokenFile) {
  client_test::TempDir dir;
  auto file_storage =
      std::make_shared<client::FileTokenStorage>(dir.path() / "nested" / "token");
  {
    client::ClientController first(make_config(), file_storage, async);
    EXPECT_TRUE(first.toggle_important_lesson(lesson("Math")));
    EXPECT_TRUE(first.toggle_important_lesson(lesson("Physics")));
  }

  EXPECT_EQ(read_lines(dir.path() / "nested" / "important.txt"),
      (std::set<std::string>{ "Math", "Physics" }));

  client::ClientController second(make_config(), file_storage, async);
  EXPECT_TRUE(second.is_lesson_important(lesson("Math")));
  EXPECT_TRUE(second.is_lesson_important(lesson("Physics")));
  EXPECT_FALSE(second.is_lesson_important(lesson("Chemistry")));
}

TEST_F(ClientControllerTest, ImportantLessonsFileWithWindowsLineEndingsIsRead) {
  client_test::TempDir dir;
  {
    std::ofstream file(dir.path() / "important.txt", std::ios::binary);
    file << "Math\r\nPhysics\r\n\r\n";
  }
  auto file_storage = std::make_shared<client::FileTokenStorage>(dir.path() / "token");

  client::ClientController controller_with_file(make_config(), file_storage, async);

  EXPECT_TRUE(controller_with_file.is_lesson_important(lesson("Math")));
  EXPECT_TRUE(controller_with_file.is_lesson_important(lesson("Physics")));
  EXPECT_FALSE(controller_with_file.is_lesson_important(lesson("")));
}
