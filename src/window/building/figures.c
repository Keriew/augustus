#include "figures.h"

#include "assets/assets.h"
#include "building/building.h"
#include "building/caravanserai.h"
#include "building/lighthouse.h"
#include "building/monument.h"
#include "building/properties.h"
#include "city/buildings.h"
#include "city/trade_policy.h"
#include "city/view.h"
#include "core/config.h"
#include "empire/city.h"
#include "figure/figure.h"
#include "figure/formation.h"
#include "figure/phrase.h"
#include "figure/trader.h"
#include "figuretype/depot.h"
#include "figuretype/trader.h"
#include "graphics/button.h"
#include "graphics/generic_button.h"
#include "graphics/graphics.h"
#include "graphics/image.h"
#include "graphics/lang_text.h"
#include "graphics/panel.h"
#include "graphics/rich_text.h"
#include "graphics/text.h"
#include "graphics/window.h"
#include "scenario/property.h"
#include "translation/translation.h"
#include "widget/city/city.h"
#include "window/city.h"
#include "window/building/utility.h"

#define CAMEL_PORTRAIT 59

static void select_figure(const generic_button *button);
static void depot_recall(const generic_button *button);

static const int FIGURE_TYPE_TO_BIG_FIGURE_IMAGE[] = {
    8, 4, 4, 9, 51, 13, 8, 16, 7, 4, // 0-9
    18, 42, 26, 41, 8, 1, 33, 10, 11, 25, //10-19
    61, 25, 15, 15, 15, 60, 12, 14, 5, 52, //20-29
    52, 2, 3, 6, 6, 13, 8, 8, 17, 12, //30-39
    58, 21, 50, 8, 8, 8, 28, 30, 23, 8, //40-49
    8, 8, 34, 39, 33, 43, 27, 48, 63, 8, //50-59
    8, 8, 8, 8, 53, 8, 38, 62, 54, 55, //60-69
    56, 8, 8, 58, 0, 7, 50, 0, 14, 3, //70-79
    3, 58, 50, 0, 0, 3, 0, 0, 0, 51, //80-89
    0, 0, 7, 17, 7, 0, 0, 13, 0, 0, 0, //90-99
};
// Starting with FIGURE_WORK_CAMP_WORKER = 73,
static const int NEW_FIGURE_TYPES[] = {
    TR_FIGURE_TYPE_WORK_CAMP_WORKER,//73
    TR_FIGURE_TYPE_WORK_CAMP_SLAVE,
    TR_FIGURE_TYPE_WORK_CAMP_ARCHITECT,
    TR_FIGURE_TYPE_MESS_HALL_SUPPLIER,
    TR_FIGURE_TYPE_MESS_HALL_COLLECTOR,
    TR_FIGURE_TYPE_PRIEST_SUPPLIER,
    TR_FIGURE_TYPE_BARKEEP,
    TR_FIGURE_TYPE_BARKEEP_SUPPLIER,//80
    TR_FIGURE_TYPE_TOURIST,
    TR_FIGURE_TYPE_WATCHMAN,
    0,
    0,
    TR_FIGURE_TYPE_CARAVANSERAI_SUPPLIER,
    TR_FIGURE_TYPE_ROBBER,//86
    TR_FIGURE_TYPE_LOOTER,//87
    TR_FIGURE_TYPE_CARAVANSERAI_COLLECTOR,
    TR_FIGURE_TYPE_LIGHTHOUSE_SUPPLIER,
    TR_FIGURE_TYPE_MESS_HALL_COLLECTOR,//90
    0,
    TR_BUILDING_FORT_AUXILIA_INFANTRY,
    TR_FIGURE_TYPE_BEGGAR,
    TR_BUILDING_FORT_ARCHERS,
    TR_FIGURE_ENEMY_CATAPULT,
    0,
    TR_FIGURE_TYPE_PLEBIAN,//97
    TR_FIGURE_TYPE_DOG,//98
    0
};

static generic_button figure_buttons[] = {
    {26, 46, 50, 50, select_figure},
    {86, 46, 50, 50, select_figure, 0, 1},
    {146, 46, 50, 50, select_figure, 0, 2},
    {206, 46, 50, 50, select_figure, 0, 3},
    {266, 46, 50, 50, select_figure, 0, 4},
    {326, 46, 50, 50, select_figure, 0, 5},
    {386, 46, 50, 50, select_figure, 0, 6},
};

static generic_button depot_figure_buttons[] = {
    {90, 160, 100, 22, depot_recall},
};

static struct {
    int figure_images[7];
    unsigned int focus_button_id;
    unsigned int depot_focus_button_id;
    building_info_context *context_for_callback;
} data;

static int big_people_image(figure_type type)
{
    switch (type) {
        case FIGURE_WORK_CAMP_SLAVE:
            return assets_get_image_id("Walkers", "Slave Portrait");
        case FIGURE_CRIMINAL_ROBBER:
        case FIGURE_CRIMINAL_LOOTER:
            return assets_get_image_id("Walkers", "thief_Portrait");
        case FIGURE_CARAVANSERAI_SUPPLIER:
            return assets_get_image_id("Walkers", "caravanserai_overseer_portrait");
        case FIGURE_CARAVANSERAI_COLLECTOR:
            return assets_get_image_id("Walkers", "caravanserai_walker_portrait");
        case FIGURE_MESS_HALL_COLLECTOR:
        case FIGURE_MESS_HALL_FORT_SUPPLIER:
            return assets_get_image_id("Walkers", "M Hall Portrait");
        case FIGURE_TRADE_CARAVAN_DONKEY:
        case FIGURE_TRADE_CARAVAN:
            if (scenario_property_climate() == CLIMATE_DESERT) {
                return image_group(GROUP_BIG_PEOPLE) + CAMEL_PORTRAIT - 1;
            }
            break;
        case FIGURE_BARKEEP:
        case FIGURE_BARKEEP_SUPPLIER:
            return assets_get_image_id("Walkers", "Barkeep Portrait");
        case FIGURE_DEPOT_CART_PUSHER:
            return assets_lookup_image_id(ASSET_OX);
        case FIGURE_MARKET_SUPPLIER:
            return assets_get_image_id("Walkers", "marketbuyer_portrait");
        case FIGURE_WORK_CAMP_ARCHITECT:
            return assets_get_image_id("Walkers", "architect_portrait");
        case FIGURE_WORK_CAMP_WORKER:
            return assets_get_image_id("Walkers", "overseer_portrait");
        case FIGURE_MESS_HALL_SUPPLIER:
            return assets_get_image_id("Walkers", "quartermaster_portrait");
        case FIGURE_FORT_INFANTRY:
            return assets_get_image_id("Warriors", "auxinf_portrait");
        case FIGURE_FORT_ARCHER:
            return assets_get_image_id("Warriors", "auxarch_portrait");
        case FIGURE_ENEMY_CATAPULT:
            return assets_get_image_id("Warriors", "catapult_portrait");
        case FIGURE_DOG:
            return assets_get_image_id("Walkers", "dog_portrait");
        default:
            break;
    }
    return image_group(GROUP_BIG_PEOPLE) + FIGURE_TYPE_TO_BIG_FIGURE_IMAGE[type] - 1;
}

static figure *get_head_of_caravan(figure *f)
{
    while (f->type == FIGURE_TRADE_CARAVAN_DONKEY) {
        f = figure_get(f->leading_figure_id);
    }
    return f;
}

static void draw_trader(building_info_context *c, figure *f)
{
    f = get_head_of_caravan(f);

    int big_people = big_people_image(f->type);
    image_draw(big_people, c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);
    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);

    const empire_city *city = empire_city_get(f->empire_city_id);
    int width = lang_text_draw(64, f->type, c->x_offset + 90, c->y_offset + 139, FONT_NORMAL_BROWN);
    const uint8_t *city_name = empire_city_get_name(city);

    if (f->type != FIGURE_NATIVE_TRADER) {
        text_draw(city_name, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    }
    width = lang_text_draw(129, 1, c->x_offset + 90, c->y_offset + 159, FONT_NORMAL_BROWN);
    int units_capacity = 0;
    switch (f->type) {
        case FIGURE_TRADE_CARAVAN:
            units_capacity = figure_trade_land_trade_units();
            break;
        case FIGURE_TRADE_SHIP:
            units_capacity = figure_trade_sea_trade_units();
            break;
        case FIGURE_NATIVE_TRADER:
            units_capacity = figure_trade_land_trade_units() / 3 + 1; // native traders have 3 times less capacity
            break;
    }
    lang_text_draw_amount(8, 10, units_capacity, c->x_offset + 90 + width, c->y_offset + 159, FONT_NORMAL_BROWN);

    int trader_id = f->trader_id;
    if (f->type == FIGURE_TRADE_SHIP) {
        int text_id;
        switch (f->action_state) {
            case FIGURE_ACTION_114_TRADE_SHIP_ANCHORED: text_id = 6; break;
            case FIGURE_ACTION_112_TRADE_SHIP_MOORED: text_id = 7; break;
            case FIGURE_ACTION_115_TRADE_SHIP_LEAVING: text_id = 8; break;
            default: text_id = 9; break;
        }
        lang_text_draw(129, text_id, c->x_offset + 90, c->y_offset + 179, FONT_NORMAL_BROWN);
    } else {
        int text_id;
        switch (f->action_state) {
            case FIGURE_ACTION_101_TRADE_CARAVAN_ARRIVING:
            case FIGURE_ACTION_160_NATIVE_TRADER_GOING_TO_STORAGE:
                text_id = 12;
                break;
            case FIGURE_ACTION_102_TRADE_CARAVAN_TRADING:
            case FIGURE_ACTION_163_NATIVE_TRADER_AT_STORAGE:
                text_id = 10;
                break;
            case FIGURE_ACTION_103_TRADE_CARAVAN_LEAVING:
                if (trader_has_traded(trader_id)) {
                    text_id = 11;
                } else {
                    text_id = 13;
                }
                break;
            default:
                text_id = 11;
                break;
        }
        lang_text_draw(129, text_id, c->x_offset + 90, c->y_offset + 179, FONT_NORMAL_BROWN);
    }
    if (trader_has_traded(trader_id)) {

        int total_bought = 0;
        int total_sold = 0;
        for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            total_bought += trader_bought_resources(trader_id, r);
            total_sold += trader_sold_resources(trader_id, r);
        }

        // sold
        int y_base = c->y_offset + 205;

        text_draw_number_right_aligned(total_sold, '(', ")", c->x_offset + 435, y_base, FONT_NORMAL_BROWN, 0);

        width = lang_text_draw(129, 5, c->x_offset + 40, y_base, FONT_NORMAL_BROWN);
        for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            if (trader_sold_resources(trader_id, r)) {
                width += text_draw_number(trader_sold_resources(trader_id, r),
                    '@', " ", c->x_offset + 40 + width, y_base, FONT_NORMAL_BROWN, 0);
                int image_id = resource_get_data(r)->image.icon;
                const image *img = image_get(image_id);
                int base_height = (22 - img->original.height) / 2; //max res icon height 22, min 10
                image_draw(image_id, c->x_offset + 33 + width, y_base - 5 + base_height,
                    COLOR_MASK_NONE, SCALE_NONE);
                width += 23;
            }
        }
        // bought
        y_base = c->y_offset + 230;

        text_draw_number_right_aligned(total_bought, '(', ")", c->x_offset + 435, y_base, FONT_NORMAL_BROWN, 0);

        width = lang_text_draw(129, 4, c->x_offset + 40, y_base, FONT_NORMAL_BROWN);
        for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            if (trader_bought_resources(trader_id, r)) {
                width += text_draw_number(trader_bought_resources(trader_id, r),
                    '@', " ", c->x_offset + 40 + width, y_base, FONT_NORMAL_BROWN, 0);
                int image_id = resource_get_data(r)->image.icon;
                const image *img = image_get(image_id);
                int base_height = (22 - img->original.height) / 2; //max res icon height 22, min 10
                image_draw(image_id, c->x_offset + 33 + width, y_base - 5 + base_height,
                    COLOR_MASK_NONE, SCALE_NONE);
                width += 23;
            }
        }
    } else { // nothing sold/bought (yet)
        // selling
        int y_base = c->y_offset + 205;
        width = lang_text_draw(129, 3, c->x_offset + 40, y_base, FONT_NORMAL_BROWN);
        for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            if (city->sells_resource[r] && resource_is_storable(r)) {
                int image_id = resource_get_data(r)->image.icon;
                const image *img = image_get(image_id);
                int base_height = (22 - img->original.height) / 2;
                image_draw(image_id, c->x_offset + 40 + width, y_base - 5 + base_height,
                    COLOR_MASK_NONE, SCALE_NONE);
                width += img->original.width + 5;
            }
        }
        // buying
        y_base = c->y_offset + 230;
        width = lang_text_draw(129, 2, c->x_offset + 40, y_base, FONT_NORMAL_BROWN);
        for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            if (city->buys_resource[r] && resource_is_storable(r)) {
                int image_id = resource_get_data(r)->image.icon;
                const image *img = image_get(image_id);
                int base_height = (22 - img->original.height) / 2;
                image_draw(image_id, c->x_offset + 40 + width, y_base - 5 + base_height,
                    COLOR_MASK_NONE, SCALE_NONE);
                width += img->original.width + 5;
            }
        }
    }

    int x_offset = c->x_offset + 40;
    int y_offset = c->y_offset + 255;
    int y_policy = y_offset + 16;

    //LAND TRADE POLICY (Caravanserai)
    if (f->type != FIGURE_TRADE_SHIP) {
        building *b = building_first_of_type(BUILDING_CARAVANSERAI);
        if (!b || b->monument.phase != MONUMENT_FINISHED) {
            return;
        }
        trade_policy policy = city_trade_policy_get(LAND_TRADE_POLICY);
        if (!policy) {
            text_draw(translation_for(TR_BUILDING_CARAVANSERAI_NO_POLICY), x_offset, y_offset, FONT_NORMAL_BROWN, 0);
        } else if (!building_caravanserai_is_fully_functional()) {
            text_draw(translation_for(TR_BUILDING_CARAVANSERAI_NOT_WORKING), x_offset, y_offset, FONT_NORMAL_RED, 0);
        } else {
            int text_width = text_draw(translation_for(TR_BUILDING_CARAVANSERAI_POLICY_TITLE),
                x_offset, y_offset, FONT_NORMAL_BROWN, 0);
            text_draw((const uint8_t *) ":", x_offset - 5 + text_width, y_offset, FONT_NORMAL_BROWN, 0);
            switch (policy) {
                case TRADE_POLICY_1:
                    text_draw(translation_for(TR_BUILDING_CARAVANSERAI_POLICY_1_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                case TRADE_POLICY_2:
                    text_draw(translation_for(TR_BUILDING_CARAVANSERAI_POLICY_2_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                case TRADE_POLICY_3:
                    text_draw(translation_for(TR_BUILDING_CARAVANSERAI_POLICY_3_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                default:
                    break;
            }
        }
        return;
    }

    //SEA TRADE POLICY (Lighthouse)
    if (f->type == FIGURE_TRADE_SHIP) {
        building *b = building_first_of_type(BUILDING_LIGHTHOUSE);
        if (!b || b->monument.phase != MONUMENT_FINISHED) {
            return;
        }
        trade_policy policy = city_trade_policy_get(SEA_TRADE_POLICY);
        if (!policy) {
            text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_NO_POLICY), x_offset, y_offset, FONT_NORMAL_BROWN, 0);
        } else if (!building_lighthouse_is_fully_functional()) {
            text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_NOT_WORKING), x_offset, y_offset, FONT_NORMAL_RED, 0);
        } else {
            int text_width = text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_POLICY_TITLE),
                x_offset, y_offset, FONT_NORMAL_BROWN, 0);
            text_draw((const uint8_t *) ":", x_offset - 5 + text_width, y_offset, FONT_NORMAL_BROWN, 0);
            switch (policy) {
                case TRADE_POLICY_1:
                    text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_POLICY_1_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                case TRADE_POLICY_2:
                    text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_POLICY_2_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                case TRADE_POLICY_3:
                    text_draw(translation_for(TR_BUILDING_LIGHTHOUSE_POLICY_3_TITLE),
                        x_offset, y_policy, FONT_NORMAL_BROWN, 0);
                    break;
                default:
                    break;
            }
        }
        return;
    }
}

static void draw_enemy(building_info_context *c, figure *f)
{
    int image_id = FIGURE_TYPE_TO_BIG_FIGURE_IMAGE[f->type];
    int enemy_type = formation_get(f->formation_id)->enemy_type;
    switch (f->type) {
        case FIGURE_ENEMY43_SPEAR:
            switch (enemy_type) {
                case ENEMY_5_PERGAMUM: image_id = 44; break;
                case ENEMY_6_SELEUCID: image_id = 46; break;
                case ENEMY_7_ETRUSCAN: image_id = 32; break;
                case ENEMY_8_GREEK: image_id = 36; break;
            }
            break;
        case FIGURE_ENEMY44_SWORD:
            switch (enemy_type) {
                case ENEMY_5_PERGAMUM: image_id = 45; break;
                case ENEMY_6_SELEUCID: image_id = 47; break;
                case ENEMY_9_EGYPTIAN: image_id = 29; break;
            }
            break;
        case FIGURE_ENEMY45_SWORD:
            switch (enemy_type) {
                case ENEMY_7_ETRUSCAN: image_id = 31; break;
                case ENEMY_8_GREEK: image_id = 37; break;
                case ENEMY_10_CARTHAGINIAN: image_id = 22; break;
            }
            break;
        case FIGURE_ENEMY49_FAST_SWORD:
            switch (enemy_type) {
                case ENEMY_0_BARBARIAN: image_id = 21; break;
                case ENEMY_1_NUMIDIAN: image_id = 20; break;
                case ENEMY_4_GOTH: image_id = 35; break;
            }
            break;
        case FIGURE_ENEMY50_SWORD:
            switch (enemy_type) {
                case ENEMY_2_GAUL: image_id = 40; break;
                case ENEMY_3_CELT: image_id = 24; break;
            }
            break;
        case FIGURE_ENEMY51_SPEAR:
            switch (enemy_type) {
                case ENEMY_1_NUMIDIAN: image_id = 20; break;
            }
            break;
    }
    image_draw(image_group(GROUP_BIG_PEOPLE) + image_id - 1, c->x_offset + 28, c->y_offset + 112,
        COLOR_MASK_NONE, SCALE_NONE);

    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    lang_text_draw(37, scenario_property_enemy() + 20, c->x_offset + 92, c->y_offset + 149, FONT_NORMAL_BROWN);
}

static void draw_animal(building_info_context *c, figure *f)
{
    image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);
    if (f->type == FIGURE_DOG) {
        text_draw(translation_for(TR_FIGURE_TYPE_DOG), c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    } else {
        lang_text_draw(64, f->type, c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN);
    }
}

static void draw_boat(building_info_context *c, figure *f)
{
    image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);
    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    lang_text_draw(64, f->type, c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN);
    int text_id;
    switch (f->action_state) {
        case FIGURE_ACTION_191_FISHING_BOAT_GOING_TO_FISH: text_id = 3; break;
        case FIGURE_ACTION_192_FISHING_BOAT_FISHING: text_id = 4; break;
        case FIGURE_ACTION_194_FISHING_BOAT_AT_WHARF: text_id = 6; break;
        case FIGURE_ACTION_195_FISHING_BOAT_RETURNING_WITH_FISH: text_id = 7; break;
        default: text_id = 5; break;//GOING_TO_WHARF
    }
    lang_text_draw_multiline(102, text_id, c->x_offset + 92, c->y_offset + 155, 340, FONT_NORMAL_BROWN);
}

static int cartpusher_returning_empty(figure *f)
{
    switch (f->action_state) {
        case FIGURE_ACTION_27_CARTPUSHER_RETURNING:
        case FIGURE_ACTION_53_WAREHOUSEMAN_RETURNING_EMPTY:
        case FIGURE_ACTION_138_DOCKER_IMPORT_RETURNING:
            return 1;
        default:
            return 0;
    }
}

static void draw_cartpusher(building_info_context *c, figure *f)
{
    if (building_get(f->building_id)->type == BUILDING_ARMOURY) {
        image_draw(assets_get_image_id("Walkers", "barracks_worker_portrait"), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);
    } else {
        image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);
    }
    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    int width = 0;
    if (building_get(f->building_id)->type == BUILDING_ARMOURY) {
        width = text_draw(translation_for(TR_FIGURE_TYPE_ARMORY_CARTPUSHER), c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    } else {
        width = lang_text_draw(64, f->type, c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN);
    }

    if (f->collecting_item_id != RESOURCE_NONE) {
        if (f->resource_id != RESOURCE_NONE) {
            width += lang_text_draw(129, 18, c->x_offset + 92 + width, c->y_offset + 139, FONT_NORMAL_BROWN); //Returning with
        } else {
            width += lang_text_draw(129, 17, c->x_offset + 92 + width, c->y_offset + 139, FONT_NORMAL_BROWN); //Collecting
        }
    }

    if (f->collecting_item_id != RESOURCE_NONE || f->resource_id != RESOURCE_NONE) {
        int res_id = (f->collecting_item_id != RESOURCE_NONE) ? f->collecting_item_id : f->resource_id;

        const image *img = image_get(resource_get_data(res_id)->image.icon);
        int icon_x = (24 - img->original.width + 1) / 2;    //max width  24
        int icon_y = (22 - img->original.height + 1) / 2;   //max height 22

        image_draw(resource_get_data(res_id)->image.icon, c->x_offset + 92 + width + icon_x, c->y_offset + 133 + icon_y,
            COLOR_MASK_NONE, SCALE_NONE);
        width += 24;
    }

    if (f->loads_sold_or_carrying > 0 && f->resource_id != RESOURCE_NONE && !cartpusher_returning_empty(f)) {
        width += text_draw_number(f->loads_sold_or_carrying, 'x', "",
            c->x_offset + 92 + width, c->y_offset + 139, FONT_NORMAL_BROWN, COLOR_MASK_NONE);
    }

    int phrase_height = lang_text_draw_multiline(130, 21 * (c->figure.sound_id - 1) + c->figure.phrase_id + 1,
        c->x_offset + 90, c->y_offset + 160, BLOCK_SIZE * (c->width_blocks - 8), FONT_NORMAL_BROWN);

    if (!f->building_id) {
        return;
    }
    building *source_building = building_get(f->building_id);
    building *target_building = building_get(f->destination_building_id);
    building *last_destination_building = building_get(f->last_destinatation_id);
    int is_returning = 0;
    switch (f->action_state) {
        case FIGURE_ACTION_27_CARTPUSHER_RETURNING:
        case FIGURE_ACTION_53_WAREHOUSEMAN_RETURNING_EMPTY:
        case FIGURE_ACTION_56_WAREHOUSEMAN_RETURNING_WITH_FOOD:
        case FIGURE_ACTION_59_WAREHOUSEMAN_RETURNING_WITH_RESOURCE:
        case FIGURE_ACTION_134_DOCKER_EXPORT_QUEUE:
        case FIGURE_ACTION_137_DOCKER_EXPORT_RETURNING:
        case FIGURE_ACTION_138_DOCKER_IMPORT_RETURNING:
            is_returning = 1;
            break;
    }

    int is_getting = 0;
    switch (f->action_state) {
        case FIGURE_ACTION_54_WAREHOUSEMAN_GETTING_FOOD:
        case FIGURE_ACTION_57_WAREHOUSEMAN_GETTING_RESOURCE:
        case FIGURE_ACTION_56_WAREHOUSEMAN_RETURNING_WITH_FOOD:
        case FIGURE_ACTION_59_WAREHOUSEMAN_RETURNING_WITH_RESOURCE:
            is_getting = 1;
            break;
    }

    if (f->action_state != FIGURE_ACTION_132_DOCKER_IDLING) {
        int x_base = c->x_offset + 40;
        int y_base = c->y_offset + 216;
        if (phrase_height > 60) {
            y_base += 8;
        }

        if (f->action_state == FIGURE_ACTION_234_CARTPUSHER_GOING_TO_ROME_CREATED
            || f->action_state == FIGURE_ACTION_235_CARTPUSHER_GOING_TO_ROME) {
            text_draw(translation_for(TR_FIGURES_CARTPUSHER_GOING_TO_ROME), x_base, y_base, FONT_NORMAL_BROWN, 0);
        } else {
            building *to_building = NULL;
            building *from_building = NULL;

            if (is_returning) {
                width = lang_text_draw(129, 16, x_base, y_base, FONT_NORMAL_BROWN); //returning to
                to_building = source_building;
                if (is_getting) {
                    from_building = target_building;
                } else {
                    from_building = last_destination_building;
                }
            } else {
                width = lang_text_draw(129, 15, x_base, y_base, FONT_NORMAL_BROWN); //going to
                if (is_getting) {
                    to_building = source_building;
                    from_building = target_building;
                } else {
                    to_building = target_building;
                    from_building = source_building;
                }
            }

            if (to_building) {
                width += lang_text_draw(41, to_building->type, x_base + width, y_base, FONT_NORMAL_BROWN);
                if (to_building->storage_id) {
                    width += text_draw_number(to_building->storage_id, 0, "",
                        x_base + width, y_base, FONT_NORMAL_BROWN, COLOR_MASK_NONE);
                }
            }
            width += lang_text_draw(129, 14, x_base + width, y_base, FONT_NORMAL_BROWN); //from
            if (from_building) {
                width += lang_text_draw(41, from_building->type, x_base + width, y_base, FONT_NORMAL_BROWN);
                if (from_building->storage_id) {
                    width += text_draw_number(from_building->storage_id, 0, "",
                        x_base + width, y_base, FONT_NORMAL_BROWN, COLOR_MASK_NONE);
                }
            }
        }
    }
}

static int is_depot_cartpusher_recalled(figure *f)
{
    return f->action_state == FIGURE_ACTION_243_DEPOT_CART_PUSHER_RETURNING;
}

static void draw_depot_cartpusher(building_info_context *c, figure *f)
{
    image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);

    building *depot = building_get(f->building_id);
    resource_type resource = depot->data.depot.current_order.resource_type;

    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    if (f->loads_sold_or_carrying > 0 && f->resource_id != RESOURCE_NONE) {
        image_draw(resource_get_data(resource)->image.icon,
            c->x_offset + 92, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
        text_draw_number(f->loads_sold_or_carrying, 'x', "", c->x_offset + 118, c->y_offset + 139, FONT_NORMAL_BROWN, COLOR_MASK_NONE);
    }

    building *source = building_get(depot->data.depot.current_order.src_storage_id);
    building *destination = building_get(depot->data.depot.current_order.dst_storage_id);

    button_border_draw(c->x_offset + 90, c->y_offset + 160, 100, 22, data.depot_focus_button_id == 1 ||
        is_depot_cartpusher_recalled(f));
    translation_key button_text = is_depot_cartpusher_recalled(f) ?
        TR_FIGURE_INFO_DEPOT_RETURNING : TR_FIGURE_INFO_DEPOT_RECALL;
    text_draw_centered(translation_for(button_text), c->x_offset + 90, c->y_offset + 166,
        100, FONT_NORMAL_BROWN, 0);

    if (is_depot_cartpusher_recalled(f)) {
        return;
    }

    int width = text_draw(translation_for(TR_FIGURE_INFO_DEPOT_DELIVER), c->x_offset + 40, c->y_offset + 200,
        FONT_NORMAL_BROWN, 0);
    image_draw(resource_get_data(resource)->image.icon,
        c->x_offset + 40 + width, c->y_offset + 194, COLOR_MASK_NONE, SCALE_NONE);
    int y_offset = 0;

    if (source->storage_id) {
        y_offset = 16;
        width = text_draw(translation_for(TR_FIGURE_INFO_DEPOT_FROM), c->x_offset + 40, c->y_offset + 200 + y_offset,
            FONT_NORMAL_BROWN, 0);
        width += text_draw_label_and_number(lang_get_string(28, source->type),
            source->storage_id, "",
            c->x_offset + 40 + width, c->y_offset + 200 + y_offset, FONT_NORMAL_BROWN, 0);
    } else {
        width += image_get(resource_get_data(resource)->image.icon)->original.width;
    }
    width += text_draw(translation_for(TR_FIGURE_INFO_DEPOT_TO),
        c->x_offset + 40 + width, c->y_offset + 200 + y_offset, FONT_NORMAL_BROWN, 0);
    text_draw_label_and_number(lang_get_string(28, destination->type),
        destination->storage_id, "",
        c->x_offset + 40 + width, c->y_offset + 200 + y_offset, FONT_NORMAL_BROWN, 0);
}

static void draw_supplier(building_info_context *c, figure *f)
{
    image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);

    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    int width = 0;
    if (f->type == FIGURE_MESS_HALL_SUPPLIER || f->type == FIGURE_PRIEST_SUPPLIER ||
        f->type == FIGURE_BARKEEP_SUPPLIER || f->type == FIGURE_CARAVANSERAI_SUPPLIER ||
        f->type == FIGURE_LIGHTHOUSE_SUPPLIER) {
        int relative_id = f->type - FIGURE_NEW_TYPES;
        width = text_draw(translation_for(NEW_FIGURE_TYPES[relative_id]), c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    } else {
        width = lang_text_draw(64, f->type, c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN);
    }

    resource_type resource = f->collecting_item_id;

    if (f->action_state == FIGURE_ACTION_145_SUPPLIER_GOING_TO_STORAGE) {
        width += lang_text_draw(129, 17, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN);
        image_draw(resource_get_data(resource)->image.icon,
            c->x_offset + 90 + width, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
    } else if (f->action_state == FIGURE_ACTION_146_SUPPLIER_RETURNING) {
        if (resource != RESOURCE_NONE) {
            width += lang_text_draw(129, 18, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN);
            image_draw(resource_get_data(resource)->image.icon,
                c->x_offset + 90 + width, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
        }
    }
    if (c->figure.phrase_id >= 0) {
        lang_text_draw_multiline(130, 21 * (c->figure.sound_id - 1) + c->figure.phrase_id + 1,
            c->x_offset + 90, c->y_offset + 160, 16 * (c->width_blocks - 8), FONT_NORMAL_BROWN);
    }
}

static void draw_monument_worker(building_info_context *c, figure *f)
{
    image_draw(big_people_image(f->type), c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);

    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    int relative_id = f->type - FIGURE_NEW_TYPES;
    int width = text_draw(translation_for(NEW_FIGURE_TYPES[relative_id]), c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    int resource = f->collecting_item_id;

    if (f->action_state == FIGURE_ACTION_204_WORK_CAMP_WORKER_GETTING_RESOURCES ||
        f->action_state == FIGURE_ACTION_251_WORK_CAMP_WORKER_GETTING_FOR_HIGHWAY_STATION) {
        width += lang_text_draw(129, 17, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN);
        image_draw(resource_get_data(resource)->image.icon,
            c->x_offset + 90 + width, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
    } else if (f->action_state == FIGURE_ACTION_205_WORK_CAMP_WORKER_GOING_TO_MONUMENT ||
        f->action_state == FIGURE_ACTION_209_WORK_CAMP_SLAVE_FOLLOWING ||
        f->action_state == FIGURE_ACTION_210_WORK_CAMP_SLAVE_GOING_TO_MONUMENT ||
        f->action_state == FIGURE_ACTION_211_WORK_CAMP_SLAVE_DELIVERING_RESOURCES ||
        f->action_state == FIGURE_ACTION_216_WORK_CAMP_WORKER_ENTERING_MONUMENT ||
        f->action_state == FIGURE_ACTION_252_WORK_CAMP_WORKER_GOING_TO_HIGHWAY_STATION ||
        f->action_state == FIGURE_ACTION_253_WORK_CAMP_SLAVE_GOING_TO_HIGHWAY_STATION) {
        width += lang_text_draw(129, 18, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN);
        image_draw(resource_get_data(resource)->image.icon,
            c->x_offset + 90 + width, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
    }
    int phrase_height = 0;
    if (c->figure.phrase_id >= 0) {
        phrase_height = lang_text_draw_multiline(130, 21 * (c->figure.sound_id - 1) + c->figure.phrase_id + 1,
            c->x_offset + 90, c->y_offset + 160, BLOCK_SIZE * (c->width_blocks - 8), FONT_NORMAL_BROWN);
    }

    // Where the foreman, his carriers or the architect are heading
    if (!f->destination_building_id) {
        return;
    }
    building *destination = building_get(f->destination_building_id);
    int x = c->x_offset + 40;
    int y = c->y_offset + (phrase_height > 60 ? 224 : 216);
    int status = 0;
    switch (f->action_state) {
        case FIGURE_ACTION_204_WORK_CAMP_WORKER_GETTING_RESOURCES:
        case FIGURE_ACTION_251_WORK_CAMP_WORKER_GETTING_FOR_HIGHWAY_STATION:
            width = lang_text_draw(129, 15, x, y, FONT_NORMAL_BROWN); //going to
            width += lang_text_draw(41, destination->type, x + width, y, FONT_NORMAL_BROWN);
            if (destination->storage_id) {
                text_draw_number(destination->storage_id, 0, "", x + width, y, FONT_NORMAL_BROWN, COLOR_MASK_NONE);
            }
            break;
        case FIGURE_ACTION_205_WORK_CAMP_WORKER_GOING_TO_MONUMENT:
        case FIGURE_ACTION_209_WORK_CAMP_SLAVE_FOLLOWING:
        case FIGURE_ACTION_210_WORK_CAMP_SLAVE_GOING_TO_MONUMENT:
        case FIGURE_ACTION_211_WORK_CAMP_SLAVE_DELIVERING_RESOURCES:
        case FIGURE_ACTION_216_WORK_CAMP_WORKER_ENTERING_MONUMENT:
        case FIGURE_ACTION_252_WORK_CAMP_WORKER_GOING_TO_HIGHWAY_STATION:
        case FIGURE_ACTION_253_WORK_CAMP_SLAVE_GOING_TO_HIGHWAY_STATION:
            status = TR_BUILDING_WORK_CAMP_STATUS_DELIVERING_RESOURCES;
            break;
        case FIGURE_ACTION_207_WORK_CAMP_ARCHITECT_GOING_TO_MONUMENT:
            status = TR_BUILDING_ARCHITECT_GUILD_STATUS_GOING_TO_WORK;
            break;
        case FIGURE_ACTION_208_WORK_CAMP_ARCHITECT_WORKING_ON_MONUMENT:
            status = TR_BUILDING_ARCHITECT_GUILD_STATUS_WORKING;
            break;
    }
    if (status) {
        width = text_draw(translation_for(status), x, y, FONT_NORMAL_BROWN, 0);
        text_draw(lang_get_string(28, destination->type), x + width, y, FONT_NORMAL_BROWN, 0);
    }
}

static void draw_normal_figure(building_info_context *c, figure *f)
{
    int image_id = big_people_image(f->type);
    if (f->action_state == FIGURE_ACTION_74_PREFECT_GOING_TO_FIRE ||
        f->action_state == FIGURE_ACTION_75_PREFECT_AT_FIRE) {
        image_id = image_group(GROUP_BIG_PEOPLE) + 18;
    }
    image_draw(image_id, c->x_offset + 28, c->y_offset + 112, COLOR_MASK_NONE, SCALE_NONE);

    lang_text_draw(65, f->name, c->x_offset + 90, c->y_offset + 108, FONT_LARGE_BROWN);
    int width = 0;
    if (f->type >= FIGURE_NEW_TYPES && f->type < FIGURE_TYPE_MAX) {
        int relative_id = f->type - FIGURE_NEW_TYPES;
        width = text_draw(translation_for(NEW_FIGURE_TYPES[relative_id]), c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN, 0);
    } else {
        width = lang_text_draw(64, f->type, c->x_offset + 92, c->y_offset + 139, FONT_NORMAL_BROWN);
    }

    // Goods carried by the helpers of market, tavern, temple, caravanserai and mess hall walkers
    if ((f->type == FIGURE_DELIVERY_BOY || f->type == FIGURE_MESS_HALL_COLLECTOR ||
        f->type == FIGURE_CARAVANSERAI_COLLECTOR) && f->collecting_item_id != RESOURCE_NONE) {
        width += lang_text_draw(129, 18, c->x_offset + 90 + width, c->y_offset + 139, FONT_NORMAL_BROWN);
        image_draw(resource_get_data(f->collecting_item_id)->image.icon,
            c->x_offset + 90 + width, c->y_offset + 135, COLOR_MASK_NONE, SCALE_NONE);
    }

    if (c->figure.phrase_id >= 0) {
        lang_text_draw_multiline(130, 21 * (c->figure.sound_id - 1) + c->figure.phrase_id + 1,
            c->x_offset + 90, c->y_offset + 160, BLOCK_SIZE * (c->width_blocks - 8), FONT_NORMAL_BROWN);
    }

    if (c->figure.phrase_id >= 0) {
        lang_text_draw_multiline(130, 21 * (c->figure.sound_id - 1) + c->figure.phrase_id + 1,
            c->x_offset + 90, c->y_offset + 160, 16 * (c->width_blocks - 8), FONT_NORMAL_BROWN);
    }
    if (f->tourist.tourist_money_spent) {
        int width = text_draw(translation_for(TR_WINDOW_FIGURE_TOURIST), c->x_offset + 92, c->y_offset + 180, FONT_NORMAL_BROWN, 0);
        text_draw_money(f->tourist.tourist_money_spent, c->x_offset + 92 + width, c->y_offset + 180, FONT_NORMAL_BROWN);
    }
}

static void draw_figure_info(building_info_context *c, int figure_id)
{

    figure *f = figure_get(figure_id);
    int type = f->type;
    if (type == FIGURE_TRADE_CARAVAN || type == FIGURE_TRADE_CARAVAN_DONKEY ||
        type == FIGURE_TRADE_SHIP || type == FIGURE_NATIVE_TRADER) {
        draw_trader(c, f);
    } else if (type >= FIGURE_ENEMY43_SPEAR && type <= FIGURE_ENEMY53_AXE) {
        draw_enemy(c, f);
    } else if (type == FIGURE_FISHING_BOAT) {
        draw_boat(c, f);
    } else if (type == FIGURE_SHIPWRECK || figure_is_herd(f) || type == FIGURE_DOG) {
        draw_animal(c, f);
    } else if (type == FIGURE_CART_PUSHER || type == FIGURE_WAREHOUSEMAN || type == FIGURE_DOCKER) {
        draw_cartpusher(c, f);
    } else if (type == FIGURE_MARKET_SUPPLIER || type == FIGURE_MESS_HALL_SUPPLIER ||
        type == FIGURE_PRIEST_SUPPLIER || type == FIGURE_BARKEEP_SUPPLIER ||
        type == FIGURE_CARAVANSERAI_SUPPLIER || type == FIGURE_LIGHTHOUSE_SUPPLIER) {
        draw_supplier(c, f);
    } else if (type == FIGURE_WORK_CAMP_WORKER || type == FIGURE_WORK_CAMP_SLAVE ||
        type == FIGURE_WORK_CAMP_ARCHITECT) {
        draw_monument_worker(c, f);
    } else if (type == FIGURE_DEPOT_CART_PUSHER) {
        draw_depot_cartpusher(c, f);
    } else {
        draw_normal_figure(c, f);
    }
}

void window_building_draw_figure_list(building_info_context *c)
{
    figure *f = figure_get(c->figure.figure_ids[c->figure.selected_index]);
    if (f && (f->type == FIGURE_TRADE_CARAVAN ||
        f->type == FIGURE_TRADE_CARAVAN_DONKEY ||
        f->type == FIGURE_TRADE_SHIP ||
        f->type == FIGURE_NATIVE_TRADER)) {
        inner_panel_draw(c->x_offset + 16, c->y_offset + 40, c->width_blocks - 2, 16);
        button_border_draw(c->x_offset + 24, c->y_offset + 102, BLOCK_SIZE * (c->width_blocks - 3), 185, 0); //white border
        if (c->figure.count <= 0) {
            lang_text_draw_centered(70, 0, c->x_offset, c->y_offset + 120,
                BLOCK_SIZE * c->width_blocks, FONT_NORMAL_BROWN);
        } else {
            for (int i = 0; i < c->figure.count; i++) {
                button_border_draw(c->x_offset + 60 * i + 25, c->y_offset + 45, 52, 52, i == c->figure.selected_index);
                graphics_draw_from_image(data.figure_images[i], c->x_offset + 27 + 60 * i, c->y_offset + 47);
            }
            draw_trader(c, f);
            c->figure.drawn = 1;
            return;
        }
    }

    inner_panel_draw(c->x_offset + 16, c->y_offset + 40, c->width_blocks - 2, 13);
    if (c->figure.count <= 0) {
        lang_text_draw_centered(70, 0, c->x_offset, c->y_offset + 120,
            BLOCK_SIZE * c->width_blocks, FONT_NORMAL_BROWN);
    } else {
        for (int i = 0; i < c->figure.count; i++) {
            button_border_draw(c->x_offset + 60 * i + 25, c->y_offset + 45, 52, 52, i == c->figure.selected_index);
            button_border_draw(c->x_offset + 24, c->y_offset + 102, BLOCK_SIZE * (c->width_blocks - 3), 138, 0);
            graphics_draw_from_image(data.figure_images[i], c->x_offset + 27 + 60 * i, c->y_offset + 47);
        }
        draw_figure_info(c, c->figure.figure_ids[c->figure.selected_index]);
    }
    c->figure.drawn = 1;
}

static void draw_figure_in_city(int figure_id, pixel_coordinate *coord)
{
    int x_cam, y_cam;
    city_view_get_camera_in_pixels(&x_cam, &y_cam);
    int scale = city_view_get_scale();

    int grid_offset = figure_get(figure_id)->grid_offset;
    int x, y;
    city_view_grid_offset_to_xy_view(grid_offset, &x, &y);

    city_view_set_scale(100);
    city_view_set_camera(x - 2, y - 6);

    widget_city_draw_for_figure(figure_id, coord);

    city_view_set_scale(scale);
    city_view_set_camera_from_pixel_position(x_cam, y_cam);
}

void window_building_prepare_figure_list(building_info_context *c)
{
    if (c->figure.count > 0) {
        pixel_coordinate coord = { 0, 0 };
        for (int i = 0; i < c->figure.count; i++) {
            draw_figure_in_city(c->figure.figure_ids[i], &coord);
            data.figure_images[i] = graphics_save_to_image(data.figure_images[i], coord.x, coord.y, 48, 48);
        }
        widget_city_draw();
    }
}

int window_building_handle_mouse_figure_list(const mouse *m, building_info_context *c)
{
    data.context_for_callback = c;
    int handled = generic_buttons_handle_mouse(m, c->x_offset, c->y_offset,
        figure_buttons, c->figure.count, &data.focus_button_id);
    data.context_for_callback = 0;
    figure *f = figure_get(c->figure.figure_ids[c->figure.selected_index]);
    if (f && f->type == FIGURE_DEPOT_CART_PUSHER && !is_depot_cartpusher_recalled(f)) {
        depot_figure_buttons[0].parameter1 = f->id;
        unsigned int focus_id = data.depot_focus_button_id;
        generic_buttons_handle_mouse(m, c->x_offset, c->y_offset, depot_figure_buttons, 1, &data.depot_focus_button_id);
        if (focus_id != data.depot_focus_button_id) {
            window_request_refresh();
        }
    }

    if (c->terrain_type == TERRAIN_INFO_BRIDGE) {
        if (c->show_special_orders) {
            return window_building_handle_mouse_roadblock_orders(m, c);
        } else {
            return window_building_handle_mouse_roadblock_button(m, c);
        }
    }
    return handled;
}

static void select_figure(const generic_button *button)
{
    int index = button->parameter1;
    data.context_for_callback->figure.selected_index = index;
    window_building_play_figure_phrase(data.context_for_callback);
    window_invalidate();
}

void window_building_play_figure_phrase(building_info_context *c)
{
    int figure_id = c->figure.figure_ids[c->figure.selected_index];
    figure *f = figure_get(figure_id);
    c->figure.sound_id = figure_phrase_play(f);
    c->figure.phrase_id = f->phrase_id;
}

static void depot_recall(const generic_button *button)
{
    int figure_id = button->parameter1;
    figure_depot_recall(figure_get(figure_id));
    window_city_show();
}
