#include <client/ui/tui_view.hpp>

#include <ftxui/component/component.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>

namespace client {

  using namespace ftxui;

  TuiView::TuiView(std::shared_ptr<ClientController> controller) :
    controller_(std::move(controller)),
    screen_(ScreenInteractive::Fullscreen()) {

    // При обновлении состояния из фонового потока пробуждаем TUI
    controller_->set_on_state_changed([this]() { screen_.PostEvent(Event::Custom); });
  }

  void TuiView::run() {
    auto btn_request = Button("Запросить токен заново",
        [this]() { controller_->request_token_from_server(); });

    auto btn_clear = Button("Очистить токен", [this]() { controller_->clear_token(); });

    auto btn_exit = Button("Выход (q)", [this]() { screen_.ExitLoopClosure()(); });

    auto buttons = Container::Horizontal({ btn_request, btn_clear, btn_exit });

    auto renderer = Renderer(buttons, [this, buttons]() {
      auto state = controller_->get_state();

      Color status_color = Color::White;
      std::string status_badge = "[ИНФО]";

      switch (state.status) {
      case AuthStatus::CheckingLocal:
        status_color = Color::Cyan;
        status_badge = "[ПРОВЕРКА]";
        break;
      case AuthStatus::TokenLoaded:
        status_color = Color::Green;
        status_badge = "[ГОТОВО]";
        break;
      case AuthStatus::RequestingToken:
        status_color = Color::Yellow;
        status_badge = "[ЗАПРОС]";
        break;
      case AuthStatus::TokenObtained:
        status_color = Color::Green;
        status_badge = "[УСПЕХ]";
        break;
      case AuthStatus::Error:
        status_color = Color::Red;
        status_badge = "[ОШИБКА]";
        break;
      }

      std::string display_token = state.token.empty() ? "(отсутствует)" : state.token;

      return vbox({ text(" RUZ SPbSTU Tracker — Клиент ") | bold | hcenter |
                        color(Color::Cyan),
                 separator(),
                 hbox({ text("Сервер:    ") | bold,
                     text(state.server_url) | color(Color::GrayLight) }),
                 hbox({ text("Пользователь: ") | bold,
                     text(state.username) | color(Color::GrayLight) }),
                 hbox({ text("Файл токена:  ") | bold,
                     text(state.storage_path) | color(Color::GrayLight) }),
                 separator(),
                 hbox({ text("Статус: ") | bold,
                     text(status_badge + " ") | color(status_color) | bold,
                     text(state.status_message) | color(status_color) }),
                 hbox({ text("Токен:  ") | bold,
                     text(display_token) |
                         color(state.token.empty() ? Color::GrayDark
                                                   : Color::YellowLight) }),
                 separator(), buttons->Render() | hcenter }) |
             border;
    });

    auto global_handler = CatchEvent(renderer, [this](Event event) {
      if (event == Event::Character('q') || event == Event::Character('Q') ||
          event == Event::Escape) {
        screen_.ExitLoopClosure()();
        return true;
      }
      return false;
    });

    // Запускаем логику контроллера (проверка файла, запрос если нет)
    controller_->start();

    // Запускаем цикл отрисовки FTXUI
    screen_.Loop(global_handler);
  }

}