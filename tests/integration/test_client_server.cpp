#include <client/app/client_controller.hpp>
#include <client/network/async_api_client.hpp>
#include <client/network/http_api_client.hpp>

#include "../client/fake_token_storage.hpp"
#include "../client/wait_until.hpp"
#include "../server/database_fixture.hpp"
#include "../server/test_server.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <string>

using client::AuthStatus;
using client_test::wait_until;
using server_test::random_token;
using server_test::unique_name;

namespace {

  class ClientSide {
  public:
    ClientSide(std::uint16_t port, const std::string& username)
        : api_(std::make_shared<client::HttpApiClient>(
              "127.0.0.1", port, std::chrono::seconds(5))),
          async_(std::make_shared<client::AsyncApiClient>(api_)),
          storage_(std::make_shared<client_test::FakeTokenStorage>()),
          controller_(make_config(port, username), storage_, async_) {}

    ClientSide(const ClientSide&) = delete;
    ClientSide& operator=(const ClientSide&) = delete;

    ~ClientSide() {

      std::promise<void> done;
      async_->get_teachers_async([&done](const auto&) { done.set_value(); });
      (void)done.get_future().wait_for(std::chrono::seconds(10));
    }

    [[nodiscard]] client::ClientController& controller() { return controller_; }

    [[nodiscard]] client_test::FakeTokenStorage& storage() { return *storage_; }

    [[nodiscard]] bool wait_for_status(AuthStatus status) {
      return wait_until([&] { return controller_.get_state().status == status; },
          std::chrono::seconds(10));
    }

  private:
    [[nodiscard]] static client::ClientConfig make_config(
        std::uint16_t port, const std::string& username) {
      client::ClientConfig config;
      config.host = "127.0.0.1";
      config.port = port;
      config.username = username;
      return config;
    }

    std::shared_ptr<client::HttpApiClient> api_;
    std::shared_ptr<client::AsyncApiClient> async_;
    std::shared_ptr<client_test::FakeTokenStorage> storage_;
    client::ClientController controller_;
  };

  [[nodiscard]] client::HttpApiClient make_client(const server_test::TestServer& server) {
    return client::HttpApiClient("127.0.0.1", server.port(), std::chrono::seconds(5));
  }

  class ClientAgainstServerTest : public testing::Test {
  protected:
    server_test::TestServer server;
  };

  class ClientAgainstServerWithDatabaseTest : public server_test::DatabaseFixture {
  protected:
    void SetUp() override {
      DatabaseFixture::SetUp();
      if (!IsSkipped())
        server.emplace(&*database);
    }

    std::int64_t add_group_favorite(
        const std::string& token, std::int64_t id, const std::string& name) const {
      const auto user = database->find_user(token).value();
      return database
          ->add_favorite(
              user, server::NamedTarget{ { server::TargetType::group, id }, name })
          ->at("id")
          .get<std::int64_t>();
    }

    std::optional<server_test::TestServer> server;
  };

}

TEST_F(ClientAgainstServerTest, TokenCannotBeIssuedWithoutDatabase) {
  auto client = make_client(server);

  const auto result = client.request_token("kate");

  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.status_code, 503);
  EXPECT_EQ(result.error, "Database is not configured");
}

TEST_F(ClientAgainstServerTest, FavoritesRequestsFailWithServiceUnavailable) {
  auto client = make_client(server);

  EXPECT_EQ(client.get_favorites().status_code, 503);
  EXPECT_EQ(client.add_favorite("group", 33).status_code, 503);
  EXPECT_EQ(client.delete_favorite(1).status_code, 503);
}

TEST_F(ClientAgainstServerTest, DirectoriesReportBadGatewayWhenRuzIsUnavailable) {
  auto client = make_client(server);

  const auto groups = client.get_groups();
  const auto teachers = client.get_teachers();

  EXPECT_EQ(groups.status_code, 502);
  EXPECT_EQ(groups.error, "Could not retrieve valid data from RUZ");
  EXPECT_EQ(teachers.status_code, 502);
  EXPECT_EQ(teachers.error, "Could not retrieve valid data from RUZ");
}

TEST_F(ClientAgainstServerTest, ScheduleRequestsAreValidatedByTheServer) {
  auto client = make_client(server);

  const auto bad_id = client.get_group_schedule(0);
  const auto bad_date = client.get_group_schedule(33, "2026-13-45");
  const auto unavailable = client.get_teacher_schedule(7, "2026-12-07");

  EXPECT_EQ(bad_id.status_code, 400);
  EXPECT_EQ(bad_id.error, "ID must be a positive integer");
  EXPECT_EQ(bad_date.status_code, 400);
  EXPECT_EQ(bad_date.error, "Invalid date");
  EXPECT_EQ(unavailable.status_code, 502);
}

TEST_F(ClientAgainstServerTest, ControllerShowsTheErrorWhenNoTokenCanBeIssued) {
  ClientSide side(server.port(), "kate");

  side.controller().start();

  ASSERT_TRUE(side.wait_for_status(AuthStatus::Error));
  EXPECT_NE(side.controller().get_state().status_message.find("Database is not configured"),
      std::string::npos);
  EXPECT_FALSE(side.storage().has_token());
}

TEST_F(ClientAgainstServerWithDatabaseTest, IssuedTokenOpensTheFavoritesList) {
  auto client = make_client(*server);

  const auto token = client.request_token(unique_name("kate"));
  ASSERT_TRUE(token.is_ok()) << token.error;
  EXPECT_EQ(token.status_code, 201);
  EXPECT_EQ(token.data.token.size(), 64u);

  client.set_auth_token(token.data.token);
  const auto favorites = client.get_favorites();
  ASSERT_TRUE(favorites.is_ok()) << favorites.error;
  EXPECT_TRUE(favorites.data.favorites.empty());
}

TEST_F(ClientAgainstServerWithDatabaseTest, UsernameCanBeRegisteredOnlyOnce) {
  auto client = make_client(*server);
  const auto name = unique_name("kate");
  ASSERT_TRUE(client.request_token(name).is_ok());

  const auto second = client.request_token(name);

  EXPECT_FALSE(second.is_ok());
  EXPECT_EQ(second.status_code, 409);
  EXPECT_EQ(second.error, "Username is already registered");
}

TEST_F(ClientAgainstServerWithDatabaseTest, MissingOrUnknownTokenIsUnauthorized) {
  auto client = make_client(*server);

  const auto without_token = client.get_favorites();
  client.set_auth_token(random_token());
  const auto unknown_token = client.get_favorites();

  EXPECT_EQ(without_token.status_code, 401);
  EXPECT_EQ(without_token.error, "A valid bearer token is required");
  EXPECT_EQ(unknown_token.status_code, 401);
}

TEST_F(ClientAgainstServerWithDatabaseTest, StoredFavoriteIsListedAndThenDeleted) {
  auto client = make_client(*server);
  const auto token = client.request_token(unique_name("kate")).data.token;
  client.set_auth_token(token);
  const auto id = add_group_favorite(token, 33, "5130904/40105");

  const auto listed = client.get_favorites();
  ASSERT_TRUE(listed.is_ok()) << listed.error;
  ASSERT_EQ(listed.data.favorites.size(), 1u);
  EXPECT_EQ(listed.data.favorites[0].id, id);
  EXPECT_EQ(listed.data.favorites[0].type, "group");
  EXPECT_EQ(listed.data.favorites[0].object.id, 33);
  EXPECT_EQ(listed.data.favorites[0].object.name, "5130904/40105");

  const auto deleted = client.delete_favorite(id);
  EXPECT_TRUE(deleted.is_ok()) << deleted.error;
  EXPECT_EQ(deleted.status_code, 204);
  EXPECT_EQ(client.delete_favorite(id).status_code, 404);
  EXPECT_TRUE(client.get_favorites().data.favorites.empty());
}

TEST_F(ClientAgainstServerWithDatabaseTest, AddFavoriteIsValidatedBeforeRuzIsAsked) {
  auto client = make_client(*server);
  client.set_auth_token(client.request_token(unique_name("kate")).data.token);

  const auto bad_type = client.add_favorite("faculty", 1);
  const auto bad_id = client.add_favorite("group", 0);
  const auto unavailable = client.add_favorite("group", 33);

  EXPECT_EQ(bad_type.status_code, 400);
  EXPECT_EQ(bad_type.error, "Type must be group or teacher");
  EXPECT_EQ(bad_id.status_code, 400);
  EXPECT_EQ(bad_id.error, "ID must be a positive integer");
  EXPECT_EQ(unavailable.status_code, 502);
}

TEST_F(ClientAgainstServerWithDatabaseTest, ControllerGetsATokenAndLoadsFavorites) {
  ClientSide side(server->port(), unique_name("kate"));

  side.controller().start();
  ASSERT_TRUE(side.wait_for_status(AuthStatus::TokenObtained));
  const auto token = side.controller().get_state().token;
  EXPECT_EQ(token.size(), 64u);
  EXPECT_EQ(side.storage().load_token().value_or(""), token);
  EXPECT_TRUE(database->find_user(token).has_value());

  add_group_favorite(token, 33, "5130904/40105");
  side.controller().load_favorites();

  ASSERT_TRUE(wait_until(
      [&] {
        return side.controller().get_state().status_message.find(
                   "Could not retrieve valid data from RUZ") != std::string::npos;
      },
      std::chrono::seconds(10)));
  const auto state = side.controller().get_state();
  ASSERT_EQ(state.favorites.size(), 1u);
  EXPECT_EQ(state.active_target_type, "group");
  EXPECT_EQ(state.active_target_id, 33);
  EXPECT_FALSE(state.is_loading);
}

TEST_F(ClientAgainstServerWithDatabaseTest, ControllerGetsANewTokenWhenTheStoredOneIsRejected) {
  ClientSide side(server->port(), unique_name("kate"));
  const auto stale_token = random_token();
  side.storage().set_token(stale_token);
  side.controller().start();
  ASSERT_EQ(side.controller().get_state().status, AuthStatus::TokenLoaded);

  side.controller().load_favorites();

  ASSERT_TRUE(side.wait_for_status(AuthStatus::TokenObtained));
  const auto token = side.controller().get_state().token;
  EXPECT_NE(token, stale_token);
  EXPECT_TRUE(database->find_user(token).has_value());
  EXPECT_EQ(side.storage().load_token().value_or(""), token);
}
