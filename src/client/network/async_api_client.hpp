#pragma once

#include <client/network/api_client.hpp>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

namespace client {

  class AsyncApiClient {
  public:
    using TokenCallback = std::function<void(const ApiResult<common::AuthResponse>&)>;

    explicit AsyncApiClient(std::shared_ptr<IApiClient> sync_client);
    ~AsyncApiClient();

    void set_auth_token(std::string token);
    std::string get_auth_token() const;

    // Неблокирующий запуск запроса токена.
    void request_token_async(std::string username, TokenCallback callback);

  private:
    void worker_loop();

    std::shared_ptr<IApiClient> client_;
    std::queue<std::function<void()>> task_queue_;
    std::mutex queue_mutex_;
    std::condition_variable cv_;
    std::atomic<bool> stop_flag_{ false };
    std::thread worker_thread_;
  };

}