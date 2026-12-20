#include <client/network/http_api_client.hpp>

#include "fake_http_server.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <string>

using client_test::FakeHttpServer;
using nlohmann::json;

namespace {

  constexpr const char* kFavoritesJson = R"({"favorites": [
      {"id": 1, "type": "group", "object": {"id": 33, "name": "5130904/40105"}},
      {"id": 2, "type": "teacher", "object": {"id": 7, "name": "Ivanov I.I."}}]})";

  constexpr const char* kScheduleJson = R"({
      "week": {"date_start": "2026.12.07", "date_end": "2026.12.13", "is_odd": true},
      "days": [{"weekday": 1, "date": "2026-12-07", "lessons": [
          {"subject": "Math", "time_start": "09:00", "time_end": "10:20"}]}],
      "group": {"id": 33, "name": "5130904/40105"}})";

  class HttpApiClientTest : public testing::Test {
  protected:
    FakeHttpServer server;
  };

}

TEST_F(HttpApiClientTest, ReturnsTokenOnOk) {
  server.respond_with("POST", "/api/v1/auth/token", 200, R"({"token": "abc"})");

  auto result = server.make_client().request_token("kate");

  ASSERT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(result.data.token, "abc");
  EXPECT_EQ(result.status_code, 200);
}

TEST_F(HttpApiClientTest, AcceptsCreatedResponse) {
  server.respond_with("POST", "/api/v1/auth/token", 201, R"({"token": "fresh"})");

  auto result = server.make_client().request_token("kate");

  ASSERT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(result.data.token, "fresh");
  EXPECT_EQ(result.status_code, 201);
}

TEST_F(HttpApiClientTest, SendsUsernameAsJson) {
  server.respond_with("POST", "/api/v1/auth/token", 200, R"({"token": "abc"})");

  (void)server.make_client().request_token("kate");

  const auto requests = server.requests();
  ASSERT_EQ(requests.size(), 1u);
  EXPECT_EQ(json::parse(requests[0].body).at("username").get<std::string>(), "kate");
  EXPECT_EQ(requests[0].content_type.rfind("application/json", 0), 0u);
}

TEST_F(HttpApiClientTest, FailsOnEmptyToken) {
  server.respond_with("POST", "/api/v1/auth/token", 200, R"({"token": ""})");

  auto result = server.make_client().request_token("kate");

  EXPECT_FALSE(result.is_ok());
  EXPECT_NE(result.error.find("empty token"), std::string::npos);
  EXPECT_EQ(result.status_code, 200);
}

TEST_F(HttpApiClientTest, FailsOnMalformedJson) {
  server.respond_with("POST", "/api/v1/auth/token", 200, "not json", "text/plain");

  auto result = server.make_client().request_token("kate");

  EXPECT_FALSE(result.is_ok());
  EXPECT_NE(result.error.find("Failed to parse response JSON"), std::string::npos);
}

TEST_F(HttpApiClientTest, ReportsErrorMessageFromServer) {
  server.respond_with("POST", "/api/v1/auth/token", 400, R"({"error": "Invalid username"})");

  auto result = server.make_client().request_token("");

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Invalid username");
  EXPECT_EQ(result.status_code, 400);
}

TEST_F(HttpApiClientTest, ReportsPlainTextServerError) {
  server.respond_with("POST", "/api/v1/auth/token", 500, "boom", "text/plain");

  auto result = server.make_client().request_token("kate");

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Server error (500): boom");
  EXPECT_EQ(result.status_code, 500);
}

TEST_F(HttpApiClientTest, SendsBearerTokenOnceItIsSet) {
  server.respond_with("GET", "/api/v1/favorites", 200, kFavoritesJson);
  auto client = server.make_client();

  (void)client.get_favorites();
  client.set_auth_token("secret");
  (void)client.get_favorites();

  const auto requests = server.requests();
  ASSERT_EQ(requests.size(), 2u);
  EXPECT_FALSE(requests[0].has_authorization);
  EXPECT_EQ(requests[1].authorization, "Bearer secret");
  EXPECT_EQ(client.get_auth_token(), "secret");
}

TEST_F(HttpApiClientTest, ClearedTokenIsNotSentAnymore) {
  server.respond_with("GET", "/api/v1/favorites", 200, kFavoritesJson);
  auto client = server.make_client();
  client.set_auth_token("secret");
  client.set_auth_token("");

  (void)client.get_favorites();

  EXPECT_FALSE(server.requests().at(0).has_authorization);
}

TEST_F(HttpApiClientTest, ParsesFavorites) {
  server.respond_with("GET", "/api/v1/favorites", 200, kFavoritesJson);

  auto result = server.make_client().get_favorites();

  ASSERT_TRUE(result.is_ok()) << result.error;
  ASSERT_EQ(result.data.favorites.size(), 2u);
  EXPECT_EQ(result.data.favorites[0].type, "group");
  EXPECT_EQ(result.data.favorites[0].object.id, 33);
  EXPECT_EQ(result.data.favorites[1].object.name, "Ivanov I.I.");
  EXPECT_EQ(server.requests().at(0).method, "GET");
}

TEST_F(HttpApiClientTest, AddsFavoriteWithJsonBody) {
  server.respond_with("POST", "/api/v1/favorites", 201,
      R"({"id": 5, "type": "group", "object": {"id": 33, "name": "5130904/40105"}})");

  auto result = server.make_client().add_favorite("group", 33);

  ASSERT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(result.data.id, 5);
  EXPECT_EQ(result.status_code, 201);
  const auto sent = json::parse(server.requests().at(0).body);
  EXPECT_EQ(sent.at("type").get<std::string>(), "group");
  EXPECT_EQ(sent.at("object_id").get<int64_t>(), 33);
}

TEST_F(HttpApiClientTest, AddFavoriteAcceptsOkInsteadOfCreated) {
  server.respond_with("POST", "/api/v1/favorites", 200,
      R"({"id": 5, "type": "group", "object": {"id": 33, "name": "A"}})");

  EXPECT_TRUE(server.make_client().add_favorite("group", 33).is_ok());
}

TEST_F(HttpApiClientTest, AddFavoriteReportsServerError) {
  server.respond_with("POST", "/api/v1/favorites", 409, R"({"error": "Already added"})");

  auto result = server.make_client().add_favorite("group", 33);

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Already added");
  EXPECT_EQ(result.status_code, 409);
}

TEST_F(HttpApiClientTest, DeletesFavoriteById) {
  server.respond_with("DELETE", "/api/v1/favorites/5", 204);

  auto result = server.make_client().delete_favorite(5);

  ASSERT_TRUE(result.is_ok()) << result.error;
  EXPECT_TRUE(result.data);
  EXPECT_EQ(result.status_code, 204);
  EXPECT_EQ(server.requests().at(0).method, "DELETE");
}

TEST_F(HttpApiClientTest, DeleteFavoriteAcceptsOk) {
  server.respond_with("DELETE", "/api/v1/favorites/5", 200);

  EXPECT_TRUE(server.make_client().delete_favorite(5).is_ok());
}

TEST_F(HttpApiClientTest, DeleteFavoriteReportsFailure) {
  auto result = server.make_client().delete_favorite(99);

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.status_code, 404);
  EXPECT_NE(result.error.find("Failed to delete favorite"), std::string::npos);
}

TEST_F(HttpApiClientTest, UnauthorizedResponseKeepsStatusCode) {
  server.respond_with("GET", "/api/v1/favorites", 401, R"({"error": "Unauthorized"})");

  auto result = server.make_client().get_favorites();

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.status_code, 401);
  EXPECT_EQ(result.error, "Unauthorized");
}

TEST_F(HttpApiClientTest, RequestsGroupScheduleWithoutDate) {
  server.respond_with("GET", "/api/v1/groups/33/schedule", 200, kScheduleJson);

  auto result = server.make_client().get_group_schedule(33);

  ASSERT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(result.data.week.date_start, "2026.12.07");
  ASSERT_EQ(result.data.days.size(), 1u);
  EXPECT_EQ(result.data.days[0].lessons.at(0).subject, "Math");
  ASSERT_TRUE(result.data.group.has_value());
  EXPECT_EQ(result.data.group->name, "5130904/40105");
  EXPECT_EQ(server.requests().at(0).target, "/api/v1/groups/33/schedule");
}

TEST_F(HttpApiClientTest, RequestsGroupScheduleWithDate) {
  server.respond_with("GET", "/api/v1/groups/33/schedule", 200, kScheduleJson);

  auto result = server.make_client().get_group_schedule(33, "2026-12-07");

  EXPECT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(server.requests().at(0).target, "/api/v1/groups/33/schedule?date=2026-12-07");
}

TEST_F(HttpApiClientTest, RequestsTeacherScheduleWithDate) {
  server.respond_with("GET", "/api/v1/teachers/7/schedule", 200, kScheduleJson);

  auto result = server.make_client().get_teacher_schedule(7, "2026-12-14");

  EXPECT_TRUE(result.is_ok()) << result.error;
  EXPECT_EQ(server.requests().at(0).target, "/api/v1/teachers/7/schedule?date=2026-12-14");
}

TEST_F(HttpApiClientTest, ScheduleFailsOnMalformedBody) {
  server.respond_with("GET", "/api/v1/groups/33/schedule", 200, R"({"week": 1})");

  auto result = server.make_client().get_group_schedule(33);

  EXPECT_FALSE(result.is_ok());
  EXPECT_NE(result.error.find("Failed to parse response JSON"), std::string::npos);
}

TEST_F(HttpApiClientTest, ParsesGroupCatalog) {
  server.respond_with("GET", "/api/v1/groups", 200, R"([
      {"faculty": {"id": 125, "name": "Institute", "abbr": "INS"},
       "groups": [{"id": 40527, "name": "5132703/20101"}]}])");

  auto result = server.make_client().get_groups();

  ASSERT_TRUE(result.is_ok()) << result.error;
  ASSERT_EQ(result.data.size(), 1u);
  EXPECT_EQ(result.data[0].faculty.abbr, "INS");
  EXPECT_EQ(result.data[0].groups.at(0).id, 40527);
}

TEST_F(HttpApiClientTest, ParsesTeacherCatalog) {
  server.respond_with("GET", "/api/v1/teachers", 200,
      R"({"teachers": [{"id": 7, "oid": 70, "full_name": "Ivanov I.I."}]})");

  auto result = server.make_client().get_teachers();

  ASSERT_TRUE(result.is_ok()) << result.error;
  ASSERT_EQ(result.data.teachers.size(), 1u);
  EXPECT_EQ(result.data.teachers[0].full_name, "Ivanov I.I.");
}

TEST_F(HttpApiClientTest, CatalogReportsServerError) {
  server.respond_with("GET", "/api/v1/teachers", 500, "boom", "text/plain");

  auto result = server.make_client().get_teachers();

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Server error (500): boom");
}

TEST(HttpApiClientConnection, ReportsConnectionFailureForEveryEndpoint) {
  client::HttpApiClient client("127.0.0.1", client_test::unused_port(),
      std::chrono::seconds(1));

  EXPECT_EQ(client.request_token("kate").error.rfind("Connection failed", 0), 0u);
  EXPECT_EQ(client.get_favorites().error.rfind("Connection failed", 0), 0u);
  EXPECT_EQ(client.get_group_schedule(33).error.rfind("Connection failed", 0), 0u);
  EXPECT_EQ(client.get_groups().error.rfind("Connection failed", 0), 0u);
  EXPECT_EQ(client.delete_favorite(1).error.rfind("Connection failed", 0), 0u);
  EXPECT_EQ(client.get_favorites().status_code, 0);
}
