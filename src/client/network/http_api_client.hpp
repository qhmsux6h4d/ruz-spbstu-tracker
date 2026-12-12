#pragma once

#include <chrono>
#include <mutex>
#include <string>
#include <client/network/api_client.hpp>
#include <httplib.h>

namespace client {

  class HttpApiClient : public IApiClient {
  public:
    HttpApiClient(std::string host, uint16_t port,
        std::chrono::seconds timeout = std::chrono::seconds(5));

    void set_auth_token(std::string token) override;
    std::string get_auth_token() const override;

    ApiResult<common::AuthResponse> request_token(std::string_view username) override;

  protected:
    httplib::Headers make_headers() const;

  private:
    std::string host_;
    uint16_t port_;
    std::chrono::seconds timeout_;

    mutable std::mutex token_mutex_;
    std::string auth_token_;
  };

}