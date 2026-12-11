#include <client/network/async_api_client.hpp>

#include "fake_api_client.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using client_test::token_error;
using client_test::token_ok;
using client_test::TokenResult;

namespace {

  class Collector {
  public:
    client::AsyncApiClient::TokenCallback callback() {
      return [this](const TokenResult& result) {
        std::lock_guard<std::mutex> lock(mutex_);
        results_.push_back(result);
        cv_.notify_all();
      };
    }

    std::vector<TokenResult> results() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return results_;
    }

    bool wait_for_count(std::size_t count,
        std::chrono::seconds timeout = std::chrono::seconds(3)) {
      std::unique_lock<std::mutex> lock(mutex_);
      return cv_.wait_for(lock, timeout,
          [this, count] { return results_.size() >= count; });
    }

  private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<TokenResult> results_;
  };

  // Members are destroyed in reverse order: the async client (and its worker thread)
  // is stopped first, so no callback can outlive the collector or the fake.
  class AsyncApiClientTest : public testing::Test {
  protected:
    std::shared_ptr<client_test::FakeApiClient> fake =
        std::make_shared<client_test::FakeApiClient>();
    Collector collector;
    client::AsyncApiClient async{ fake };
  };

}

TEST_F(AsyncApiClientTest, DeliversSuccessfulResultToCallback) {
  fake->set_result(token_ok("token-42", 201));

  async.request_token_async("kate", collector.callback());
  ASSERT_TRUE(collector.wait_for_count(1));

  const auto result = collector.results().at(0);
  EXPECT_TRUE(result.is_ok());
  EXPECT_EQ(result.data.token, "token-42");
  EXPECT_EQ(result.status_code, 201);
  EXPECT_EQ(fake->usernames(), (std::vector<std::string>{ "kate" }));
}

TEST_F(AsyncApiClientTest, DeliversFailureToCallback) {
  fake->set_result(token_error("Invalid username", 400));

  async.request_token_async("", collector.callback());
  ASSERT_TRUE(collector.wait_for_count(1));

  const auto result = collector.results().at(0);
  EXPECT_FALSE(result.is_ok());
  EXPECT_EQ(result.error, "Invalid username");
  EXPECT_EQ(result.status_code, 400);
}

TEST_F(AsyncApiClientTest, ProcessesRequestsInOrder) {
  async.request_token_async("a", collector.callback());
  async.request_token_async("b", collector.callback());
  async.request_token_async("c", collector.callback());
  ASSERT_TRUE(collector.wait_for_count(3));

  EXPECT_EQ(fake->usernames(), (std::vector<std::string>{ "a", "b", "c" }));
}

TEST_F(AsyncApiClientTest, AcceptsEmptyCallback) {
  async.request_token_async("kate", nullptr);
  ASSERT_TRUE(fake->wait_for_calls(1));
  EXPECT_EQ(fake->calls(), 1u);
}
