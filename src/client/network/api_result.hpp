#pragma once

#include <string>
#include <utility>

namespace client {

  template <typename T>
  struct ApiResult {
    bool success = false;
    T data{};
    std::string error;
    int status_code = 0;

    bool is_ok() const noexcept { return success; }

    static ApiResult<T> ok(T value, int status = 200) {
      ApiResult<T> res;
      res.success = true;
      res.data = std::move(value);
      res.status_code = status;
      return res;
    }

    static ApiResult<T> fail(std::string error_message, int status = 0) {
      ApiResult<T> res;
      res.success = false;
      res.error = std::move(error_message);
      res.status_code = status;
      return res;
    }
  };

}