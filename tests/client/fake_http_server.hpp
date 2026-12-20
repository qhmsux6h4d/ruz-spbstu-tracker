#pragma once

#include <client/network/http_api_client.hpp>

#include <httplib.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace client_test {

  class FakeHttpServer {
  public:
    struct Request {
      std::string method;
      std::string target;
      std::string body;
      std::string content_type;
      std::string authorization;
      bool has_authorization = false;
    };

    FakeHttpServer() {
      server_.Get(".*", [this](const httplib::Request& request,
                            httplib::Response& response) { handle(request, response); });
      server_.Post(".*", [this](const httplib::Request& request,
                             httplib::Response& response) { handle(request, response); });
      server_.Delete(".*", [this](const httplib::Request& request,
                               httplib::Response& response) { handle(request, response); });

      port_ = server_.bind_to_any_port("127.0.0.1");
      if (port_ < 0)
        throw std::runtime_error("failed to bind a port for the test server");
      thread_ = std::thread([this] { server_.listen_after_bind(); });

      const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
      while (!server_.is_running()) {
        if (std::chrono::steady_clock::now() > deadline) {
          server_.stop();
          thread_.join();
          throw std::runtime_error("the test server did not start in time");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    }

    FakeHttpServer(const FakeHttpServer&) = delete;
    FakeHttpServer& operator=(const FakeHttpServer&) = delete;

    ~FakeHttpServer() {
      server_.stop();
      thread_.join();
    }

    void respond_with(const std::string& method, const std::string& path, int status,
        std::string body = "", std::string content_type = "application/json") {
      std::lock_guard<std::mutex> lock(mutex_);
      routes_[method + " " + path] = Reply{ status, std::move(body), std::move(content_type) };
    }

    [[nodiscard]] std::vector<Request> requests() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return requests_;
    }

    [[nodiscard]] client::HttpApiClient make_client() const {
      return client::HttpApiClient(
          "127.0.0.1", static_cast<uint16_t>(port_), std::chrono::seconds(3));
    }

  private:
    struct Reply {
      int status = 404;
      std::string body;
      std::string content_type;
    };

    void handle(const httplib::Request& request, httplib::Response& response) {
      std::lock_guard<std::mutex> lock(mutex_);
      requests_.push_back(Request{ request.method, request.target, request.body,
          request.get_header_value("Content-Type"),
          request.get_header_value("Authorization"), request.has_header("Authorization") });

      auto route = routes_.find(request.method + " " + request.path);
      if (route == routes_.end()) {
        response.status = 404;
        response.set_content(R"({"error": "no such route"})", "application/json");
        return;
      }
      response.status = route->second.status;
      response.set_content(route->second.body, route->second.content_type);
    }

    httplib::Server server_;
    std::thread thread_;
    int port_ = 0;
    mutable std::mutex mutex_;
    std::map<std::string, Reply> routes_;
    std::vector<Request> requests_;
  };

  [[nodiscard]] inline uint16_t unused_port() {
    httplib::Server server;
    return static_cast<uint16_t>(server.bind_to_any_port("127.0.0.1"));
  }

}
