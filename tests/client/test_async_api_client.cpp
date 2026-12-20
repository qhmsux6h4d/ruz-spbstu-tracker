#include <client/network/async_api_client.hpp>

#include "fake_api_client.hpp"
#include "test_data.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

using client_test::failure;
using client_test::favorite;
using client_test::favorites_response;
using client_test::FakeApiClient;
using client_test::ok;
using client_test::schedule_for_week;
using client_test::token_error;
using client_test::token_ok;

namespace {

  template <typename T>
  class Collector {
  public:
    [[nodiscard]] std::function<void(const client::ApiResult<T>&)> callback() {
      return [this](const client::ApiResult<T>& result) {
        {
          std::lock_guard<std::mutex> lock(mutex_);
          results_.push_back(result);
        }
        changed_.notify_all();
      };
    }

    [[nodiscard]] bool wait_for_results(
        std::size_t count, std::chrono::seconds timeout = std::chrono::seconds(3)) {
      std::unique_lock<std::mutex> lock(mutex_);
      return changed_.wait_for(
          lock, timeout, [this, count] { return results_.size() >= count; });
    }

    [[nodiscard]] std::vector<client::ApiResult<T>> results() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return results_;
    }

    [[nodiscard]] std::size_t size() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return results_.size();
    }

  private:
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<client::ApiResult<T>> results_;
  };

  using TokenCollector = Collector<common::AuthResponse>;

}

TEST(AsyncApiClient, ForwardsAuthTokenToTheSyncClient) {
  auto fake = std::make_shared<FakeApiClient>();
  client::AsyncApiClient async(fake);

  async.set_auth_token("abc");

  EXPECT_EQ(fake->get_auth_token(), "abc");
  EXPECT_EQ(async.get_auth_token(), "abc");
}

TEST(AsyncApiClient, DeliversSuccessfulTokenResult) {
  auto fake = std::make_shared<FakeApiClient>();
  fake->set_token_result(token_ok("token-42", 201));
  TokenCollector collector;
  client::AsyncApiClient async(fake);

  async.request_token_async("kate", collector.callback());
  ASSERT_TRUE(collector.wait_for_results(1));

  const auto result = collector.results().at(0);
  EXPECT_TRUE(result.is_ok());
  EXPECT_EQ(result.data.token, "token-42");
  EXPECT_EQ(result.status_code, 201);
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "request_token:kate" }));
}

TEST(AsyncApiClient, DeliversFailureToCallback) {
  auto fake = std::make_shared<FakeApiClient>();
  fake->set_token_result(token_error("Invalid username", 400));
  TokenCollector collector;
  client::AsyncApiClient async(fake);

  async.request_token_async("", collector.callback());
  ASSERT_TRUE(collector.wait_for_results(1));

  const auto result = collector.results().at(0);
  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Invalid username");
  EXPECT_EQ(result.status_code, 400);
}

TEST(AsyncApiClient, FetchesFavorites) {
  auto fake = std::make_shared<FakeApiClient>();
  fake->set_favorites_result(
      ok(favorites_response({ favorite(1, "group", 33, "5130904/40105") })));
  Collector<common::FavoritesResponse> collector;
  client::AsyncApiClient async(fake);

  async.get_favorites_async(collector.callback());
  ASSERT_TRUE(collector.wait_for_results(1));

  const auto result = collector.results().at(0);
  ASSERT_TRUE(result.is_ok());
  ASSERT_EQ(result.data.favorites.size(), 1u);
  EXPECT_EQ(result.data.favorites[0].object.id, 33);
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "get_favorites" }));
}

TEST(AsyncApiClient, AddsFavoriteWithGivenTypeAndId) {
  auto fake = std::make_shared<FakeApiClient>();
  Collector<common::FavoriteItem> collector;
  client::AsyncApiClient async(fake);

  async.add_favorite_async("group", 33, collector.callback());
  ASSERT_TRUE(collector.wait_for_results(1));

  EXPECT_TRUE(collector.results().at(0).is_ok());
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "add_favorite:group:33" }));
}

TEST(AsyncApiClient, DeletesFavoriteById) {
  auto fake = std::make_shared<FakeApiClient>();
  Collector<bool> collector;
  client::AsyncApiClient async(fake);

  async.delete_favorite_async(5, collector.callback());
  ASSERT_TRUE(collector.wait_for_results(1));

  const auto result = collector.results().at(0);
  EXPECT_TRUE(result.is_ok());
  EXPECT_TRUE(result.data);
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "delete_favorite:5" }));
}

TEST(AsyncApiClient, FetchesGroupAndTeacherSchedules) {
  auto fake = std::make_shared<FakeApiClient>();
  fake->set_group_schedule_result(ok(schedule_for_week("2026.12.07")));
  Collector<common::ScheduleResponse> collector;
  client::AsyncApiClient async(fake);

  async.get_group_schedule_async(33, "2026-12-07", collector.callback());
  async.get_teacher_schedule_async(7, "", collector.callback());
  ASSERT_TRUE(collector.wait_for_results(2));

  EXPECT_EQ(collector.results().at(0).data.week.date_start, "2026.12.07");
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{
                               "get_group_schedule:33:2026-12-07", "get_teacher_schedule:7:" }));
}

TEST(AsyncApiClient, FetchesCatalog) {
  auto fake = std::make_shared<FakeApiClient>();
  Collector<std::vector<common::FacultyGroupEntry>> groups;
  Collector<common::TeachersResponse> teachers;
  client::AsyncApiClient async(fake);

  async.get_groups_async(groups.callback());
  async.get_teachers_async(teachers.callback());

  ASSERT_TRUE(groups.wait_for_results(1));
  ASSERT_TRUE(teachers.wait_for_results(1));
  EXPECT_EQ(fake->calls(), (std::vector<std::string>{ "get_groups", "get_teachers" }));
}

TEST(AsyncApiClient, ProcessesDifferentRequestsInOrder) {
  auto fake = std::make_shared<FakeApiClient>();
  client::AsyncApiClient async(fake);

  async.request_token_async("a", nullptr);
  async.get_favorites_async(nullptr);
  async.delete_favorite_async(1, nullptr);
  async.get_groups_async(nullptr);
  ASSERT_TRUE(fake->wait_for_calls(4));

  EXPECT_EQ(fake->calls(), (std::vector<std::string>{
                               "request_token:a", "get_favorites", "delete_favorite:1", "get_groups" }));
}

TEST(AsyncApiClient, DoesNotBlockTheCaller) {
  auto fake = std::make_shared<FakeApiClient>();
  fake->hold();
  TokenCollector collector;
  client::AsyncApiClient async(fake);

  async.request_token_async("kate", collector.callback());
  ASSERT_TRUE(fake->wait_for_calls(1));
  EXPECT_EQ(collector.size(), 0u);

  fake->release();
  EXPECT_TRUE(collector.wait_for_results(1));
}

TEST(AsyncApiClient, AcceptsEmptyCallback) {
  auto fake = std::make_shared<FakeApiClient>();
  client::AsyncApiClient async(fake);

  async.request_token_async("kate", nullptr);
  async.get_favorites_async(nullptr);

  EXPECT_TRUE(fake->wait_for_calls(2));
}

TEST(AsyncApiClient, KeepsWorkingAfterCallbackThrows) {
  auto fake = std::make_shared<FakeApiClient>();
  TokenCollector collector;
  client::AsyncApiClient async(fake);

  async.request_token_async("first", [](const auto&) {
    throw std::runtime_error("callback failed");
  });
  async.request_token_async("second", collector.callback());

  EXPECT_TRUE(collector.wait_for_results(1));
}
