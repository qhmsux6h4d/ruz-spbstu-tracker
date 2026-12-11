#pragma once

#include <client/network/api_client.hpp>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace client_test {

  using TokenResult = client::ApiResult<common::AuthResponse>;

  inline TokenResult token_ok(std::string token, int status = 200) {
    return TokenResult::ok(common::AuthResponse{ std::move(token) }, status);
  }

  inline TokenResult token_error(std::string message, int status = 0) {
    return TokenResult::fail(std::move(message), status);
  }

  class FakeApiClient : public client::IApiClient {
  public:
    TokenResult request_token(std::string_view username) override {
      std::lock_guard<std::mutex> lock(mutex_);
      usernames_.emplace_back(username);
      calls_cv_.notify_all();
      return result_;
    }

    void set_result(TokenResult result) {
      std::lock_guard<std::mutex> lock(mutex_);
      result_ = std::move(result);
    }

    std::vector<std::string> usernames() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return usernames_;
    }

    std::size_t calls() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return usernames_.size();
    }

    bool wait_for_calls(std::size_t count,
        std::chrono::seconds timeout = std::chrono::seconds(3)) {
      std::unique_lock<std::mutex> lock(mutex_);
      return calls_cv_.wait_for(lock, timeout,
          [this, count] { return usernames_.size() >= count; });
    }

  private:
    mutable std::mutex mutex_;
    mutable std::condition_variable calls_cv_;
    TokenResult result_ = token_ok("fake-token");
    std::vector<std::string> usernames_;
  };

}
