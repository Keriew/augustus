#include "imperial.h"

#include "city/emperor.h"
#include "city/finance.h"
#include "city/military.h"
#include "city/ratings.h"
#include "city/request.h"
#include "city/resource.h"
#include "core/calc.h"
#include "core/lang.h"
#include "core/string.h"
#include "empire/city.h"
#include "game/campaign.h"
#include "figure/formation_legion.h"
#include "graphics/button.h"
#include "graphics/generic_button.h"
#include "graphics/grid_box.h"
#include "graphics/image.h"
#include "graphics/lang_text.h"
#include "graphics/panel.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "scenario/event/controller.h"
#include "scenario/property.h"
#include "scenario/request.h"
#include "translation/translation.h"
#include "window/donate_to_city.h"
#include "window/empire.h"
#include "window/gift_to_emperor.h"
#include "window/imperium_provinces.h"
#include "window/option_popup.h"
#include "window/popup_dialog.h"
#include "window/resource_settings.h"
#include "window/set_salary.h"

#define ADVISOR_HEIGHT 27
#define RESOURCE_INFO_MAX_TEXT 200
#define TIME_LEFT_WIDTH 272

static void button_donate_to_city(const generic_button *button);
static void button_set_salary(const generic_button *button);
static void button_gift_to_emperor(const generic_button *button);
static void button_provinces(const generic_button *button);

static void button_request(const grid_box_item *item);
static void button_request_resource(const grid_box_item *item);
static void get_request_tooltip(const grid_box_item *item, tooltip_context *c);
static void draw_request(const grid_box_item *item);

static generic_button imperial_buttons[] = {
    {320, 367, 250, 20, button_donate_to_city},
    {70, 393, 500, 20, button_set_salary},
    {320, 341, 250, 20, button_gift_to_emperor},
    {460, 14, 150, 20, button_provinces}
};

static grid_box_type request_buttons = {
    .x = 38,
    .y = 95,
    .width = 35 * BLOCK_SIZE ,
    .height = 211,
    .item_height = 42,
    .item_margin.vertical = 2,
    .extend_to_hidden_scrollbar = 1,
    .on_click = button_request,
    .on_right_click = button_request_resource,
    .draw_item = draw_request,
    .handle_tooltip = get_request_tooltip
};

static struct {
    unsigned int focus_button_id;
    uint8_t tooltip_resource_info[RESOURCE_INFO_MAX_TEXT];
    int total_requests;
    int total_decisions;
    unsigned int selected_resource;
    unsigned int selected_request_id;
    unsigned int selected_decision_id;
} data;

static void init(void)
{
    city_resource_calculate_warehouse_stocks();
    city_resource_calculate_food_stocks_and_supply_wheat();

    data.total_requests = scenario_request_count_visible() + city_request_has_troop_request();
    data.total_decisions = scenario_decision_count_visible();

    grid_box_init(&request_buttons, data.total_requests + data.total_decisions);
    grid_box_set_offset_scrollbar(&request_buttons, 2, 0);
}

static void draw_request(const grid_box_item *item)
{
    int index = item->index;

    button_border_draw(item->x, item->y, item->width, item->height, item->is_focused);
    if (index == 0 && city_request_has_troop_request()) {
        image_draw(resource_get_data(RESOURCE_WEAPONS)->image.icon, item->x + 12, item->y + 10, COLOR_MASK_NONE, SCALE_NONE);
        int width = lang_text_draw(52, 72, item->x + 42, item->y + 6, FONT_NORMAL_WHITE);
        empire_city *city = empire_city_get(city_military_distant_battle_city());
        const uint8_t *city_name = empire_city_get_name(city);
        text_draw(city_name, item->x + 42 + width, item->y + 6, FONT_NORMAL_WHITE, 0);
        int strength_text_id;
        int enemy_strength = city_military_distant_battle_enemy_strength();
        if (enemy_strength < 46) {
            strength_text_id = 73;
        } else if (enemy_strength < 89) {
            strength_text_id = 74;
        } else {
            strength_text_id = 75;
        }
        width = lang_text_draw(52, strength_text_id, item->x + 42, item->y + 24, FONT_NORMAL_WHITE);
        lang_text_draw_amount(8, 4, city_military_months_until_distant_battle(), item->x + 42 + width, item->y + 24, FONT_NORMAL_WHITE);
    } else if (index < data.total_decisions + city_request_has_troop_request()) {
        const scenario_decision_t *decision = scenario_decision_get_visible(index - city_request_has_troop_request());
        text_draw_ellipsized(scenario_text_parse_text(decision->text_ids[0]),
            item->x + 8, item->y + 6, item->width - TIME_LEFT_WIDTH - 30, FONT_NORMAL_GREEN, 0);

        //timer
        int width = lang_text_draw_amount(8, 4, decision->time_left / 16,
            item->x + TIME_LEFT_WIDTH, item->y + 6, FONT_NORMAL_WHITE);
        lang_text_draw(CUSTOM_TRANSLATION, TR_CITY_MESSAGE_TEXT_TIME_LEFT,
            item->x + TIME_LEFT_WIDTH + width, item->y + 6, FONT_NORMAL_WHITE);

        int option_count = scenario_decision_count_options(decision);
        int margin = item->width / 13;
        int width_fraction = 11;
        if (option_count == 2) {
            width_fraction = 5;
        } else if (option_count == 3) {
            width_fraction = 3;
        }
        int box_width = item->width * width_fraction / 13;
        for (int i = 1; i <= option_count; i++) {
            text_draw_centered_ellipsized(scenario_text_parse_text(decision->text_ids[scenario_decision_get_option(decision, i)]),
                item->x + margin * i + box_width * (i - 1), item->y + 24, box_width, FONT_NORMAL_WHITE, 0);
        }
    } else {
        const scenario_request *request = scenario_request_get_visible(index - city_request_has_troop_request() - data.total_decisions);

        text_draw_number(request->amount.requested, '@', " ", 40, item->y + 6, FONT_NORMAL_WHITE, 0);
        image_draw(resource_get_data(request->resource)->image.icon, item->x + 72, item->y + 4, COLOR_MASK_NONE, SCALE_NONE);
        text_draw(resource_get_data(request->resource)->text, item->x + 112, item->y + 6, FONT_NORMAL_WHITE, COLOR_MASK_NONE);

        int width = lang_text_draw_amount(8, 4, request->months_to_comply, item->x + 272, item->y + 6, FONT_NORMAL_WHITE);
        lang_text_draw(12, 2, item->x + 272 + width, item->y + 6, FONT_NORMAL_WHITE);


        if (request->resource == RESOURCE_DENARII) {
            // request for money
            int treasury = city_finance_treasury();
            width = text_draw_number(treasury, '@', " ", item->x + 2, item->y + 24, FONT_NORMAL_WHITE, 0);
            width += lang_text_draw(52, 44, item->x + 2 + width, item->y + 24, FONT_NORMAL_WHITE);
            if (treasury < (int) request->amount.requested) {
                lang_text_draw(52, 48, item->x + 42 + width, item->y + 24, FONT_NORMAL_WHITE);
            } else {
                lang_text_draw(52, 47, item->x + 42 + width, item->y + 24, FONT_NORMAL_WHITE);
            }
        } else {
            // normal goods request
            int using_granaries;
            int amount_stored = city_resource_get_amount_including_granaries(request->resource,
                request->amount.requested, &using_granaries, 1);
            int y_offset = item->y + 24;
            width = text_draw_number(amount_stored, '@', " ", item->x + 2, y_offset, FONT_NORMAL_WHITE, 0);
            if (using_granaries) {
                width += text_draw(translation_for(TR_ADVISOR_IN_STORAGE), item->x + 2 + width, y_offset, FONT_NORMAL_WHITE, 0);
            } else {
                width += lang_text_draw(52, 43, item->x + 2 + width, y_offset, FONT_NORMAL_WHITE);
            }
            if (amount_stored < (int) request->amount.requested) {
                lang_text_draw(52, 48, item->x + 42 + width, y_offset, FONT_NORMAL_WHITE);
            } else {
                lang_text_draw(52, 47, item->x + 42 + width, y_offset, FONT_NORMAL_WHITE);
            }
        }
    }
}

static int draw_background(void)
{
    city_emperor_calculate_gift_costs();

    outer_panel_draw(0, 0, 40, ADVISOR_HEIGHT);
    image_draw(image_group(GROUP_ADVISOR_ICONS) + 2, 10, 10, COLOR_MASK_NONE, SCALE_NONE);

    // Imperium: leave room for the provinces button in campaigns
    text_draw_ellipsized(scenario_player_name(), 60, 12, game_campaign_is_active() ? 390 : 564, FONT_LARGE_BLACK, 0);

    int width = lang_text_draw(52, 0, 60, 44, FONT_NORMAL_BLACK);
    text_draw_number(city_rating_favor(), '@', " ", 60 + width, 44, FONT_NORMAL_BLACK, 0);

    lang_text_draw_multiline(52, city_rating_favor() / 5 + 22, 60, 60, 544, FONT_NORMAL_BLACK);

    inner_panel_draw(32, 90, 36, 14);

    grid_box_request_refresh(&request_buttons);

    return ADVISOR_HEIGHT;
}

static void draw_foreground(void)
{
    inner_panel_draw(64, 324, 32, 6);

    lang_text_draw(32, city_emperor_rank(), 72, 338, FONT_LARGE_BROWN);

    int width = lang_text_draw(52, 1, 72, 372, FONT_NORMAL_WHITE);
    text_draw_money(city_emperor_personal_savings(), 80 + width, 372, FONT_NORMAL_WHITE);

    button_border_draw(320, 367, 250, 20, data.focus_button_id == 1);
    lang_text_draw_centered(52, 2, 320, 372, 250, FONT_NORMAL_WHITE);

    button_border_draw(70, 393, 500, 20, data.focus_button_id == 2);
    width = lang_text_draw(52, city_emperor_salary_rank() + 4, 120, 398, FONT_NORMAL_WHITE);
    width += text_draw_number(city_emperor_salary_amount(), '@', " ", 120 + width, 398, FONT_NORMAL_WHITE, 0);
    lang_text_draw(52, 3, 120 + width, 398, FONT_NORMAL_WHITE);

    button_border_draw(320, 341, 250, 20, data.focus_button_id == 3);
    lang_text_draw_centered(52, 49, 320, 346, 250, FONT_NORMAL_WHITE);

    if (game_campaign_is_active()) {
        button_border_draw(460, 14, 150, 20, data.focus_button_id == 4);
        text_draw_centered(translation_for(TR_IMPERIUM_PROVINCES_BUTTON), 460, 19, 150, FONT_NORMAL_BLACK, 0);
    }

    grid_box_draw(&request_buttons);
    if (!(data.total_requests + data.total_decisions)) {
        lang_text_draw_multiline(52, 21, 64, 160, 512, FONT_NORMAL_WHITE);
    }
}

static int handle_mouse(const mouse *m)
{
    if (generic_buttons_handle_mouse(m, 0, 0, imperial_buttons, game_campaign_is_active() ? 4 : 3,
        &data.focus_button_id)) {
        return 1;
    }
    return grid_box_handle_input(&request_buttons, m, 1);
}

static void button_donate_to_city(const generic_button *button)
{
    window_donate_to_city_show();
}

static void button_set_salary(const generic_button *button)
{
    window_set_salary_show();
}

static void button_gift_to_emperor(const generic_button *button)
{
    window_gift_to_emperor_show();
}

static void button_provinces(const generic_button *button)
{
    window_imperium_provinces_show();
}

static void confirm_nothing(int accepted, int checked)
{}

static void confirm_send_troops(int accepted, int checked)
{
    if (accepted) {
        formation_legions_dispatch_to_distant_battle();
        city_military_clear_empire_service_legions();
        window_empire_show();
    }
}

static void confirm_send_goods(int accepted, int checked)
{
    if (accepted) {
        scenario_request_dispatch(data.selected_request_id);
        if (!checked && city_resource_is_stockpiled(data.selected_resource)) {
            city_resource_toggle_stockpiled(data.selected_resource);
        }
        data.total_requests -= 1;
        grid_box_update_total_items(&request_buttons, data.total_requests + data.total_decisions);
    }
}

static void select_option(int selection)
{
    if (!selection) {
        return;
    }

    scenario_decision_t *decision = scenario_decision_get(data.selected_decision_id);
    decision->decision = selection;
    decision->time_left = 0;
    data.total_decisions -= 1;
    grid_box_update_total_items(&request_buttons, data.total_requests + data.total_decisions);
}

static void button_request(const grid_box_item *item)
{
    int index = item->index;
    if (index < data.total_decisions + city_request_has_troop_request() && index >= city_request_has_troop_request()) {
        const scenario_decision_t *decision = scenario_decision_get_visible(index - city_request_has_troop_request());

        static option_menu_item options[3];
        int num_options = scenario_decision_count_options(decision);
        for (int i = DECISION_OPTION_1; i <= num_options; i++) {
            int option_index = scenario_decision_get_option(decision, i);
            options[option_index - 1].header = TR_PARAMETER_OPTION_1 + option_index - 1;
            options[option_index - 1].desc_type = OPTION_MENU_DESC_STRING;
            options[option_index - 1].desc.str = calloc(1, MAX_SCENARIO_TEXT_LENGTH * 2);
            string_copy(scenario_text_parse_text(decision->text_ids[option_index]), (uint8_t *)options[option_index - 1].desc.str,
                MAX_SCENARIO_TEXT_LENGTH * 2); // parsed texts can be longer than normal scenario texts
        }

        data.selected_decision_id = decision->id;

        uint8_t *header_desc = calloc(1, MAX_SCENARIO_TEXT_LENGTH * 2);
        string_copy(scenario_text_parse_text(decision->text_ids[0]), header_desc, MAX_SCENARIO_TEXT_LENGTH * 2);

        window_option_popup_show(TR_DIALOG_IMPERIAL_DECISION, header_desc,
            options, num_options, select_option, 0, 0, OPTION_MENU_SMALL_ROW);
    } else {
        int status = city_request_get_status(index - data.total_decisions * (index || !city_request_has_troop_request()));
        if (!status) {
            return;
        }
        switch (status) {
            case CITY_REQUEST_STATUS_NO_LEGIONS_AVAILABLE:
                window_popup_dialog_show(POPUP_DIALOG_NO_LEGIONS_AVAILABLE, confirm_nothing, 0);
                break;
            case CITY_REQUEST_STATUS_NO_LEGIONS_SELECTED:
                window_popup_dialog_show(POPUP_DIALOG_NO_LEGIONS_SELECTED, confirm_nothing, 0);
                break;
            case CITY_REQUEST_STATUS_CONFIRM_SEND_LEGIONS:
                window_popup_dialog_show(POPUP_DIALOG_SEND_TROOPS, confirm_send_troops, 2);
                break;
            case CITY_REQUEST_STATUS_NOT_ENOUGH_RESOURCES:
                window_popup_dialog_show(POPUP_DIALOG_NOT_ENOUGH_GOODS, confirm_nothing, 0);
                break;
            default:
                data.selected_resource = city_get_request_resource(index - data.total_decisions);
                data.selected_request_id = (status - CITY_REQUEST_STATUS_MAX) & ~CITY_REQUEST_STATUS_RESOURCES_FROM_GRANARY;
                if (status & CITY_REQUEST_STATUS_RESOURCES_FROM_GRANARY) {
                    window_popup_dialog_show_confirmation(
                        translation_for(TR_ADVISOR_DISPATCHING_FOOD_FROM_GRANARIES_TITLE),
                        translation_for(TR_ADVISOR_DISPATCHING_FOOD_FROM_GRANARIES_TEXT),
                        city_resource_is_stockpiled(data.selected_resource) ? translation_for(TR_ADVISOR_KEEP_STOCKPILING) : 0,
                        confirm_send_goods);
                } else {
                    window_popup_dialog_show_confirmation(
                        lang_get_string(5, POPUP_DIALOG_SEND_GOODS),
                        lang_get_string(5, POPUP_DIALOG_SEND_GOODS + 1),
                        city_resource_is_stockpiled(data.selected_resource) ? translation_for(TR_ADVISOR_KEEP_STOCKPILING) : 0,
                        confirm_send_goods);
                }
                break;
        }
    }
}

// Used for showing the resource settings window on right click
static void button_request_resource(const grid_box_item *item)
{
    int index = item->index;

    // return if it's a decision not a request or a troop request
    if (index < data.total_decisions + city_request_has_troop_request()) {
        return;
    }

    // Make sure there's a request pending at this index
    if (!city_request_get_status(index - data.total_decisions)) {
        return;
    }

    data.selected_resource = city_get_request_resource(index - data.total_decisions);

    // we can't manage money with the resource settings window
    if (data.selected_resource == RESOURCE_DENARII) {
        return;
    }

    window_resource_settings_show(data.selected_resource);
}

static void write_resource_storage_tooltip(tooltip_context *c, int resource)
{
    int amount_warehouse = city_resource_count_warehouses_amount(resource);
    int amount_granary = city_resource_count_food_on_granaries(resource) / RESOURCE_ONE_LOAD;
    uint8_t *text = data.tooltip_resource_info;
    text += string_from_int(text, amount_warehouse, 0);
    *text = ' ';
    text++;
    text = string_copy(lang_get_string(52, 43), text, RESOURCE_INFO_MAX_TEXT - (int) (text - data.tooltip_resource_info));
    *text = '\n';
    text++;
    text += string_from_int(text, amount_granary, 0);
    *text = ' ';
    text++;
    text = string_copy(translation_for(TR_ADVISOR_FROM_GRANARIES), text, RESOURCE_INFO_MAX_TEXT - (int) (text - data.tooltip_resource_info));
    c->precomposed_text = data.tooltip_resource_info;
}

static void get_request_tooltip(const grid_box_item *item, tooltip_context *c)
{
    int index = item->index;
    if (index < data.total_decisions + city_request_has_troop_request()) {
        return;
    }
    int request_status = city_request_get_status(index - data.total_decisions * (index || !city_request_has_troop_request()));
    if (request_status == CITY_REQUEST_STATUS_NOT_ENOUGH_RESOURCES || request_status >= CITY_REQUEST_STATUS_MAX) {
        const scenario_request *request = scenario_request_get_visible(index - city_request_has_troop_request() - data.total_decisions);
        int using_granaries;
        city_resource_get_amount_including_granaries(request->resource, request->amount.requested, &using_granaries, 1);
        if (using_granaries) {
            write_resource_storage_tooltip(c, request->resource);
        }
    }
}

static void get_tooltip_text(advisor_tooltip_result *r)
{
    if (data.focus_button_id && data.focus_button_id <= 2) {
        r->text_id = 93 + data.focus_button_id;
    } else if (data.focus_button_id == 3) {
        r->text_id = 131;
    } else {
        tooltip_context c = {0};
        grid_box_handle_tooltip(&request_buttons, &c);
        r->precomposed_text = c.precomposed_text;
    }
}

const advisor_window_type *window_advisor_imperial(void)
{
    init();
    static const advisor_window_type window = {
        draw_background,
        draw_foreground,
        handle_mouse,
        get_tooltip_text
    };
    return &window;
}
