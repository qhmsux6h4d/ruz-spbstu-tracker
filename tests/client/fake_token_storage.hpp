#pragma once

#include <client/storage/token_storage.hpp>

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace client_test {

  class FakeTokenStorage : public client::ITokenStorage {
  public:
    [[nodiscard]] std::optional<std::string> load_token() override {
      std::lock_guard<std::mutex> lock(mutex_);
      return token_;
    }

    bool save_token(std::string_view token) override {
      std::lock_guard<std::mutex> lock(mutex_);
      if (fail_save_)
        return false;
      token_ = std::string(token);
      return true;
    }

    bool clear_token() override {
      std::lock_guard<std::mutex> lock(mutex_);
      const bool had_token = token_.has_value();
      token_.reset();
      return had_token;
    }

    [[nodiscard]] bool has_token() const override {
      std::lock_guard<std::mutex> lock(mutex_);
      return token_.has_value();
    }

    void set_token(std::string token) {
      std::lock_guard<std::mutex> lock(mutex_);
      token_ = std::move(token);
    }

    void set_fail_save(bool fail) {
      std::lock_guard<std::mutex> lock(mutex_);
      fail_save_ = fail;
    }

  private:
    mutable std::mutex mutex_;
    std::optional<std::string> token_;
    bool fail_save_ = false;
  };

}
