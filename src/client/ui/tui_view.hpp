#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <client/app/client_controller.hpp>
#include <common/changes_dto.hpp>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>

namespace client {

  class TuiView {
  public:
    explicit TuiView(std::shared_ptr<ClientController> controller);

    void run();

  private:
    ftxui::Component create_favorites_tab();
    ftxui::Component create_groups_tab();
    ftxui::Component create_teachers_tab();
    ftxui::Component create_changes_tab();
    ftxui::Component create_schedule_view();

    ftxui::Element render_header();
    ftxui::Element render_footer();
    ftxui::Element render_lesson(const common::LessonItem& lesson, bool is_important);
    ftxui::Element render_day(const common::DaySchedule& day);

    void sync_menus();
    void open_selected_schedule();

    std::shared_ptr<ClientController> controller_;
    ftxui::ScreenInteractive screen_;

    // 0 = [1] Избранное, 1 = [2] Группы, 2 = [3] Преподаватели, 3 = [4] Уведомления, 4 = Расписание
    int active_tab_ = 0;
    int last_list_tab_ = 0;

    int selected_fav_ = 0;
    std::vector<std::string> fav_labels_;
    std::vector<common::FavoriteItem> fav_items_;

    int selected_group_ = 0;
    std::vector<std::string> group_labels_;
    std::vector<std::pair<int64_t, std::string>> group_data_;

    int selected_teacher_ = 0;
    std::vector<std::string> teacher_labels_;
    std::vector<std::pair<int64_t, std::string>> teacher_data_;

    int selected_change_ = 0;
    std::vector<std::string> change_labels_;
    std::vector<common::ChangeItem> change_items_;
  };

}