#include <client/network/http_api_client.hpp>

#include <httplib.h>
#include <nlohmann/json.hpp>

namespace client {

  HttpApiClient::HttpApiClient(std::string host, uint16_t port,
      std::chrono::seconds timeout) :
    host_(std::move(host)),
    port_(port),
    timeout_(timeout) {}

  void HttpApiClient::set_auth_token(std::string token) {
    std::lock_guard<std::mutex> lock(token_mutex_);
    auth_token_ = std::move(token);
  }

  std::string HttpApiClient::get_auth_token() const {
    std::lock_guard<std::mutex> lock(token_mutex_);
    return auth_token_;
  }

  httplib::Headers HttpApiClient::make_headers() const {
    httplib::Headers headers;
    std::lock_guard<std::mutex> lock(token_mutex_);
    if (!auth_token_.empty()) {
      headers.emplace("Authorization", "Bearer " + auth_token_);
    }
    return headers;
  }

  ApiResult<common::AuthResponse>
  HttpApiClient::request_token(std::string_view username) {
    httplib::Client cli(host_, port_);
    cli.set_connection_timeout(timeout_);
    cli.set_read_timeout(timeout_);

    common::AuthRequest req;
    req.username = std::string(username);
    std::string body = nlohmann::json(req).dump();

    // Запрос получения токена выполняется без заголовка Authorization
    auto res = cli.Post("/api/v1/auth/token", body, "application/json");

    if (!res) {
      auto err_str = httplib::to_string(res.error());
      return ApiResult<common::AuthResponse>::fail("Connection failed: " + err_str);
    }

    int status = res->status;

    // Успешный ответ (200 OK или 201 Created)
    if (status == 200 || status == 201) {
      try {
        auto j = nlohmann::json::parse(res->body);
        common::AuthResponse auth_res = j.get<common::AuthResponse>();
        if (auth_res.token.empty()) {
          return ApiResult<common::AuthResponse>::fail("Server returned empty token",
              status);
        }
        return ApiResult<common::AuthResponse>::ok(std::move(auth_res), status);
      } catch (const std::exception& e) {
        return ApiResult<
            common::AuthResponse>::fail(std::string("Failed to parse response JSON: ") +
                                            e.what(),
            status);
      }
    }

    // Обработка ошибок сервера (400, 404, 500 и т.д.)
    try {
      auto j = nlohmann::json::parse(res->body);
      if (j.contains("error")) {
        return ApiResult<common::AuthResponse>::fail(j["error"].get<std::string>(),
            status);
      }
    } catch (...) {
      // Если тело ответа не является JSON
    }

    return ApiResult<common::AuthResponse>::fail("Server error (" +
                                                     std::to_string(status) +
                                                     "): " + res->body,
        status);
  }

}