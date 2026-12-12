#pragma once

#include <client/storage/token_storage.hpp>

#include <filesystem>

namespace client {

  class FileTokenStorage : public ITokenStorage {
  public:
    explicit FileTokenStorage(std::filesystem::path custom_path = {});

    std::optional<std::string> load_token() override;
    bool save_token(std::string_view token) override;
    bool clear_token() override;
    bool has_token() const override;

    // Возвращает путь к файлу, с которым работает хранилище
    const std::filesystem::path& get_path() const noexcept { return path_; }

    // Автоматическое определение стандартного пути в зависимости от ОС
    static std::filesystem::path get_default_token_path();

  private:
    std::filesystem::path path_;
  };

}