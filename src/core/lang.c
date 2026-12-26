#include "core/lang.h"

#include "building/building.h"
#include "core/buffer.h"
#include "core/file.h"
#include "core/io.h"
#include "core/log.h"
#include "core/string.h"
#include "editor/tool.h"
#include "translation/translation.h"

#include <stdlib.h>
#include <string.h>

#define MAX_TEXT_ENTRIES 1000
#define MAX_TEXT_DATA 200000
#define MIN_TEXT_SIZE (28 + MAX_TEXT_ENTRIES * 8)
#define MAX_TEXT_SIZE (MIN_TEXT_SIZE + MAX_TEXT_DATA)

#define MAX_MESSAGE_ENTRIES 400
#define MAX_MESSAGE_DATA 460000
#define MIN_MESSAGE_SIZE 32024
#define MAX_MESSAGE_SIZE (MIN_MESSAGE_SIZE + MAX_MESSAGE_DATA)

#define BUFFER_SIZE 400000

#define FILE_TEXT_ENG "c3.eng"
#define FILE_MM_ENG "c3_mm.eng"
#define FILE_TEXT_RUS "c3.rus"
#define FILE_MM_RUS "c3_mm.rus"
#define FILE_EDITOR_TEXT_ENG "c3_map.eng"
#define FILE_EDITOR_MM_ENG "c3_map_mm.eng"
#define FILE_EDITOR_TEXT_RUS "c3_map.rus"
#define FILE_EDITOR_MM_RUS "c3_map_mm.rus"

static struct {
    struct {
        int32_t offset;
        int32_t in_use;
    } text_entries[MAX_TEXT_ENTRIES];
    uint8_t text_data[MAX_TEXT_DATA];

    lang_message message_entries[MAX_MESSAGE_ENTRIES];
    uint8_t message_data[MAX_MESSAGE_DATA];
} data;

static int file_exists_in_dir(const char *dir, const char *file)
{
    char path[2 * FILE_NAME_MAX];
    snprintf(path, 2 * FILE_NAME_MAX, "%s/%s", dir, file);
    return file_exists(path, NOT_LOCALIZED);
}

int lang_dir_is_valid(const char *dir)
{
    if (file_exists_in_dir(dir, FILE_TEXT_ENG) && file_exists_in_dir(dir, FILE_MM_ENG)) {
        return 1;
    }
    if (file_exists_in_dir(dir, FILE_TEXT_RUS) && file_exists_in_dir(dir, FILE_MM_RUS)) {
        return 1;
    }
    return 0;
}

static void parse_text(buffer *buf)
{
    buffer_skip(buf, 28); // header
    for (int i = 0; i < MAX_TEXT_ENTRIES; i++) {
        data.text_entries[i].offset = buffer_read_i32(buf);
        data.text_entries[i].in_use = buffer_read_i32(buf);
    }
    buffer_read_raw(buf, data.text_data, MAX_TEXT_DATA);
}

static int load_text(const char *filename, int localizable, uint8_t *buf_data)
{
    buffer buf;
    int filesize = io_read_file_into_buffer(filename, localizable, buf_data, BUFFER_SIZE);
    if (filesize < MIN_TEXT_SIZE || filesize > MAX_TEXT_SIZE) {
        return 0;
    }
    buffer_init(&buf, buf_data, filesize);
    parse_text(&buf);
    return 1;
}

static const uint8_t *get_message_text(int32_t offset)
{
    if (!offset) {
        return 0;
    }
    //locale-dependent fixes
    language_type l_type = locale_last_determined_language();
    if (l_type == LANGUAGE_GERMAN && offset == 289) {
        const uint8_t *try_translation = translation_for(TR_FIX_GERMAN_CITY_RETAKEN);
        if (try_translation) {
            return (uint8_t *) try_translation;
        }
    }
    return &data.message_data[offset];
}

static void parse_message(buffer *buf)
{
    buffer_skip(buf, 24); // header
    for (int i = 0; i < MAX_MESSAGE_ENTRIES; i++) {
        lang_message *m = &data.message_entries[i];
        m->type = buffer_read_i16(buf);
        m->message_type = buffer_read_i16(buf);
        buffer_skip(buf, 2);
        m->x = buffer_read_i16(buf);
        m->y = buffer_read_i16(buf);
        m->width_blocks = buffer_read_i16(buf);
        m->height_blocks = buffer_read_i16(buf);
        m->image.id = buffer_read_i16(buf);
        m->image.x = buffer_read_i16(buf);
        m->image.y = buffer_read_i16(buf);
        buffer_skip(buf, 6); // unused image2 id, x, y
        m->title.x = buffer_read_i16(buf);
        m->title.y = buffer_read_i16(buf);
        m->subtitle.x = buffer_read_i16(buf);
        m->subtitle.y = buffer_read_i16(buf);
        buffer_skip(buf, 4);
        m->video.x = buffer_read_i16(buf);
        m->video.y = buffer_read_i16(buf);
        buffer_skip(buf, 14);
        m->urgent = buffer_read_i32(buf);

        m->video.text = get_message_text(buffer_read_i32(buf));
        buffer_skip(buf, 4);
        m->title.text = get_message_text(buffer_read_i32(buf));
        m->subtitle.text = get_message_text(buffer_read_i32(buf));
        m->content.text = get_message_text(buffer_read_i32(buf));
    }
    buffer_read_raw(buf, &data.message_data, MAX_MESSAGE_DATA);
}


static void set_message_parameters(lang_message *m, int title, int text, int urgent, int message_type)
{
    m->type = TYPE_MESSAGE;
    m->message_type = message_type;
    m->x = 0;
    m->y = 0;
    m->width_blocks = 30;
    m->height_blocks = 20;
    m->title.x = 0;
    m->title.y = 0;
    m->urgent = urgent;

    m->title.text = translation_for(title);
    m->content.text = translation_for(text);
}


void load_augustus_messages(void)
{
    int i = 321;
    while (i < MAX_MESSAGE_ENTRIES) {
        if (!data.message_entries[i].content.text) {
            break;
        }
        i++;
    }

    if (i >= MAX_MESSAGE_ENTRIES) {
        log_error("Message entry max exceeded", "", 0);
        return;
    }

    // soldiers starving
    lang_message *m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MESS_HALL_NEEDS_FOOD, TR_CITY_MESSAGE_TEXT_MESS_HALL_NEEDS_FOOD, 1,
        MESSAGE_TYPE_GENERAL);
    m->video.text = (uint8_t *) "smk/god_mars.smk";
    i += 1;

    // soldiers starving, no mess hall
    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MESS_HALL_NEEDS_FOOD, TR_CITY_MESSAGE_TEXT_MESS_HALL_MISSING, 1,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    // monument completed
    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_GRAND_TEMPLE_COMPLETE, TR_CITY_MESSAGE_TEXT_GRAND_TEMPLE_COMPLETE, 0,
        MESSAGE_TYPE_BUILDING_COMPLETION);
    i += 1;

    // replacement Mercury blessing
    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MERCURY_BLESSING, TR_CITY_MESSAGE_TEXT_MERCURY_BLESSING, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    // auto festivals
    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PANTHEON_FESTIVAL, TR_CITY_MESSAGE_TEXT_PANTHEON_FESTIVAL_CERES, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PANTHEON_FESTIVAL, TR_CITY_MESSAGE_TEXT_PANTHEON_FESTIVAL_NEPTUNE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PANTHEON_FESTIVAL, TR_CITY_MESSAGE_TEXT_PANTHEON_FESTIVAL_MERCURY, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PANTHEON_FESTIVAL, TR_CITY_MESSAGE_TEXT_PANTHEON_FESTIVAL_MARS, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PANTHEON_FESTIVAL, TR_CITY_MESSAGE_TEXT_PANTHEON_FESTIVAL_VENUS, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MONUMENT_COMPLETE, TR_CITY_MESSAGE_TEXT_PANTHEON_COMPLETE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MONUMENT_COMPLETE, TR_CITY_MESSAGE_TEXT_LIGHTHOUSE_COMPLETE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_NEPTUNE_BLESSING, TR_CITY_MESSAGE_TEXT_NEPTUNE_BLESSING, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_VENUS_BLESSING, TR_CITY_MESSAGE_TEXT_VENUS_BLESSING, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MONUMENT_COMPLETE, TR_CITY_MESSAGE_TEXT_COLOSSEUM_COMPLETE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MONUMENT_COMPLETE, TR_CITY_MESSAGE_TEXT_HIPPODROME_COMPLETE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_COLOSSEUM_WORKING, TR_CITY_MESSAGE_TEXT_COLOSSEUM_WORKING, 1,
        MESSAGE_TYPE_GENERAL);
    m->video.text = (uint8_t *) "smk/1ST_GLAD.smk";
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_HIPPODROME_WORKING, TR_CITY_MESSAGE_TEXT_HIPPODROME_WORKING, 1,
        MESSAGE_TYPE_GENERAL);
    m->video.text = (uint8_t *) "smk/1st_Chariot.smk";
    i += 1;

    for (int j = 0; j < 12; ++j) {
        m = &data.message_entries[i];
        set_message_parameters(m, TR_CITY_MESSAGE_TITLE_GREAT_GAMES, TR_CITY_MESSAGE_TEXT_NAVAL_GAMES_PLANNING + j, 1,
            MESSAGE_TYPE_GENERAL);
        i += 1;
    }

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_LOOTING, TR_CITY_MESSAGE_TEXT_LOOTING, 1, MESSAGE_TYPE_DISASTER);
    i += 1;

    for (int j = 0; j < 3; ++j) {
        m = &data.message_entries[i];
        set_message_parameters(m, TR_CITY_MESSAGE_TITLE_GREAT_GAMES, TR_CITY_MESSAGE_TEXT_IMPERIAL_GAMES_PLANNING + j, 1,
            MESSAGE_TYPE_GENERAL);
        i += 1;
    }

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_SICKNESS, TR_CITY_MESSAGE_TEXT_SICKNESS, 1, MESSAGE_TYPE_DISASTER);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_EMPERORS_WRATH, TR_CITY_MESSAGE_TEXT_EMPERORS_WRATH, 1, MESSAGE_TYPE_GENERAL);
    m->video.text = (uint8_t *) "smk/Emp_send_army.smk";
    m->urgent = 1;
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MARS_MINOR_CURSE_PREVENTED, TR_CITY_MESSAGE_TEXT_MARS_MINOR_CURSE_PREVENTED, 1, MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_ENEMIES_LEAVING, TR_CITY_MESSAGE_TEXT_ENEMIES_LEAVING, 1, MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    m->urgent = 1;
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_ROAD_TO_ROME_WARNING, TR_CITY_MESSAGE_TEXT_ROAD_TO_ROME_WARNING, 1, MESSAGE_TYPE_GENERAL);
    i += 1;

    // Custom message placeholder (MESSAGE_CUSTOM_MESSAGE = 160). Actual displayed text is determined by the contents of the custom message being displayed.
    m = &data.message_entries[i];
    set_message_parameters(m, TR_EDITOR_CUSTOM_MESSAGES_TITLE, TR_EDITOR_CUSTOM_MESSAGES_TITLE, 0, MESSAGE_TYPE_CUSTOM);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_TRADE_ROUTE_PRICE_CHANGE, TR_CITY_MESSAGE_TEXT_TRADE_ROUTE_PRICE_CHANGE, 0, MESSAGE_TYPE_ROUTE_PRICE_CHANGE);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MONUMENT_COMPLETE, TR_CITY_MESSAGE_TEXT_CARAVANSERAI_COMPLETE, 0,
        MESSAGE_TYPE_GENERAL);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_GOVERNOR_RANK_CHANGE, 0, 0, MESSAGE_TYPE_RANK_CHANGE);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_TRIUMPHAL_ARCH_COMPLETE,
        TR_CITY_MESSAGE_TEXT_TRIUMPHAL_ARCH_COMPLETE, 0, MESSAGE_TYPE_BUILDING_COMPLETION);
    i += 1;

    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_MINE_COLLAPSED,
        TR_CITY_MESSAGE_TEXT_MINE_COLLAPSED, 0, MESSAGE_TYPE_DISASTER);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_PIT_COLLAPSED,
        TR_CITY_MESSAGE_TEXT_PIT_COLLAPSED, 0, MESSAGE_TYPE_DISASTER);
    i += 1;

    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_QUARRY_COLLAPSED,
        TR_CITY_MESSAGE_TEXT_QUARRY_COLLAPSED, 0, MESSAGE_TYPE_DISASTER);
    i += 1;
  
    m = &data.message_entries[i];
    set_message_parameters(m, TR_CITY_MESSAGE_TITLE_NEW_DECISION,
        TR_CITY_MESSAGE_TEXT_NEW_DECISION, 0, MESSAGE_TYPE_IMPERIAL_DECISION);
    m->video.text = (uint8_t *) "smk/Urgent_message2.smk";
    i += 1;

    // Imperium: MESSAGE_IMPERIUM_PROVINCE_DELIVERY = 169
    m = &data.message_entries[i];
    set_message_parameters(m, TR_IMPERIUM_MESSAGE_TITLE_PROVINCE_DELIVERY,
        TR_IMPERIUM_MESSAGE_TEXT_PROVINCE_DELIVERY, 0, MESSAGE_TYPE_GENERAL);
    i += 1;

    // Imperium: MESSAGE_IMPERIUM_PROVINCE_CRISIS = 170
    m = &data.message_entries[i];
    set_message_parameters(m, TR_IMPERIUM_MESSAGE_TITLE_PROVINCE_CRISIS,
        TR_IMPERIUM_MESSAGE_TEXT_PROVINCE_CRISIS, 1, MESSAGE_TYPE_GENERAL);
    i += 1;

    // Imperium: MESSAGE_IMPERIUM_PROVINCE_SAVED = 171
    m = &data.message_entries[i];
    set_message_parameters(m, TR_IMPERIUM_MESSAGE_TITLE_PROVINCE_SAVED,
        TR_IMPERIUM_MESSAGE_TEXT_PROVINCE_SAVED, 0, MESSAGE_TYPE_GENERAL);
    i += 1;

    // Imperium: MESSAGE_IMPERIUM_PROVINCE_PLUNDERED = 172
    m = &data.message_entries[i];
    set_message_parameters(m, TR_IMPERIUM_MESSAGE_TITLE_PROVINCE_PLUNDERED,
        TR_IMPERIUM_MESSAGE_TEXT_PROVINCE_PLUNDERED, 1, MESSAGE_TYPE_GENERAL);
    i += 1;

    // Imperium: MESSAGE_IMPERIUM_SIEGE_ENGINES = 173
    m = &data.message_entries[i];
    set_message_parameters(m, TR_IMPERIUM_MESSAGE_TITLE_SIEGE_ENGINES,
        TR_IMPERIUM_MESSAGE_TEXT_SIEGE_ENGINES, 1, MESSAGE_TYPE_GENERAL);
    i += 1;
  
}


static int load_message(const char *filename, int localizable, uint8_t *data_buffer)
{
    buffer buf;
    int filesize = io_read_file_into_buffer(filename, localizable, data_buffer, BUFFER_SIZE);
    if (filesize < MIN_MESSAGE_SIZE || filesize > MAX_MESSAGE_SIZE) {
        return 0;
    }
    buffer_init(&buf, data_buffer, filesize);
    parse_message(&buf);
    return 1;
}

static int load_files(const char *text_filename, const char *message_filename, int localizable)
{
    uint8_t *buf = (uint8_t *) malloc(BUFFER_SIZE);
    if (!buf) {
        return 0;
    }
    int success = load_text(text_filename, localizable, buf) && load_message(message_filename, localizable, buf);
    free(buf);
    return success;
}

int lang_load(int is_editor)
{
    if (is_editor) {
        return
            load_files(FILE_EDITOR_TEXT_RUS, FILE_EDITOR_MM_RUS, MAY_BE_LOCALIZED) ||
            load_files(FILE_EDITOR_TEXT_ENG, FILE_EDITOR_MM_ENG, MAY_BE_LOCALIZED);
    }
    // Prefer language files from localized dir, fall back to main dir
    return
        load_files(FILE_TEXT_ENG, FILE_MM_ENG, MUST_BE_LOCALIZED) ||
        load_files(FILE_TEXT_RUS, FILE_MM_RUS, MUST_BE_LOCALIZED) ||
        load_files(FILE_TEXT_ENG, FILE_MM_ENG, NOT_LOCALIZED) ||
        load_files(FILE_TEXT_RUS, FILE_MM_RUS, NOT_LOCALIZED);
}

const uint8_t *lang_get_string(int group, int index)
{
    //locale-dependent fixes
    language_type l_type = locale_last_determined_language();
    if (l_type == LANGUAGE_KOREAN && group == 28 && index == 46) {
        const uint8_t *try_translation = translation_for(TR_FIX_KOREAN_BUILDING_DOCTORS_CLINIC);
        if (try_translation) {
            return try_translation;
        }
    }
    //Custom translations
    if (group == CUSTOM_TRANSLATION) {
        return translation_for(index);
    }
    //Augustus overrrides of original strings
    if (group == 92 && !index) {
        return translation_for(TR_BUILDING_SMALL_TEMPLE_CERES_NAME);
    }
    if (group == 93 && !index) {
        return translation_for(TR_BUILDING_SMALL_TEMPLE_NEPTUNE_NAME);
    }
    if (group == 94 && !index) {
        return translation_for(TR_BUILDING_SMALL_TEMPLE_MERCURY_NAME);
    }
    if (group == 95 && !index) {
        return translation_for(TR_BUILDING_SMALL_TEMPLE_MARS_NAME);
    }
    if (group == 96 && !index) {
        return translation_for(TR_BUILDING_SMALL_TEMPLE_VENUS_NAME);
    }

    if (group == 130) {
        switch (index) {
            case 641:
                return translation_for(TR_PHRASE_FIGURE_MISSIONARY_EXACT_4);
            default:
                break;
        }
    }

    if (group == 67 && index == 48) {
        return translation_for(TR_EDITOR_ALLOWED_BUILDINGS_MONUMENTS);
    }

    // Building strings
    if (group == 28 || group == 41) {
        switch (index) {
            case BUILDING_ROADBLOCK:
                return translation_for(TR_BUILDING_ROADBLOCK);
            case BUILDING_WORKCAMP:
                return translation_for(TR_BUILDING_WORK_CAMP);
            case BUILDING_GRAND_TEMPLE_CERES:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_CERES);
            case BUILDING_GRAND_TEMPLE_NEPTUNE:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_NEPTUNE);
            case BUILDING_GRAND_TEMPLE_MERCURY:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_MERCURY);
            case BUILDING_GRAND_TEMPLE_MARS:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_MARS);
            case BUILDING_GRAND_TEMPLE_VENUS:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_VENUS);
            case BUILDING_PANTHEON:
                return translation_for(TR_BUILDING_PANTHEON);
            case BUILDING_MENU_GRAND_TEMPLES:
                return translation_for(TR_BUILDING_GRAND_TEMPLE_MENU);
            case BUILDING_ARCHITECT_GUILD:
                return translation_for(TR_BUILDING_ARCHITECT_GUILD);
            case BUILDING_MESS_HALL:
                return translation_for(TR_BUILDING_MESS_HALL);
            case BUILDING_MENU_TREES:
                return translation_for(TR_BUILDING_MENU_TREES);
            case BUILDING_MENU_PATHS:
                return translation_for(TR_BUILDING_MENU_PATHS);
            case BUILDING_MENU_PARKS:
                return translation_for(TR_BUILDING_MENU_PARKS);
            case BUILDING_SMALL_POND:
                return translation_for(TR_BUILDING_SMALL_POND);
            case BUILDING_LARGE_POND:
                return translation_for(TR_BUILDING_LARGE_POND);
            case BUILDING_PINE_TREE:
                return translation_for(TR_BUILDING_PINE_TREE);
            case BUILDING_FIR_TREE:
                return translation_for(TR_BUILDING_FIR_TREE);
            case BUILDING_OAK_TREE:
                return translation_for(TR_BUILDING_OAK_TREE);
            case BUILDING_ELM_TREE:
                return translation_for(TR_BUILDING_ELM_TREE);
            case BUILDING_FIG_TREE:
                return translation_for(TR_BUILDING_FIG_TREE);
            case BUILDING_PLUM_TREE:
                return translation_for(TR_BUILDING_PLUM_TREE);
            case BUILDING_PALM_TREE:
                return translation_for(TR_BUILDING_PALM_TREE);
            case BUILDING_DATE_TREE:
                return translation_for(TR_BUILDING_DATE_TREE);
            case BUILDING_WILLOW_TREE:
                return translation_for(TR_BUILDING_WILLOW_TREE);
            case BUILDING_PINE_PATH:
                return translation_for(TR_BUILDING_PINE_PATH);
            case BUILDING_FIR_PATH:
                return translation_for(TR_BUILDING_FIR_PATH);
            case BUILDING_OAK_PATH:
                return translation_for(TR_BUILDING_OAK_PATH);
            case BUILDING_ELM_PATH:
                return translation_for(TR_BUILDING_ELM_PATH);
            case BUILDING_FIG_PATH:
                return translation_for(TR_BUILDING_FIG_PATH);
            case BUILDING_PLUM_PATH:
                return translation_for(TR_BUILDING_PLUM_PATH);
            case BUILDING_PALM_PATH:
                return translation_for(TR_BUILDING_PALM_PATH);
            case BUILDING_DATE_PATH:
                return translation_for(TR_BUILDING_DATE_PATH);
            case BUILDING_PAVILION_BLUE:
                return translation_for(TR_BUILDING_BLUE_PAVILION);
            case BUILDING_PAVILION_RED:
                return translation_for(TR_BUILDING_RED_PAVILION);
            case BUILDING_PAVILION_ORANGE:
                return translation_for(TR_BUILDING_ORANGE_PAVILION);
            case BUILDING_PAVILION_YELLOW:
                return translation_for(TR_BUILDING_YELLOW_PAVILION);
            case BUILDING_PAVILION_GREEN:
                return translation_for(TR_BUILDING_GREEN_PAVILION);
            case BUILDING_GODDESS_STATUE:
                return translation_for(TR_BUILDING_SMALL_STATUE_ALT);
            case BUILDING_SENATOR_STATUE:
                return translation_for(TR_BUILDING_SMALL_STATUE_ALT_B);
            case BUILDING_OBELISK:
                return translation_for(TR_BUILDING_OBELISK);
            case BUILDING_LIGHTHOUSE:
                return translation_for(TR_BUILDING_LIGHTHOUSE);
            case BUILDING_MENU_GOV_RES:
                return translation_for(TR_BUILDING_MENU_GOV_RES);
            case BUILDING_MENU_STATUES:
                return translation_for(TR_BUILDING_MENU_STATUES);
            case BUILDING_TAVERN:
                return translation_for(TR_BUILDING_TAVERN);
            case BUILDING_GRAND_GARDEN:
                return translation_for(TR_BUILDING_GRAND_GARDEN);
            case BUILDING_ARENA:
                return translation_for(TR_BUILDING_ARENA);
            case BUILDING_HORSE_STATUE:
                return translation_for(TR_BUILDING_HORSE_STATUE);
            case BUILDING_DOLPHIN_FOUNTAIN:
                return translation_for(TR_BUILDING_DOLPHIN_FOUNTAIN);
            case BUILDING_HEDGE_DARK:
                return translation_for(TR_BUILDING_HEDGE_DARK);
            case BUILDING_HEDGE_LIGHT:
                return translation_for(TR_BUILDING_HEDGE_LIGHT);
            case BUILDING_LOOPED_GARDEN_WALL:
                return translation_for(TR_BUILDING_GARDEN_WALL);
            case BUILDING_LEGION_STATUE:
                return translation_for(TR_BUILDING_LEGION_STATUE);
            case BUILDING_DECORATIVE_COLUMN:
                return translation_for(TR_BUILDING_DECORATIVE_COLUMN);
            case BUILDING_COLONNADE:
                return translation_for(TR_BUILDING_COLONNADE);
            case BUILDING_GARDEN_PATH:
                return translation_for(TR_BUILDING_GARDEN_PATH);
            case BUILDING_LARARIUM:
                return translation_for(TR_BUILDING_LARARIUM);
            case BUILDING_NYMPHAEUM:
                return translation_for(TR_BUILDING_NYMPHAEUM);
            case BUILDING_WATCHTOWER:
                return translation_for(TR_BUILDING_WATCHTOWER);
            case BUILDING_SMALL_MAUSOLEUM:
                return translation_for(TR_BUILDING_SMALL_MAUSOLEUM);
            case BUILDING_LARGE_MAUSOLEUM:
                return translation_for(TR_BUILDING_LARGE_MAUSOLEUM);
            case BUILDING_CARAVANSERAI:
                return translation_for(TR_BUILDING_CARAVANSERAI);
            case BUILDING_ROOFED_GARDEN_WALL:
                return translation_for(TR_BUILDING_ROOFED_GARDEN_WALL);
            case BUILDING_ROOFED_GARDEN_WALL_GATE:
                return translation_for(TR_BUILDING_GARDEN_WALL_GATE);
            case BUILDING_PALISADE:
                return translation_for(TR_BUILDING_PALISADE);
            case BUILDING_GLADIATOR_STATUE:
                return translation_for(TR_BUILDING_GLADIATOR_STATUE);
            case BUILDING_HIGHWAY:
                return translation_for(TR_BUILDING_HIGHWAY);
            case BUILDING_GOLD_MINE:
                return translation_for(TR_BUILDING_GOLD_MINE);
            case BUILDING_CITY_MINT:
                return translation_for(TR_BUILDING_CITY_MINT);
            case BUILDING_DEPOT:
                return translation_for(TR_BUILDING_DEPOT);
            case BUILDING_STONE_QUARRY:
                return translation_for(TR_BUILDING_STONE_QUARRY);
            case BUILDING_SAND_PIT:
                return translation_for(TR_BUILDING_SAND_PIT);
            case BUILDING_BRICKWORKS:
                return translation_for(TR_BUILDING_BRICKWORKS);
            case BUILDING_CONCRETE_MAKER:
                return translation_for(TR_BUILDING_CONCRETE_MAKER);
            case BUILDING_LOOPED_GARDEN_GATE:
                return translation_for(TR_BUILDING_LOOPED_GARDEN_WALL_GATE);
            case BUILDING_PANELLED_GARDEN_WALL:
                return translation_for(TR_BUILDING_PANELLED_GARDEN_WALL);
            case BUILDING_PANELLED_GARDEN_GATE:
                return translation_for(TR_BUILDING_PANELLED_GARDEN_WALL_GATE);
            case BUILDING_SHRINE_CERES:
                return translation_for(TR_BUILDING_SHRINE_CERES);
            case BUILDING_SHRINE_MARS:
                return translation_for(TR_BUILDING_SHRINE_MARS);
            case BUILDING_SHRINE_MERCURY:
                return translation_for(TR_BUILDING_SHRINE_MERCURY);
            case BUILDING_SHRINE_NEPTUNE:
                return translation_for(TR_BUILDING_SHRINE_NEPTUNE);
            case BUILDING_SHRINE_VENUS:
                return translation_for(TR_BUILDING_SHRINE_VENUS);
            case BUILDING_MENU_SHRINES:
                return translation_for(TR_BUILDING_MENU_SHRINES);
            case BUILDING_MENU_GARDENS:
                if (group == 28) {
                    index = BUILDING_GARDENS;
                }
                break;
            case BUILDING_GARDENS:
                if (group == 28) {
                    return translation_for(TR_BUILDING_FORMAL_GARDENS);
                }
                break;
            case BUILDING_OVERGROWN_GARDENS:
                return translation_for(TR_BUILDING_OVERGROWN_GARDENS);
            case BUILDING_FORT_AUXILIA_INFANTRY:
                return translation_for(TR_BUILDING_FORT_AUXILIA_INFANTRY);
            case BUILDING_ARMOURY:
                return translation_for(TR_BUILDING_ARMOURY);
            case BUILDING_MENU_FORT:
                return translation_for(TR_BUILDING_FORT_MENU);
            case BUILDING_FORT_ARCHERS:
                return translation_for(TR_BUILDING_FORT_ARCHERS);
            case BUILDING_FORT_LEGIONARIES:
                return translation_for(TR_BUILDING_FORT_LEGIONARIES);
            case BUILDING_FORT_MOUNTED:
                return translation_for(TR_BUILDING_FORT_MOUNTED);
            case BUILDING_FORT_JAVELIN:
                return translation_for(TR_BUILDING_FORT_JAVELIN);
            case BUILDING_HEDGE_GATE_DARK:
                return translation_for(TR_BUILDING_HEDGE_DARK);
            case BUILDING_HEDGE_GATE_LIGHT:
                return translation_for(TR_BUILDING_HEDGE_LIGHT);
            case BUILDING_PALISADE_GATE:
                return translation_for(TR_BUILDING_PALISADE_GATE);
            case BUILDING_LATRINES:
                return translation_for(TR_BUILDING_LATRINES);
            case BUILDING_NATIVE_HUT_ALT:
                return translation_for(TR_BUILDING_NATIVE_HUT_ALT);
            case BUILDING_NATIVE_DECORATION:
                return translation_for(TR_BUILDING_NATIVE_DECORATION);
            case BUILDING_NATIVE_MONUMENT:
                return translation_for(TR_BUILDING_NATIVE_MONUMENT);
            case BUILDING_NATIVE_WATCHTOWER:
                return translation_for(TR_BUILDING_NATIVE_WATCHTOWER);
            case BUILDING_REPAIR_LAND:
                return translation_for(TR_BUILDING_LAND_REPAIR);
            case BUILDING_CLEAR_LAND:
                return translation_for(TR_BUILDING_LAND_CLEAR);
            case BUILDING_HIGHWAY_STATION:
                return translation_for(TR_BUILDING_HIGHWAY_STATION);
            case BUILDING_NATIVE_WELL:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_WELL);
            case BUILDING_NATIVE_LARGE_HUT_ALT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT);
            case BUILDING_NATIVE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT_2);
            case BUILDING_NATIVE_LARGE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT_2);
            case BUILDING_NATIVE_PALISADE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_PALISADE);
            default:
                break;
        }
    }

    if (group == 48) {
        switch (index) {
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_DECORATION:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_DECORATION);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_MONUMENT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_MONUMENT);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_WATCHTOWER:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_WATCHTOWER);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_WELL:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_WELL);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT_2);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT_2);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_PALISADE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_PALISADE);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELDS:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELDS);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_WHEAT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_WHEAT);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_VEGETABLES:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_VEGETABLES);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_FRUIT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_FRUIT);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_OLIVE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_OLIVE);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_VINES:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_VINES);
            case TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_PIG:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_FIELD_PIG);
            case TR_EDITOR_BRIDGES:
                return translation_for(TR_EDITOR_BRIDGES);
            case TR_EDITOR_SCENARIO_BUILDING_LOW_BRIDGE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_LOW_BRIDGE);
            case TR_EDITOR_SCENARIO_BUILDING_SHIP_BRIDGE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_SHIP_BRIDGE);
            case TR_EDITOR_TOOL_EARTHQUAKE_POINT:
                return translation_for(TR_EDITOR_TOOL_EARTHQUAKE_POINT);
            case TR_EDITOR_TOOL_EARTHQUAKE_CUSTOM:
                return translation_for(TR_EDITOR_TOOL_EARTHQUAKE_CUSTOM);
            case TR_EDITOR_TOOL_EARTHQUAKE_REMOVE:
                return translation_for(TR_EDITOR_TOOL_EARTHQUAKE_REMOVE);
            case TR_EDITOR_RUBBLE:
                return translation_for(TR_EDITOR_RUBBLE);
            case TR_EDITOR_TOOL_OUTSKIRTS:
                return translation_for(TR_EDITOR_TOOL_OUTSKIRTS);
            case TR_EDITOR_TOOL_OUTSKIRTS_REMOVE:
                return translation_for(TR_EDITOR_TOOL_OUTSKIRTS_REMOVE);
            case TR_EDITOR_TOOL_WATER:
                return translation_for(TR_EDITOR_TOOL_WATER);
            case TR_EDITOR_TOOL_SHALLOW:
                return translation_for(TR_EDITOR_TOOL_SHALLOW);
            case TR_EDITOR_TOOL_MARSHLAND:
                return translation_for(TR_EDITOR_TOOL_MARSHLAND);
            case TR_EDITOR_TOOL_LAND:
                return translation_for(TR_EDITOR_TOOL_LAND);
            case TR_EDITOR_TOOL_BEACH:
                return translation_for(TR_EDITOR_TOOL_BEACH);
            default:
                break;
        }
    }

    if (group == 49) {
        switch (index) {
            case TOOL_NATIVE_HUT_ALT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT);
            case TOOL_NATIVE_DECORATION:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_DECORATION);
            case TOOL_NATIVE_MONUMENT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_MONUMENT);
            case TOOL_NATIVE_WATCHTOWER:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_WATCHTOWER);
            case TOOL_NATIVE_WELL:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_WELL);
            case TOOL_NATIVE_LARGE_HUT_ALT:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT);
            case TOOL_NATIVE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_HUT_ALT_2);
            case TOOL_NATIVE_LARGE_HUT_ALT_2:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_LARGE_HUT_ALT_2);
            case TOOL_NATIVE_PALISADE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_NATIVE_PALISADE);
            case TOOL_LOW_BRIDGE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_LOW_BRIDGE);
            case TOOL_SHIP_BRIDGE:
                return translation_for(TR_EDITOR_SCENARIO_BUILDING_SHIP_BRIDGE);
            case TOOL_EARTHQUAKE_CUSTOM:
                return translation_for(TR_EDITOR_TOOL_EARTHQUAKE_CUSTOM);
            case TOOL_EARTHQUAKE_CUSTOM_REMOVE:
                return translation_for(TR_EDITOR_TOOL_EARTHQUAKE_REMOVE);
            case TOOL_NATIVE_RUINS:
                return translation_for(TR_EDITOR_RUBBLE);
            case TOOL_OUTSKIRTS:
                return translation_for(TR_EDITOR_TOOL_OUTSKIRTS);
            case TOOL_OUTSKIRTS_REMOVE:
                return translation_for(TR_EDITOR_TOOL_OUTSKIRTS_REMOVE);
            case TOOL_SELECT_LAND:
                return translation_for(TR_EDITOR_SELECT_LAND);
            case TOOL_SELECT_OFFSET:
                return translation_for(TR_EDITOR_SELECT_OFFSET);
            case TOOL_NATIVE_FIELD: // fix og spelling mistake "native feild"
                return lang_get_string(48, 22);
            case TOOL_WATER:
                return translation_for(TR_EDITOR_TOOL_WATER);
            case TOOL_SHALLOW:
                return translation_for(TR_EDITOR_TOOL_SHALLOW);
            case TOOL_MARSHLAND:
                return translation_for(TR_EDITOR_TOOL_MARSHLAND);
            case TOOL_BEACH:
                return translation_for(TR_EDITOR_TOOL_BEACH);
            default:
                break;
        }
    }

    const uint8_t *str = &data.text_data[data.text_entries[group].offset];
    uint8_t prev = 0;
    while (index > 0) {
        if (!*str && (prev >= ' ' || prev == 0)) {
            --index;
        }
        prev = *str;
        ++str;
    }
    while (*str < ' ') { // skip non-printables
        ++str;
    }



    return str;
}

const uint8_t *lang_get_building_type_string(int type)
{
    if (building_is_house(type) || type == BUILDING_NATIVE_MEETING ||
        type == BUILDING_NATIVE_HUT || type == BUILDING_NATIVE_HUT_ALT ||
        type == BUILDING_NATIVE_CROPS) {
        return lang_get_string(41, type);
    } else {
        return lang_get_string(28, type);
    }
}

const lang_message *lang_get_message(int id)
{
    return &data.message_entries[id];
}
