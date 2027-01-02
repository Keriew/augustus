#include "scenario_condition_edit.h"

#include "core/string.h"
#include "editor/tool.h"
#include "game/resource.h"
#include "graphics/button.h"
#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/lang_text.h"
#include "graphics/panel.h"
#include "graphics/screen.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "input/input.h"
#include "scenario/event/condition_handler.h"
#include "scenario/event/controller.h"
#include "scenario/event/parameter_data.h"
#include "widget/input_box.h"
#include "widget/map_editor.h"
#include "window/editor/compose_figure_category.h"
#include "window/editor/custom_variables.h"
#include "window/editor/map.h"
#include "window/editor/requests.h"
#include "window/editor/select_scenario_condition_type.h"
#include "window/editor/select_city_by_type.h"
#include "window/editor/select_city_trade_route.h"
#include "window/editor/select_custom_message.h"
#include "window/editor/select_decision.h"
#include "window/editor/select_special_attribute_mapping.h"
#include "window/numeric_input.h"
#include "window/select_list.h"
#include "window/text_input.h"

#define BUTTON_LEFT_PADDING 32
#define BUTTON_WIDTH 608
#define DETAILS_Y_OFFSET 128
#define DETAILS_ROW_HEIGHT 32
#define MAX_TEXT_LENGTH 50
#define MAX_FORMULA_LENGTH 100

static void init(scenario_condition_t *condition);
static void button_amount(const generic_button *button);
static void button_delete(const generic_button *button);
static void button_change_type(const generic_button *button);
static void set_param_value(int value);
static void set_resource_value(int value);
static void set_parameter_being_edited(int value);
static void resource_selection(const generic_button *button);
static void custom_message_selection(void);
static void change_parameter(xml_data_attribute_t *parameter, const generic_button *button);
static int get_param_value(void);

static generic_button buttons[] = {
    {BUTTON_LEFT_PADDING, DETAILS_Y_OFFSET + (0 * DETAILS_ROW_HEIGHT), BUTTON_WIDTH, DETAILS_ROW_HEIGHT - 2, button_amount, 0, 1},
    {BUTTON_LEFT_PADDING, DETAILS_Y_OFFSET + (1 * DETAILS_ROW_HEIGHT), BUTTON_WIDTH, DETAILS_ROW_HEIGHT - 2, button_amount, 0, 2},
    {BUTTON_LEFT_PADDING, DETAILS_Y_OFFSET + (2 * DETAILS_ROW_HEIGHT), BUTTON_WIDTH, DETAILS_ROW_HEIGHT - 2, button_amount, 0, 3},
    {BUTTON_LEFT_PADDING, DETAILS_Y_OFFSET + (3 * DETAILS_ROW_HEIGHT), BUTTON_WIDTH, DETAILS_ROW_HEIGHT - 2, button_amount, 0, 4},
    {BUTTON_LEFT_PADDING, DETAILS_Y_OFFSET + (4 * DETAILS_ROW_HEIGHT), BUTTON_WIDTH, DETAILS_ROW_HEIGHT - 2, button_amount, 0, 5},
    {288, 32, 80, 25, button_delete},
    {32, 64, BUTTON_WIDTH, 32, button_change_type}
};
#define MAX_BUTTONS (sizeof(buttons) / sizeof(generic_button))

static struct {
    unsigned int focus_button_id;
    int parameter_being_edited;
    int parameter_being_edited_current_value;

    uint8_t display_text[MAX_TEXT_LENGTH];
    uint8_t formula[MAX_FORMULA_LENGTH];
    int formula_min_limit;
    int formula_max_limit;
    unsigned int formula_index;
    scenario_condition_t *condition;
    scenario_condition_data_t *xml_info;
    resource_type available_resources[RESOURCE_RANDOM_GOODS + 1];
} data;

static uint8_t *translation_for_param_value(parameter_type type, int value)
{
    memset(data.display_text, 0, MAX_TEXT_LENGTH);
    scenario_events_parameter_data_get_display_string_for_value(type, value, data.display_text, MAX_TEXT_LENGTH);
    return data.display_text;
}

static void init(scenario_condition_t *condition)
{
    data.condition = condition;
    memset(data.formula, 0, MAX_TEXT_LENGTH);
    data.formula_index = 0;
    data.parameter_being_edited = 0;
    data.parameter_being_edited_current_value = 0;
}

static void draw_background(void)
{
    data.xml_info = scenario_events_parameter_data_get_conditions_xml_attributes(data.condition->type);
    window_editor_map_draw_all();
}

static void draw_foreground(void)
{
    graphics_in_dialog();

    outer_panel_draw(0, 0, 42, 24);

    for (unsigned int i = 5; i <= 6; i++) {
        large_label_draw(buttons[i].x, buttons[i].y, buttons[i].width / 16, data.focus_button_id == i + 1 ? 1 : 0);
    }

    text_draw_centered(translation_for(TR_EDITOR_DELETE), 288, 40, 80, FONT_NORMAL_GREEN, COLOR_MASK_NONE);

    text_draw_centered(translation_for(data.xml_info->xml_attr.key), 32, 72, BUTTON_WIDTH, FONT_NORMAL_GREEN, COLOR_MASK_NONE);

    unsigned int button_id = 0;
    if (data.xml_info->xml_parm1.type > PARAMETER_TYPE_UNDEFINED) {
        large_label_draw(buttons[button_id].x, buttons[button_id].y, buttons[button_id].width / 16,
            data.focus_button_id == button_id + 1 ? 1 : 0);
        text_draw_centered(translation_for(data.xml_info->xml_parm1.key),
            buttons[button_id].x, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
        text_draw_centered(translation_for_param_value(data.xml_info->xml_parm1.type, data.condition->parameter1),
            buttons[button_id].x + BUTTON_WIDTH / 2, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
    }
    button_id++;

    if (data.xml_info->xml_parm2.type > PARAMETER_TYPE_UNDEFINED) {
        large_label_draw(buttons[button_id].x, buttons[button_id].y, buttons[button_id].width / 16,
            data.focus_button_id == button_id + 1 ? 1 : 0);
        text_draw_centered(translation_for(data.xml_info->xml_parm2.key),
            buttons[button_id].x, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
        text_draw_centered(translation_for_param_value(data.xml_info->xml_parm2.type, data.condition->parameter2),
            buttons[button_id].x + BUTTON_WIDTH / 2, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
    }
    button_id++;

    if (data.xml_info->xml_parm3.type > PARAMETER_TYPE_UNDEFINED) {
        large_label_draw(buttons[button_id].x, buttons[button_id].y, buttons[button_id].width / 16,
            data.focus_button_id == button_id + 1 ? 1 : 0);
        text_draw_centered(translation_for(data.xml_info->xml_parm3.key),
            buttons[button_id].x, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
        text_draw_centered(translation_for_param_value(data.xml_info->xml_parm3.type, data.condition->parameter3),
            buttons[button_id].x + BUTTON_WIDTH / 2, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
    }
    button_id++;

    if (data.xml_info->xml_parm4.type > PARAMETER_TYPE_UNDEFINED) {
        large_label_draw(buttons[button_id].x, buttons[button_id].y, buttons[button_id].width / 16,
            data.focus_button_id == button_id + 1 ? 1 : 0);
        text_draw_centered(translation_for(data.xml_info->xml_parm4.key),
            buttons[button_id].x, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
        text_draw_centered(translation_for_param_value(data.xml_info->xml_parm4.type, data.condition->parameter4),
            buttons[button_id].x + BUTTON_WIDTH / 2, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
    }
    button_id++;

    if (data.xml_info->xml_parm5.type > PARAMETER_TYPE_UNDEFINED) {
        large_label_draw(buttons[button_id].x, buttons[button_id].y, buttons[button_id].width / 16,
            data.focus_button_id == button_id + 1 ? 1 : 0);
        text_draw_centered(translation_for(data.xml_info->xml_parm5.key),
            buttons[button_id].x, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
        text_draw_centered(translation_for_param_value(data.xml_info->xml_parm5.type, data.condition->parameter5),
            buttons[button_id].x + BUTTON_WIDTH / 2, buttons[button_id].y + 8, buttons[button_id].width / 2,
            FONT_NORMAL_GREEN, COLOR_MASK_NONE);
    }

    lang_text_draw_centered(13, 3, 32, 32 + 16 * 20, BUTTON_WIDTH, FONT_NORMAL_BLACK);

    graphics_reset_dialog();
}

static void close_window(void)
{
    window_go_back();
}

static void handle_input(const mouse *m, const hotkeys *h)
{
    const mouse *m_dialog = mouse_in_dialog(m);
    if (generic_buttons_handle_mouse(m_dialog, 0, 0, buttons, MAX_BUTTONS, &data.focus_button_id)) {
        return;
    }
    if (input_go_back_requested(m, h)) {
        close_window();
    }
}

static void button_delete(const generic_button *button)
{
    scenario_condition_type_delete(data.condition);
    close_window();
}

static void button_change_type(const generic_button *button)
{
    window_editor_select_scenario_condition_type_show(data.condition);
}

static void button_amount(const generic_button *button)
{
    switch (button->parameter1) {
        case 1: change_parameter(&data.xml_info->xml_parm1, button); break;
        case 2: change_parameter(&data.xml_info->xml_parm2, button); break;
        case 3: change_parameter(&data.xml_info->xml_parm3, button); break;
        case 4: change_parameter(&data.xml_info->xml_parm4, button); break;
        case 5: change_parameter(&data.xml_info->xml_parm5, button); break;
    }
}

static void set_formula_value(const uint8_t *formula)
{
    strncpy((char *) data.formula, (const char *) formula, MAX_FORMULA_LENGTH - 1);
    data.formula[MAX_FORMULA_LENGTH - 1] = 0;

    // Get the current parameter's formula index
    int current_index = get_param_value();

    // Add or update formula
    if (!current_index || current_index == 0) {
        // Create new formula
        data.formula_index = scenario_formula_add(data.formula, data.formula_min_limit, data.formula_max_limit);
    } else {
        // Update existing formula
        scenario_formula_change(current_index, data.formula, data.formula_min_limit, data.formula_max_limit);
        data.formula_index = current_index;
    }

    // Save the formula index to the correct parameter
    set_param_value(data.formula_index);
    window_invalidate();
}

static void create_evaluation_formula(xml_data_attribute_t *parameter)
{
    // Get the formula index for THIS specific parameter
    int current_index = get_param_value();

    data.formula_min_limit = parameter->min_limit;
    data.formula_max_limit = parameter->max_limit;
    data.formula_index = current_index; // Store current parameter's index

    if (current_index > 0) {
        const uint8_t *src = scenario_formula_get_string(current_index);
        if (src) {
            strncpy((char *) data.formula, (const char *) src, MAX_FORMULA_LENGTH - 1);
            data.formula[MAX_FORMULA_LENGTH - 1] = '\0';
        } else {
            memset(data.formula, 0, MAX_FORMULA_LENGTH);
        }
    } else {
        memset(data.formula, 0, MAX_FORMULA_LENGTH);
    }

    window_text_input_expanded_show(string_from_ascii("FORMULA"), string_from_ascii("..."), data.formula, MAX_FORMULA_LENGTH,
         set_formula_value, INPUT_BOX_CHARS_FORMULAS);
}
static void set_param_value(int value)
{
    switch (data.parameter_being_edited) {
        case 1:
            data.condition->parameter1 = value;
            return;
        case 2:
            data.condition->parameter2 = value;
            return;
        case 3:
            data.condition->parameter3 = value;
            return;
        case 4:
            data.condition->parameter4 = value;
            return;
        case 5:
            data.condition->parameter5 = value;
            return;
        default:
            return;
    }
}

static int get_param_value(void)
{
    switch (data.parameter_being_edited) {
        case 1:
            return data.condition->parameter1;
        case 2:
            return data.condition->parameter2;
        case 3:
            return data.condition->parameter3;
        case 4:
            return data.condition->parameter4;
        case 5:
            return data.condition->parameter5;
        default:
            return -1;
    }
}

static void set_parameter_being_edited(int value)
{
    data.parameter_being_edited = value;

    switch (value) {
        case 1:
            data.parameter_being_edited_current_value = data.condition->parameter1;
            break;
        case 2:
            data.parameter_being_edited_current_value = data.condition->parameter2;
            break;
        case 3:
            data.parameter_being_edited_current_value = data.condition->parameter3;
            break;
        case 4:
            data.parameter_being_edited_current_value = data.condition->parameter4;
            break;
        case 5:
            data.parameter_being_edited_current_value = data.condition->parameter5;
            break;
        default:
            break;
    }
}

static void set_resource_value(int value)
{
    resource_type resource = data.available_resources[value];
    switch (data.parameter_being_edited) {
        case 1:
            data.condition->parameter1 = resource;
            return;
        case 2:
            data.condition->parameter2 = resource;
            return;
        case 3:
            data.condition->parameter3 = resource;
            return;
        case 4:
            data.condition->parameter4 = resource;
            return;
        case 5:
            data.condition->parameter5 = resource;
            return;
        default:
            return;
    }
}

static void resource_selection(const generic_button *button)
{
    static const uint8_t *resource_texts[RESOURCE_MAX + 4];
    int total_resources = 0;
    for (resource_type resource = RESOURCE_MIN; resource < RESOURCE_MAX; resource++) {
        if (!resource_is_storable(resource)) {
            continue;
        }
        resource_texts[total_resources] = resource_get_data(resource)->text;
        data.available_resources[total_resources] = resource;
        total_resources++;
    }
    resource_texts[total_resources] = translation_for(TR_PARAMETER_VALUE_RESOURCE_RANDOM);
    data.available_resources[total_resources++] = RESOURCE_RANDOM;
    resource_texts[total_resources] = translation_for(TR_PARAMETER_VALUE_RESOURCE_RANDOM_FOOD);
    data.available_resources[total_resources++] = RESOURCE_RANDOM_FOOD;
    resource_texts[total_resources] = translation_for(TR_PARAMETER_VALUE_RESOURCE_RANDOM_RAW_MATERIAL);
    data.available_resources[total_resources++] = RESOURCE_RANDOM_RAW_MATERIAL;
    resource_texts[total_resources] = translation_for(TR_PARAMETER_VALUE_RESOURCE_RANDOM_GOODS);
    data.available_resources[total_resources++] = RESOURCE_RANDOM_GOODS;
    window_select_list_show_text(screen_dialog_offset_x(), screen_dialog_offset_y(), button,
        resource_texts, total_resources, set_resource_value);
}

static void custom_message_selection(void)
{
    window_editor_select_custom_message_show(set_param_value);
}

static void set_param_custom_variable(unsigned int id)
{
    switch (data.parameter_being_edited) {
        case 1:
            data.condition->parameter1 = id;
            return;
        case 2:
            data.condition->parameter2 = id;
            return;
        case 3:
            data.condition->parameter3 = id;
            return;
        case 4:
            data.condition->parameter4 = id;
            return;
        case 5:
            data.condition->parameter5 = id;
            return;
        default:
            return;
    }
}

static void custom_variable_selection(void)
{
    window_editor_custom_variables_show(set_param_custom_variable);
}

static void on_grid_slice_selected(grid_slice *selection)
{
    if (!selection || selection->size == 0) {
        // User cancelled or invalid selection
        editor_tool_clear_selection_callback();
        window_go_back();
        return;
    }
    // Get the start and end grid offsets (opposite corners of the rectangle)
    int start_offset = 0;
    int end_offset = 0;
    editor_tool_get_selection_offsets(&start_offset, &end_offset);

    for (int i = 0; i < selection->size; i++) {
        if (selection->grid_offsets[i]) {
            widget_map_editor_add_draw_context_event_tile(selection->grid_offsets[i], data.condition->parent_event_id);
        }
    }
    data.condition->parameter1 = start_offset;
    data.condition->parameter2 = end_offset;
    scenario_events_fetch_event_tiles_to_editor();
    editor_tool_clear_selection_callback();
    window_go_back();
}

static void start_grid_slice_selection(void)
{
    // Set up the callback
    editor_tool_set_selection_callback(on_grid_slice_selected);
    // Activate the land selection tool
    editor_tool_set_type(TOOL_SELECT_LAND);
    // Switch to the editor map window to allow selection
    window_editor_map_show();
}

static void on_grid_offset_selected(int grid_offset)
{
    data.condition->parameter1 = grid_offset;
    widget_map_editor_add_draw_context_event_tile(grid_offset, data.condition->parent_event_id);
    scenario_events_fetch_event_tiles_to_editor();
    editor_tool_clear_selection_callback();
    window_go_back();
}

static void start_grid_offset_selection(void)
{
    editor_tool_set_single_selection_callback(on_grid_offset_selected);
    editor_tool_set_type(TOOL_SELECT_OFFSET);
    window_editor_map_show();
}

static void change_parameter(xml_data_attribute_t *parameter, const generic_button *button)
{
    set_parameter_being_edited(button->parameter1);
    switch (parameter->type) {
        case PARAMETER_TYPE_NUMBER:
        case PARAMETER_TYPE_MIN_MAX_NUMBER:
            window_numeric_input_bound_show(BUTTON_WIDTH / 2, 0, button, 9, parameter->min_limit, parameter->max_limit,
                set_param_value);
            return;
        case PARAMETER_TYPE_BOOLEAN:
        case PARAMETER_TYPE_BUILDING:
        case PARAMETER_TYPE_BUILDING_COUNTING:
        case PARAMETER_TYPE_CHECK:
        case PARAMETER_TYPE_TERRAIN:
        case PARAMETER_TYPE_DIFFICULTY:
        case PARAMETER_TYPE_ENEMY_TYPE:
        case PARAMETER_TYPE_INVASION_TYPE:
        case PARAMETER_TYPE_POP_CLASS:
        case PARAMETER_TYPE_RATING_TYPE:
        case PARAMETER_TYPE_STANDARD_MESSAGE:
        case PARAMETER_TYPE_STORAGE_TYPE:
        case PARAMETER_TYPE_TARGET_TYPE:
        case PARAMETER_TYPE_GOD:
        case PARAMETER_TYPE_HOUSING_TYPE_WITH_GROUPS:
            window_editor_select_special_attribute_mapping_show(parameter->type, set_param_value, data.parameter_being_edited_current_value);
            return;
        case PARAMETER_TYPE_REQUEST:
            window_editor_requests_show_with_callback(set_param_value);
            return;
        case PARAMETER_TYPE_ROUTE:
            window_editor_select_city_trade_route_show(set_param_value);
            return;
        case PARAMETER_TYPE_FUTURE_CITY:
            window_editor_select_city_by_type_show(set_param_value, EMPIRE_CITY_FUTURE_TRADE, 0);
            return;
        case PARAMETER_TYPE_RESOURCE:
            resource_selection(button);
            return;
        case PARAMETER_TYPE_CUSTOM_MESSAGE:
            custom_message_selection();
            return;
        case PARAMETER_TYPE_CUSTOM_VARIABLE:
            custom_variable_selection();
            return;
        case PARAMETER_TYPE_GRID_SLICE:
            start_grid_slice_selection();
            return;
        case PARAMETER_TYPE_FORMULA:
            create_evaluation_formula(parameter);
            return;
        case PARAMETER_TYPE_GRID_OFFSET:
            // unused yet
            start_grid_offset_selection();
            return;
        case PARAMETER_TYPE_FIGURE_CATEGORY:
            window_editor_compose_figure_category_show(set_param_value, data.condition->parameter3);
            return;
        case PARAMETER_TYPE_DECISION:
            window_editor_select_decision_show(set_param_value);
            return;
        default:
            return;
    }
}

void window_editor_scenario_condition_edit_show(scenario_condition_t *condition)
{
    window_type window = {
        WINDOW_EDITOR_SCENARIO_CONDITION_EDIT,
        draw_background,
        draw_foreground,
        handle_input
    };
    init(condition);
    window_show(&window);
}
