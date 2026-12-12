#include <client/network/async_api_client.hpp>

namespace client {

  AsyncApiClient::AsyncApiClient(std::shared_ptr<IApiClient> sync_client) :
    client_(std::move(sync_client)) {
    worker_thread_ = std::thread([this]() { worker_loop(); });
  }

  AsyncApiClient::~AsyncApiClient() {
    stop_flag_.store(true);
    cv_.notify_all();
    if (worker_thread_.joinable()) {
      worker_thread_.join();
    }
  }

  void AsyncApiClient::set_auth_token(std::string token) {
    client_->set_auth_token(std::move(token));
  }

  std::string AsyncApiClient::get_auth_token() const {
    return client_->get_auth_token();
  }

  void AsyncApiClient::request_token_async(std::string username, TokenCallback callback) {
    {
      std::lock_guard<std::mutex> lock(queue_mutex_);
      task_queue_.push([this, u = std::move(username), cb = std::move(callback)]() {
        auto result = client_->request_token(u);
        if (cb) {
          cb(result);
        }
      });
    }
    cv_.notify_one();
  }

  void AsyncApiClient::worker_loop() {
    while (!stop_flag_.load()) {
      std::function<void()> task;
      {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        cv_.wait(lock, [this]() { return stop_flag_.load() || !task_queue_.empty(); });

        if (stop_flag_.load() && task_queue_.empty()) {
          break;
        }

        if (!task_queue_.empty()) {
          task = std::move(task_queue_.front());
          task_queue_.pop();
        }
      }

      if (task) {
        task();
      }
    }
  }

}