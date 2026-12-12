#pragma once

#include <cstdint>
#include <ostream>
#include <string>
#include <string_view>

namespace client {

  struct ClientConfig {
    std::string host = "127.0.0.1";
    uint16_t port = 8080;
    std::string username = "student";
    bool show_help = false;

    // Парсинг аргументов командной строки.
    static ClientConfig parse(int argc, const char* const argv[]);

    static void print_help(std::ostream& os);
  };

}