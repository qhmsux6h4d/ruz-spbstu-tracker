#pragma once

#include <string>
#include <nlohmann/json.hpp>

namespace common {

  // Запрос на получение токена: POST /api/v1/auth/token
  struct AuthRequest {
    std::string username;
  };

  struct AuthResponse {
    std::string token;
  };

  struct ErrorResponse {
    std::string error;
  };

  // Сериализация и десериализация JSON
  void to_json(nlohmann::json& j, const AuthRequest& req);
  void from_json(const nlohmann::json& j, AuthRequest& req);

  void to_json(nlohmann::json& j, const AuthResponse& res);
  void from_json(const nlohmann::json& j, AuthResponse& res);

  void to_json(nlohmann::json& j, const ErrorResponse& err);
  void from_json(const nlohmann::json& j, ErrorResponse& err);

}
