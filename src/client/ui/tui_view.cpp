#include <client/ui/tui_view.hpp>

#include <algorithm>
#include <ftxui/component/event.hpp>

namespace client {

  using namespace ftxui;

  TuiView::TuiView(std::shared_ptr<ClientController> controller) :
    controller_(std::move(controller)),
    screen_(ScreenInteractive::Fullscreen()) {

    controller_->set_on_state_changed([this]() {
      auto state = controller_->get_state();
      if (!initial_data_loaded_ && 
          (state.status == AuthStatus::TokenLoaded || state.status == AuthStatus::TokenObtained)) {
        initial_data_loaded_ = true;
        controller_->refresh_data();
      }
      screen_.PostEvent(Event::Custom);
    });

    sync_menus();
  }

  void TuiView::sync_menus() {
    auto state = controller_->get_state();

    // 1. Избранное
    fav_items_ = state.favorites;
    std::sort(fav_items_.begin(), fav_items_.end(), [](const auto& a, const auto& b) {
      return a.object.name < b.object.name;
    });
    fav_labels_.clear();
    for (const auto& fav : fav_items_) {
      fav_labels_.push_back(fav.object.name + " (" + (fav.type == "teacher" ? "Преподаватель" : "Группа") + ")");
    }
    if (fav_labels_.empty()) {
      fav_labels_.push_back("(Избранное пусто. Добавьте группу в [2] или преподавателя в [3])");
    }
    if (selected_fav_ >= static_cast<int>(fav_labels_.size())) {
      selected_fav_ = 0;
    }

    // 2. Группы
    group_data_.clear();
    for (const auto& fac : state.faculties) {
      for (const auto& grp : fac.groups) {
        group_data_.push_back({grp.id, grp.name});
      }
    }
    std::sort(group_data_.begin(), group_data_.end(), [](const auto& a, const auto& b) {
      return a.second < b.second;
    });
    group_labels_.clear();
    for (const auto& item : group_data_) {
      group_labels_.push_back(item.second);
    }
    if (group_labels_.empty()) {
      group_labels_.push_back("(Загрузка каталога групп...)");
    }
    if (selected_group_ >= static_cast<int>(group_labels_.size())) {
      selected_group_ = 0;
    }

    // 3. Преподаватели
    teacher_data_.clear();
    for (const auto& tch : state.teachers) {
      teacher_data_.push_back({tch.id, tch.full_name});
    }
    std::sort(teacher_data_.begin(), teacher_data_.end(), [](const auto& a, const auto& b) {
      return a.second < b.second;
    });
    teacher_labels_.clear();
    for (const auto& item : teacher_data_) {
      teacher_labels_.push_back(item.second);
    }
    if (teacher_labels_.empty()) {
      teacher_labels_.push_back("(Загрузка каталога преподавателей...)");
    }
    if (selected_teacher_ >= static_cast<int>(teacher_labels_.size())) {
      selected_teacher_ = 0;
    }

    // 4. Уведомления
    change_items_ = state.changes;
    change_labels_.clear();
    for (const auto& ch : change_items_) {
      std::string target_name = ch.group.has_value() ? ("Группа " + ch.group->name)
                                : ch.teacher.has_value() ? ("Преп. " + ch.teacher->name)
                                : "Расписание";
      change_labels_.push_back(target_name + " | Изменение на неделе " + ch.week.date_start + " — " + ch.week.date_end);
    }
    if (change_labels_.empty()) {
      change_labels_.push_back("(Нет новых уведомлений)");
    }
    if (selected_change_ >= static_cast<int>(change_labels_.size())) {
      selected_change_ = 0;
    }
  }

  void TuiView::open_selected_schedule() {
    selected_schedule_lesson_ = 0;

    if (active_tab_ == 0) {
      if (selected_fav_ >= 0 && selected_fav_ < static_cast<int>(fav_items_.size())) {
        const auto& item = fav_items_[selected_fav_];
        controller_->select_target(item.type, item.object.id, item.object.name);
        last_list_tab_ = 0;
        active_tab_ = 4;
      }
    } else if (active_tab_ == 1) {
      if (selected_group_ >= 0 && selected_group_ < static_cast<int>(group_data_.size())) {
        controller_->select_target("group", group_data_[selected_group_].first, group_data_[selected_group_].second);
        last_list_tab_ = 1;
        active_tab_ = 4;
      }
    } else if (active_tab_ == 2) {
      if (selected_teacher_ >= 0 && selected_teacher_ < static_cast<int>(teacher_data_.size())) {
        controller_->select_target("teacher", teacher_data_[selected_teacher_].first, teacher_data_[selected_teacher_].second);
        last_list_tab_ = 2;
        active_tab_ = 4;
      }
    } else if (active_tab_ == 3) {
      if (selected_change_ >= 0 && selected_change_ < static_cast<int>(change_items_.size())) {
        const auto& ch = change_items_[selected_change_];
        std::string type = ch.teacher.has_value() ? "teacher" : "group";
        int64_t id = ch.teacher.has_value() ? ch.teacher->id : (ch.group.has_value() ? ch.group->id : 0);
        std::string name = ch.teacher.has_value() ? ch.teacher->name : (ch.group.has_value() ? ch.group->name : "");
        std::string date = ch.week.date_start;
        std::replace(date.begin(), date.end(), '.', '-');
        if (id > 0) {
          controller_->load_schedule(type, id, name, date);
          last_list_tab_ = 3;
          active_tab_ = 4;
        }
      }
    }
  }

  Element TuiView::render_header() {
    auto state = controller_->get_state();

    auto make_tab = [&](int idx, const std::string& name) {
      if (active_tab_ == idx) {
        return text(name) | bold | color(Color::Green);
      }
      return text(name) | color(Color::GrayLight);
    };

    std::string notif_label = "[4] Уведомления";
    if (!state.changes.empty()) {
      notif_label += " (" + std::to_string(state.changes.size()) + ")";
    }

    return vbox({
        hbox({
            text(" Пользователь: ") | dim,
            text(state.username) | bold,
            text(" | Статус: ") | dim,
            text(state.is_loading ? "Загрузка..." : state.status_message) |
                color(state.is_loading ? Color::Yellow : Color::Cyan),
            filler(),
            make_tab(0, "[1] Избранное"),
            text("  "),
            make_tab(1, "[2] Группы"),
            text("  "),
            make_tab(2, "[3] Преподаватели"),
            text("  "),
            make_tab(3, notif_label),
            text("  "),
            text("[R] Обновить") | color(Color::GrayLight),
            text("  "),
            text("[Q] Выйти") | color(Color::GrayLight),
            text(" "),
        }),
        separator(),
    });
  }

  Element TuiView::render_footer() {
    Elements hints;
    hints.push_back(text("Подсказки: ") | bold | color(Color::White));

    if (active_tab_ == 0) {
      hints.push_back(text("[d] Удалить из избранного    [s] Расписание") | color(Color::YellowLight));
    } else if (active_tab_ == 1 || active_tab_ == 2) {
      hints.push_back(text("[a] Добавить в избранное    [s] Расписание") | color(Color::YellowLight));
    } else if (active_tab_ == 3) {
      hints.push_back(text("[d] Удалить уведомление    [s] Расписание") | color(Color::YellowLight));
    } else if (active_tab_ == 4) {
      hints.push_back(text("[↑/↓] Прокрутка пар    [p] Прошлая    [c] Текущая    [n] Следующая неделя    [*] Важное    [Esc] Назад") | color(Color::YellowLight));
    }

    return vbox({
        separator(),
        hbox(std::move(hints)),
    });
  }

  Element TuiView::render_lesson(const common::LessonItem& lesson, bool is_important, bool is_focused) {
    std::string time_str = lesson.time_start + " - " + lesson.time_end;
    std::string type_str = lesson.typeObj.has_value() ? ("[" + lesson.typeObj->abbr + "] ") : "";

    std::string rooms_str;
    for (size_t i = 0; i < lesson.auditories.size(); ++i) {
      if (i > 0) rooms_str += ", ";
      rooms_str += lesson.auditories[i].name;
      if (lesson.auditories[i].building.has_value()) {
        rooms_str += " (" + lesson.auditories[i].building->name + ")";
      }
    }

    std::string teachers_str;
    for (size_t i = 0; i < lesson.teachers.size(); ++i) {
      if (i > 0) teachers_str += ", ";
      teachers_str += lesson.teachers[i].full_name;
    }

    auto subject_el = text((is_important ? "★ " : "  ") + type_str + lesson.subject) | bold;
    if (is_focused) {
      subject_el = subject_el | color(Color::Green);
    } else if (is_important) {
      subject_el = subject_el | color(Color::Gold1);
    } else {
      subject_el = subject_el | color(Color::White);
    }

    auto content = vbox({
        hbox({
            text((is_focused ? "▶ " : "  ") + time_str) | bold | color(is_focused ? Color::Green : Color::Cyan),
            separator(),
            subject_el,
        }),
        hbox({
            text("   Ауд: ") | dim,
            text(rooms_str.empty() ? "—" : rooms_str) | color(Color::GrayLight),
            text("  |  Преп: ") | dim,
            text(teachers_str.empty() ? "—" : teachers_str) | color(Color::GrayLight),
        }),
    });

    if (is_focused) {
      // Фокус для автоматической прокрутки yframe к этому элементу
      return content | border | focus | color(Color::Green);
    }
    if (is_important) {
      return content | borderLight | color(Color::Gold1);
    }
    return content;
  }

  Element TuiView::render_day(const common::DaySchedule& day, int& global_counter) {
    static const char* weekday_names[] = {
        "", "ПОНЕДЕЛЬНИК", "ВТОРНИК", "СРЕДА", "ЧЕТВЕРГ", "ПЯТНИЦА", "СУББОТА", "ВОСКРЕСЕНЬЕ"};

    std::string day_title = (day.weekday >= 1 && day.weekday <= 7)
                                ? weekday_names[day.weekday]
                                : ("День " + std::to_string(day.weekday));
    day_title += " (" + day.date + ")";

    Elements lesson_elements;
    if (day.lessons.empty()) {
      lesson_elements.push_back(text("  Нет занятий") | dim);
    } else {
      for (const auto& lesson : day.lessons) {
        bool is_focused = (global_counter == selected_schedule_lesson_);
        bool is_important = controller_->is_lesson_important(lesson);
        lesson_elements.push_back(render_lesson(lesson, is_important, is_focused));
        global_counter++;
      }
    }

    return vbox({
        text(day_title) | bold | color(Color::YellowLight),
        separator(),
        vbox(std::move(lesson_elements)),
    }) | border;
  }

  Component TuiView::create_favorites_tab() {
    MenuOption opt;
    opt.on_enter = [this]() { open_selected_schedule(); };
    auto menu = Menu(&fav_labels_, &selected_fav_, opt);

    return Renderer(menu, [this, menu]() {
      sync_menus();
      return vbox({
          text(" ИЗБРАННОЕ ") | bold | color(Color::YellowLight),
          separator(),
          menu->Render() | vscroll_indicator | frame | flex,
      }) | border | flex;
    });
  }

  Component TuiView::create_groups_tab() {
    MenuOption opt;
    opt.on_enter = [this]() { open_selected_schedule(); };
    auto menu = Menu(&group_labels_, &selected_group_, opt);

    return Renderer(menu, [this, menu]() {
      sync_menus();
      return vbox({
          text(" КАТАЛОГ ГРУПП (по алфавиту) ") | bold | color(Color::Cyan),
          separator(),
          menu->Render() | vscroll_indicator | frame | flex,
      }) | border | flex;
    });
  }

  Component TuiView::create_teachers_tab() {
    MenuOption opt;
    opt.on_enter = [this]() { open_selected_schedule(); };
    auto menu = Menu(&teacher_labels_, &selected_teacher_, opt);

    return Renderer(menu, [this, menu]() {
      sync_menus();
      return vbox({
          text(" КАТАЛОГ ПРЕПОДАВАТЕЛЕЙ (по алфавиту) ") | bold | color(Color::Cyan),
          separator(),
          menu->Render() | vscroll_indicator | frame | flex,
      }) | border | flex;
    });
  }

  Component TuiView::create_changes_tab() {
    MenuOption opt;
    opt.on_enter = [this]() { open_selected_schedule(); };
    auto menu = Menu(&change_labels_, &selected_change_, opt);

    return Renderer(menu, [this, menu]() {
      sync_menus();
      return vbox({
          text(" УВЕДОМЛЕНИЯ ОБ ИЗМЕНЕНИЯХ РАСПИСАНИЯ ") | bold | color(Color::YellowLight),
          separator(),
          menu->Render() | vscroll_indicator | frame | flex,
      }) | border | flex;
    });
  }

  Component TuiView::create_schedule_view() {
    auto dummy = Container::Vertical({});

    return Renderer(dummy, [this]() {
      auto state = controller_->get_state();

      std::string week_title = "Неделя: (текущая)";
      if (state.current_schedule.has_value()) {
        const auto& w = state.current_schedule->week;
        week_title = "Неделя: " + w.date_start + " — " + w.date_end +
                     (w.is_odd ? " [нечётная]" : " [чётная]");
      }

      std::string target_title = state.active_target_name.empty()
                                     ? "Объект не выбран"
                                     : (state.active_target_name + " (" +
                                        (state.active_target_type == "teacher" ? "Преподаватель" : "Группа") + ")");

      // Собираем список всех занятий для клавиатурной навигации
      flat_schedule_lessons_.clear();
      if (state.current_schedule.has_value()) {
        for (const auto& day : state.current_schedule->days) {
          for (const auto& lesson : day.lessons) {
            flat_schedule_lessons_.push_back(lesson);
          }
        }
      }

      if (flat_schedule_lessons_.empty()) {
        selected_schedule_lesson_ = 0;
      } else if (selected_schedule_lesson_ >= static_cast<int>(flat_schedule_lessons_.size())) {
        selected_schedule_lesson_ = static_cast<int>(flat_schedule_lessons_.size()) - 1;
      }

      Elements days_elements;
      if (!state.current_schedule.has_value() || state.current_schedule->days.empty()) {
        if (state.is_loading) {
          days_elements.push_back(text("Загрузка расписания...") | dim | center);
        } else {
          days_elements.push_back(text("Нет данных расписания.") | dim | center);
        }
      } else {
        int global_counter = 0;
        for (const auto& day : state.current_schedule->days) {
          days_elements.push_back(render_day(day, global_counter));
        }
      }

      return vbox({
          hbox({
              text(" " + target_title + " ") | bold | color(Color::Green),
              separator(),
              text(" " + week_title + " ") | bold | color(Color::YellowLight),
          }),
          separator(),
          // vscroll_indicator + yframe обеспечивают плавную прокрутку
          vbox(std::move(days_elements)) | vscroll_indicator | yframe | flex,
      }) | border | flex;
    });
  }

  void TuiView::run() {
    auto tab_favs = create_favorites_tab();
    auto tab_grps = create_groups_tab();
    auto tab_tchs = create_teachers_tab();
    auto tab_changes = create_changes_tab();
    auto tab_sched = create_schedule_view();

    auto tab_content = Container::Tab({tab_favs, tab_grps, tab_tchs, tab_changes, tab_sched}, &active_tab_);

    auto main_renderer = Renderer(tab_content, [this, tab_content]() {
      return vbox({
          render_header(),
          tab_content->Render() | flex,
          render_footer(),
      });
    });

    auto global_handler = CatchEvent(main_renderer, [this](Event event) {
      if (event == Event::Character('q') || event == Event::Character('Q') ||
          event == Event::Character("й") || event == Event::Character("Й")) {
        screen_.ExitLoopClosure()();
        return true;
      }

      if (event == Event::Character('1')) { active_tab_ = 0; return true; }
      if (event == Event::Character('2')) { active_tab_ = 1; return true; }
      if (event == Event::Character('3')) { active_tab_ = 2; return true; }
      if (event == Event::Character('4')) { active_tab_ = 3; return true; }

      if (event == Event::Character('r') || event == Event::Character('R') ||
          event == Event::Character("к") || event == Event::Character("К")) {
        controller_->refresh_data();
        if (active_tab_ == 4) {
          controller_->reload_current_schedule();
        }
        return true;
      }

      // Режим просмотра расписания (active_tab_ == 4)
      if (active_tab_ == 4) {
        // Прокрутка вниз по парам
        if (event == Event::ArrowDown || event == Event::Character('j') || event == Event::Character('J') ||
            event == Event::Character("о") || event == Event::Character("О")) {
          if (!flat_schedule_lessons_.empty() && selected_schedule_lesson_ + 1 < static_cast<int>(flat_schedule_lessons_.size())) {
            selected_schedule_lesson_++;
          }
          return true;
        }

        // Прокрутка вверх по парам
        if (event == Event::ArrowUp || event == Event::Character('k') || event == Event::Character('K') ||
            event == Event::Character("л") || event == Event::Character("Л")) {
          if (selected_schedule_lesson_ > 0) {
            selected_schedule_lesson_--;
          }
          return true;
        }

        // Быстрая прокрутка (PageDown / PageUp)
        if (event == Event::PageDown) {
          if (!flat_schedule_lessons_.empty()) {
            selected_schedule_lesson_ = std::min(static_cast<int>(flat_schedule_lessons_.size()) - 1, selected_schedule_lesson_ + 4);
          }
          return true;
        }
        if (event == Event::PageUp) {
          selected_schedule_lesson_ = std::max(0, selected_schedule_lesson_ - 4);
          return true;
        }
        if (event == Event::Home) {
          selected_schedule_lesson_ = 0;
          return true;
        }
        if (event == Event::End && !flat_schedule_lessons_.empty()) {
          selected_schedule_lesson_ = static_cast<int>(flat_schedule_lessons_.size()) - 1;
          return true;
        }

        // Возврат назад к спискам: Esc или b
        if (event == Event::Escape || event == Event::Character('b') || event == Event::Character('B') ||
            event == Event::Character("и") || event == Event::Character("И")) {
          active_tab_ = last_list_tab_;
          return true;
        }

        if (event == Event::Character('p') || event == Event::Character('P') ||
            event == Event::Character("з") || event == Event::Character("З")) {
          selected_schedule_lesson_ = 0;
          controller_->prev_week();
          return true;
        }
        if (event == Event::Character('c') || event == Event::Character('C') ||
            event == Event::Character("с") || event == Event::Character("С")) {
          selected_schedule_lesson_ = 0;
          controller_->reset_to_current_week();
          return true;
        }
        if (event == Event::Character('n') || event == Event::Character('N') ||
            event == Event::Character("т") || event == Event::Character("Т")) {
          selected_schedule_lesson_ = 0;
          controller_->next_week();
          return true;
        }

        // [*] или [Пробел] — отметить/снять важность выбранного занятия
        if (event == Event::Character(' ') || event == Event::Character('*')) {
          if (selected_schedule_lesson_ >= 0 && selected_schedule_lesson_ < static_cast<int>(flat_schedule_lessons_.size())) {
            controller_->toggle_important_lesson(flat_schedule_lessons_[selected_schedule_lesson_]);
          }
          return true;
        }
      }

      // Списки [1] Избранное, [2] Группы, [3] Преподаватели, [4] Уведомления
      if (active_tab_ >= 0 && active_tab_ <= 3) {
        if (event == Event::Character('s') || event == Event::Character('S') ||
            event == Event::Character("ы") || event == Event::Character("Ы")) {
          open_selected_schedule();
          return true;
        }

        if (active_tab_ == 0 && (event == Event::Character('d') || event == Event::Character('D') ||
                                 event == Event::Character("в") || event == Event::Character("В"))) {
          if (selected_fav_ >= 0 && selected_fav_ < static_cast<int>(fav_items_.size())) {
            controller_->remove_favorite(fav_items_[selected_fav_].id);
          }
          return true;
        }

        if ((active_tab_ == 1 || active_tab_ == 2) &&
            (event == Event::Character('a') || event == Event::Character('A') ||
             event == Event::Character("ф") || event == Event::Character("Ф"))) {
          if (active_tab_ == 1 && selected_group_ >= 0 && selected_group_ < static_cast<int>(group_data_.size())) {
            controller_->add_favorite("group", group_data_[selected_group_].first);
          } else if (active_tab_ == 2 && selected_teacher_ >= 0 && selected_teacher_ < static_cast<int>(teacher_data_.size())) {
            controller_->add_favorite("teacher", teacher_data_[selected_teacher_].first);
          }
          return true;
        }

        if (active_tab_ == 3 && (event == Event::Character('d') || event == Event::Character('D') ||
                                 event == Event::Character("в") || event == Event::Character("В"))) {
          if (selected_change_ >= 0 && selected_change_ < static_cast<int>(change_items_.size())) {
            controller_->mark_change_read(change_items_[selected_change_].change_id);
          }
          return true;
        }

        if (event == Event::Escape) {
          screen_.ExitLoopClosure()();
          return true;
        }
      }

      return false;
    });

    screen_.Post([this]() {
      controller_->start();
    });

    screen_.Loop(global_handler);
  }

}