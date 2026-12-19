#pragma once

#include <client/network/api_client.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace client_test {

  template <typename T>
  using Result = client::ApiResult<T>;

  using TokenResult = Result<common::AuthResponse>;

  template <typename T>
  [[nodiscard]] Result<T> ok(T value, int status = 200) {
    return Result<T>::ok(std::move(value), status);
  }

  template <typename T>
  [[nodiscard]] Result<T> failure(std::string message, int status = 0) {
    return Result<T>::fail(std::move(message), status);
  }

  [[nodiscard]] inline TokenResult token_ok(std::string token, int status = 200) {
    return ok(common::AuthResponse{ std::move(token) }, status);
  }

  [[nodiscard]] inline TokenResult token_error(std::string message, int status = 0) {
    return failure<common::AuthResponse>(std::move(message), status);
  }

  // IApiClient without network. Every call is recorded as a short string such as
  // "get_group_schedule:33:2026-12-07" and answered with a preset result.
  class FakeApiClient : public client::IApiClient {
  public:
    void set_auth_token(std::string token) override {
      std::lock_guard<std::mutex> lock(mutex_);
      auth_token_ = std::move(token);
    }

    [[nodiscard]] std::string get_auth_token() const override {
      std::lock_guard<std::mutex> lock(mutex_);
      return auth_token_;
    }

    TokenResult request_token(std::string_view username) override {
      return answer("request_token:" + std::string(username), token_result_);
    }

    Result<common::FavoritesResponse> get_favorites() override {
      return answer("get_favorites", favorites_result_);
    }

    Result<common::FavoriteItem> add_favorite(
        std::string_view type, int64_t object_id) override {
      return answer("add_favorite:" + std::string(type) + ":" + std::to_string(object_id),
          add_favorite_result_);
    }

    Result<bool> delete_favorite(int64_t id) override {
      return answer("delete_favorite:" + std::to_string(id), delete_favorite_result_);
    }

    Result<common::ScheduleResponse> get_group_schedule(
        int64_t group_id, std::string_view date) override {
      return answer("get_group_schedule:" + std::to_string(group_id) + ":" +
                        std::string(date),
          group_schedule_result_);
    }

    Result<common::ScheduleResponse> get_teacher_schedule(
        int64_t teacher_id, std::string_view date) override {
      return answer("get_teacher_schedule:" + std::to_string(teacher_id) + ":" +
                        std::string(date),
          teacher_schedule_result_);
    }

    Result<std::vector<common::FacultyGroupEntry>> get_groups() override {
      return answer("get_groups", groups_result_);
    }

    Result<common::TeachersResponse> get_teachers() override {
      return answer("get_teachers", teachers_result_);
    }

    Result<std::vector<common::ChangeItem>> get_changes() override {
      return answer("get_changes", changes_result_);
    }

    Result<bool> mark_change_read(int64_t id) override {
      return answer("mark_change_read:" + std::to_string(id), mark_change_read_result_);
    }

    // --- preset answers ---

    void set_token_result(TokenResult result) {
      std::lock_guard<std::mutex> lock(mutex_);
      token_result_ = std::move(result);
    }

    void set_favorites_result(Result<common::FavoritesResponse> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      favorites_result_ = std::move(result);
    }

    void set_add_favorite_result(Result<common::FavoriteItem> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      add_favorite_result_ = std::move(result);
    }

    void set_delete_favorite_result(Result<bool> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      delete_favorite_result_ = std::move(result);
    }

    void set_group_schedule_result(Result<common::ScheduleResponse> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      group_schedule_result_ = std::move(result);
    }

    void set_teacher_schedule_result(Result<common::ScheduleResponse> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      teacher_schedule_result_ = std::move(result);
    }

    void set_groups_result(Result<std::vector<common::FacultyGroupEntry>> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      groups_result_ = std::move(result);
    }

    void set_teachers_result(Result<common::TeachersResponse> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      teachers_result_ = std::move(result);
    }

    void set_changes_result(Result<std::vector<common::ChangeItem>> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      changes_result_ = std::move(result);
    }

    void set_mark_change_read_result(Result<bool> result) {
      std::lock_guard<std::mutex> lock(mutex_);
      mark_change_read_result_ = std::move(result);
    }

    // --- recorded calls ---

    [[nodiscard]] std::vector<std::string> calls() const {
      std::lock_guard<std::mutex> lock(mutex_);
      return calls_;
    }

    // Waits (without polling) until at least `count` calls have arrived.
    [[nodiscard]] bool wait_for_calls(
        std::size_t count, std::chrono::seconds timeout = std::chrono::seconds(3)) {
      std::unique_lock<std::mutex> lock(mutex_);
      return calls_cv_.wait_for(
          lock, timeout, [this, count] { return calls_.size() >= count; });
    }

    // While held, calls are recorded but not answered. Used to keep a request "in flight".
    void hold() {
      std::lock_guard<std::mutex> lock(mutex_);
      held_ = true;
    }

    void release() {
      {
        std::lock_guard<std::mutex> lock(mutex_);
        held_ = false;
      }
      resume_cv_.notify_all();
    }

  private:
    template <typename T>
    Result<T> answer(std::string call, const Result<T>& preset) {
      std::unique_lock<std::mutex> lock(mutex_);
      calls_.push_back(std::move(call));
      calls_cv_.notify_all();
      // A held call waits for release(), but never longer than 5 seconds.
      resume_cv_.wait_for(lock, std::chrono::seconds(5), [this] { return !held_; });
      return preset;
    }

    mutable std::mutex mutex_;
    std::condition_variable calls_cv_;
    std::condition_variable resume_cv_;
    bool held_ = false;
    std::string auth_token_;
    std::vector<std::string> calls_;

    TokenResult token_result_ = token_ok("fake-token");
    Result<common::FavoritesResponse> favorites_result_ = ok(common::FavoritesResponse{});
    Result<common::FavoriteItem> add_favorite_result_ = ok(common::FavoriteItem{}, 201);
    Result<bool> delete_favorite_result_ = ok(true, 204);
    Result<common::ScheduleResponse> group_schedule_result_ =
        ok(common::ScheduleResponse{});
    Result<common::ScheduleResponse> teacher_schedule_result_ =
        ok(common::ScheduleResponse{});
    Result<std::vector<common::FacultyGroupEntry>> groups_result_ =
        ok(std::vector<common::FacultyGroupEntry>{});
    Result<common::TeachersResponse> teachers_result_ = ok(common::TeachersResponse{});
    Result<std::vector<common::ChangeItem>> changes_result_ =
        ok(std::vector<common::ChangeItem>{});
    Result<bool> mark_change_read_result_ = ok(true, 204);
  };

}
