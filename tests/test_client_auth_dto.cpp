#include <common/auth_dto.hpp>

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <string>

using nlohmann::json;

TEST(AuthDto, SerializesRequest) {
  common::AuthRequest request{ "kate" };
  EXPECT_EQ(json(request).dump(), R"({"username":"kate"})");
}

TEST(AuthDto, DeserializesRequest) {
  auto request = json::parse(R"({"username": "kate"})").get<common::AuthRequest>();
  EXPECT_EQ(request.username, "kate");
}

TEST(AuthDto, SerializesAndDeserializesResponse) {
  common::AuthResponse response{ "abc" };
  EXPECT_EQ(json(response).dump(), R"({"token":"abc"})");
  EXPECT_EQ(json::parse(R"({"token": "abc"})").get<common::AuthResponse>().token, "abc");
}

TEST(AuthDto, SerializesAndDeserializesError) {
  common::ErrorResponse error{ "Invalid username" };
  EXPECT_EQ(json(error).dump(), R"({"error":"Invalid username"})");
  EXPECT_EQ(json::parse(R"({"error": "x"})").get<common::ErrorResponse>().error, "x");
}
