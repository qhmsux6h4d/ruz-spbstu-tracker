#pragma once

#include <client/app/client_controller.hpp>

#include <memory>
#include <ftxui/component/screen_interactive.hpp>

namespace client {

  class TuiView {
  public:
    explicit TuiView(std::shared_ptr<ClientController> controller);

    // Запуск цикла отображения терминала (блокирующий вызов для главного потока)
    void run();

  private:
    std::shared_ptr<ClientController> controller_;
    ftxui::ScreenInteractive screen_;
  };

}