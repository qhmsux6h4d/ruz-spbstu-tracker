#pragma once

#include <client/config/client_config.hpp>
#include <client/network/async_api_client.hpp>
#include <client/storage/token_storage.hpp>

#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace client {

  enum class AuthStatus {
    CheckingLocal,
    TokenLoaded,
    RequestingToken,
    TokenObtained,
    Error
  };

  struct AppState {
    AuthStatus status = AuthStatus::CheckingLocal;
    std::string token;
    std::string status_message;
    std::string storage_path;
    std::string server_url;
    std::string username;
  };

  class ClientController {
  public:
    using StateChangedCallback = std::function<void()>;

    ClientController(ClientConfig config, std::shared_ptr<ITokenStorage> storage,
        std::shared_ptr<AsyncApiClient> api_client);

    // Установить коллбэк для перерисовки UI при изменении состояния
    void set_on_state_changed(StateChangedCallback cb);

    // Первоначальная проверка и старт логики
    void start();

    // Запросить токен с сервера заново
    void request_token_from_server();

    // Очистить токен из локального хранилища
    void clear_token();

    AppState get_state() const;

  private:
    void set_status(AuthStatus status, std::string message, std::string token = "");

    ClientConfig config_;
    std::shared_ptr<ITokenStorage> storage_;
    std::shared_ptr<AsyncApiClient> api_;

    mutable std::mutex state_mutex_;
    AppState state_;
    StateChangedCallback on_state_changed_;
  };

}