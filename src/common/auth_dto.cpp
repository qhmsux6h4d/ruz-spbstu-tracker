#include <common/auth_dto.hpp>

namespace common {

  void to_json(nlohmann::json& j, const AuthRequest& req) {
    j = nlohmann::json{ { "username", req.username } };
  }

  void from_json(const nlohmann::json& j, AuthRequest& req) {
    j.at("username").get_to(req.username);
  }

  void to_json(nlohmann::json& j, const AuthResponse& res) {
    j = nlohmann::json{ { "token", res.token } };
  }

  void from_json(const nlohmann::json& j, AuthResponse& res) {
    j.at("token").get_to(res.token);
  }

  void to_json(nlohmann::json& j, const ErrorResponse& err) {
    j = nlohmann::json{ { "error", err.error } };
  }

  void from_json(const nlohmann::json& j, ErrorResponse& err) {
    j.at("error").get_to(err.error);
  }

}
