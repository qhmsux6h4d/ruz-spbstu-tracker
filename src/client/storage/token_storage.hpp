#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace client {

  class ITokenStorage {
  public:
    virtual ~ITokenStorage() = default;

    // Загрузить сохранённый токен. Возвращает std::nullopt, если файл не существует или
    // пуст.
    virtual std::optional<std::string> load_token() = 0;

    // Сохранить токен на диск. Возвращает true при успехе.
    virtual bool save_token(std::string_view token) = 0;

    // Удалить сохранённый токен.
    virtual bool clear_token() = 0;

    // Проверить наличие непустого токена.
    virtual bool has_token() const = 0;
  };

}