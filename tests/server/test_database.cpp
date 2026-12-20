#include "database_fixture.hpp"

#include <server/database.hpp>
#include <server/target.hpp>

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <utility>

using server_test::random_token;
using server_test::unique_name;

namespace {

  class DatabaseTest : public server_test::DatabaseFixture {
  protected:

    [[nodiscard]] std::int64_t add_user(const std::string& token) const {
      EXPECT_TRUE(database->register_user(unique_name("user"), token));
      return database->find_user(token).value();
    }

    [[nodiscard]] static server::NamedTarget group(std::int64_t id, std::string name) {
      return server::NamedTarget{ { server::TargetType::group, id }, std::move(name) };
    }

    [[nodiscard]] static server::NamedTarget teacher(std::int64_t id, std::string name) {
      return server::NamedTarget{ { server::TargetType::teacher, id }, std::move(name) };
    }
  };

}

TEST_F(DatabaseTest, RegisteredUserIsFoundByToken) {
  const auto token = random_token();

  ASSERT_TRUE(database->register_user(unique_name("user"), token));

  EXPECT_TRUE(database->find_user(token).has_value());
}

TEST_F(DatabaseTest, UnknownTokenIsNotFound) {
  EXPECT_FALSE(database->find_user(random_token()).has_value());
}

TEST_F(DatabaseTest, DifferentUsersGetDifferentIds) {
  EXPECT_NE(add_user(random_token()), add_user(random_token()));
}

TEST_F(DatabaseTest, SecondRegistrationOfTheSameNameIsRejected) {
  const auto name = unique_name("user");
  const auto first_token = random_token();
  const auto second_token = random_token();

  ASSERT_TRUE(database->register_user(name, first_token));

  EXPECT_FALSE(database->register_user(name, second_token));
  EXPECT_TRUE(database->find_user(first_token).has_value());
  EXPECT_FALSE(database->find_user(second_token).has_value());
}

TEST_F(DatabaseTest, DataSurvivesOpeningTheDatabaseAgain) {
  const auto token = random_token();
  ASSERT_TRUE(database->register_user(unique_name("user"), token));

  const server::Database reopened(*server_test::database_url());

  EXPECT_TRUE(reopened.find_user(token).has_value());
}

TEST_F(DatabaseTest, AddedFavoriteIsReturnedWithItsStoredFields) {
  const auto user = add_user(random_token());

  const auto favorite = database->add_favorite(user, group(33, "5130904/40105"));

  ASSERT_TRUE(favorite.has_value());
  EXPECT_GT(favorite->at("id").get<std::int64_t>(), 0);
  EXPECT_EQ(favorite->at("type").get<std::string>(), "group");
  EXPECT_EQ(favorite->at("object").at("id").get<std::int64_t>(), 33);
  EXPECT_EQ(favorite->at("object").at("name").get<std::string>(), "5130904/40105");
}

TEST_F(DatabaseTest, SameObjectCannotBeAddedTwice) {
  const auto user = add_user(random_token());
  ASSERT_TRUE(database->add_favorite(user, group(33, "A")).has_value());

  EXPECT_FALSE(database->add_favorite(user, group(33, "A")).has_value());
  EXPECT_EQ(database->list_favorites(user).size(), 1u);
}

TEST_F(DatabaseTest, GroupAndTeacherWithTheSameNumberAreDifferentObjects) {
  const auto user = add_user(random_token());

  EXPECT_TRUE(database->add_favorite(user, group(5, "Group")).has_value());
  EXPECT_TRUE(database->add_favorite(user, teacher(5, "Teacher")).has_value());
}

TEST_F(DatabaseTest, EachUserMayAddTheSameObject) {
  const auto first = add_user(random_token());
  const auto second = add_user(random_token());

  EXPECT_TRUE(database->add_favorite(first, group(33, "A")).has_value());
  EXPECT_TRUE(database->add_favorite(second, group(33, "A")).has_value());
}

TEST_F(DatabaseTest, FavoritesAreListedInInsertionOrder) {
  const auto user = add_user(random_token());
  ASSERT_TRUE(database->add_favorite(user, teacher(7, "Ivanov I.I.")).has_value());
  ASSERT_TRUE(database->add_favorite(user, group(33, "5130904/40105")).has_value());

  const auto favorites = database->list_favorites(user);

  ASSERT_EQ(favorites.size(), 2u);
  EXPECT_EQ(favorites[0].at("type").get<std::string>(), "teacher");
  EXPECT_EQ(favorites[1].at("type").get<std::string>(), "group");
}

TEST_F(DatabaseTest, UserWithoutFavoritesGetsEmptyList) {
  const auto favorites = database->list_favorites(add_user(random_token()));

  EXPECT_TRUE(favorites.is_array());
  EXPECT_TRUE(favorites.empty());
}

TEST_F(DatabaseTest, FavoritesOfOtherUsersAreNotListed) {
  const auto first = add_user(random_token());
  const auto second = add_user(random_token());
  ASSERT_TRUE(database->add_favorite(first, group(33, "A")).has_value());

  EXPECT_TRUE(database->list_favorites(second).empty());
}

TEST_F(DatabaseTest, OwnFavoriteCanBeRemovedOnce) {
  const auto user = add_user(random_token());
  const auto id = database->add_favorite(user, group(33, "A"))->at("id").get<std::int64_t>();

  EXPECT_TRUE(database->remove_favorite(user, id));
  EXPECT_FALSE(database->remove_favorite(user, id));
  EXPECT_TRUE(database->list_favorites(user).empty());
}

TEST_F(DatabaseTest, FavoriteOfAnotherUserCannotBeRemoved) {
  const auto owner = add_user(random_token());
  const auto stranger = add_user(random_token());
  const auto id =
      database->add_favorite(owner, group(33, "A"))->at("id").get<std::int64_t>();

  EXPECT_FALSE(database->remove_favorite(stranger, id));
  EXPECT_EQ(database->list_favorites(owner).size(), 1u);
}

TEST_F(DatabaseTest, RemovingUnknownFavoriteReturnsFalse) {
  EXPECT_FALSE(database->remove_favorite(add_user(random_token()), 9223372036854775807));
}

TEST_F(DatabaseTest, RemovedFavoriteCanBeAddedAgain) {
  const auto user = add_user(random_token());
  const auto id = database->add_favorite(user, group(33, "A"))->at("id").get<std::int64_t>();
  ASSERT_TRUE(database->remove_favorite(user, id));

  EXPECT_TRUE(database->add_favorite(user, group(33, "A")).has_value());
}
