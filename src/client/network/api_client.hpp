#pragma once

#include <string>
#include <string_view>
#include <client/network/api_result.hpp>
#include <common/auth_dto.hpp>

namespace client {

  class IApiClient {
  public:
    virtual ~IApiClient() = default;

    virtual void set_auth_token(std::string token) = 0;
    virtual std::string get_auth_token() const = 0;

    // POST /api/v1/auth/token
    virtual ApiResult<common::AuthResponse> request_token(std::string_view username) = 0;
  };

}