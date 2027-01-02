#include <stdbool.h>
#include <stdint.h>

typedef uint32_t Word;
typedef Word (*Call)(Word, Word, Word, Word);
typedef struct { uint16_t major, minor, patch; char name[64]; } PluginInitParam;
typedef struct { void *target, *detour, *original, *context; void **cell; bool has_context; } Hook;
extern Word forge_mem_getMainTextAddr(void);
extern Hook forge_hook_create(void *, void *, void **);
extern void forge_log(int, const char *, ...);
/* 2.0.225: formal builds compile the mod's own diagnostic logging out.
 * Use `build_lance.py --logs` (-DLANCE_VERBOSE_LOGS=1) when a change needs
 * field logs; the default is the quiet formal build.  The constant-false
 * branch keeps all argument variables "used" for -Werror while -O2 removes
 * the dead calls and their string literals from the NRO. */
#ifndef LANCE_VERBOSE_LOGS
#define LANCE_VERBOSE_LOGS 0
#endif
#if !LANCE_VERBOSE_LOGS
#define forge_log(...) do { if (LANCE_VERBOSE_LOGS) forge_log(__VA_ARGS__); } while (0)
#endif
extern bool forge_fs_mountSaveData(void);
extern void forge_fs_unmountSaveData(void);
extern void *fopen(const char *, const char *);
extern Word fread(void *, Word, Word, void *);
extern Word fwrite(const void *, Word, Word, void *);
extern int fclose(void *);

#define EXPORT __attribute__((visibility("default")))
#define FIELD(type, object, offset) (*(type *)(uintptr_t)((object) + (offset)))

enum {
    PLAYER_MANAGER = 0x1885b58, LOCAL_ACTOR = 0x2772c4, PLAYER_RECORD = 0x275a30,
    CHARACTER_MANAGER = 0x188c76c, CHARACTER_INDEX = 64, CHARACTERS = 3,
    EQUIP_RECORD = 0x13c4, WEAPON_KIND = 1236, NATIVE_STYLE = 1241, LANCE = 3,
    LANCE_VTABLE = 0x174b4f0, LMT_VTABLE = 0x1792f98, LANCE_BANK = 5,
    MOTION_BANK = 0xf04 + 4 * LANCE_BANK, MOTION_DATA = 0x64,
    RESOURCE_MANAGER = 0x2126a64, ARC_TYPE = 0x2124df0,
    SET_MOTION_BANK = 0x957400, RETAIN_RESOURCE = 0x887648, RELEASE_RESOURCE = 0x887660,
    MENU_PAD = 0x188c670, PRESSED = 0x6bfc, ACCEPT = 0x2000,
    STYLE_ROW = 6, STYLE_NODE = 0x4e, GUILD_NODE = 7,
    MENU_UP = 0x10, MENU_DOWN = 0x40, MENU_L = 0x100, MENU_R = 0x200,
    MENU_X = 0x1000, MENU_A = 0x2000, MENU_B = 0x4000,
};

static Word base, style_box, archive, preview, bound_actor, held_stock;
static bool attempted, installed, archive_failed, choose_preview, settings_loaded, committing_style;
static bool settings_open;
static bool settings_picker;
static uint8_t settings_book;
static uint8_t settings_pick_row;
static Word settings_detail_visible;
static uint8_t selected;
static Call native_open, native_tick, native_describe, native_status_large, native_status_small;
static const char name[] = "曙光风格";
static const char help[] = "长枪专用。曙光地面连段。按 A 设置红蓝书，ZL+X+A 疾替切书。";
static const char settings_path[] = "savedata:/rise_lance_preview.bin";
static const char options_path[] = "savedata:/rise_lance_options.bin";
static bool book_precise_guard[2] = {true, true};
static bool book_shield_charge[2] = {true, true};
static bool book_shield_tackle[2] = {true, true};
static uint8_t active_book;
static bool options_loaded, options_dirty;

static Word call(Word offset, Word a, Word b, Word c, Word d)
{
    return ((Call)(uintptr_t)(base + offset))(a, b, c, d);
}

static Word local_record(void)
{
    Word manager = FIELD(Word, base, PLAYER_MANAGER);
    return manager ? call(PLAYER_RECORD, manager, 0, 0, 0) : 0;
}

static bool is_lance(Word record)
{
    return record && FIELD(uint8_t, record, WEAPON_KIND) == LANCE;
}

static void load_setting(void)
{
    if (settings_loaded || !forge_fs_mountSaveData()) return;
    void *file = fopen(settings_path, "rb");
    if (file) {
        uint8_t value = 0;
        if (fread(&value, 1, 1, file) == 1) selected = value & 7u;
        fclose(file);
    }
    forge_fs_unmountSaveData();
    settings_loaded = true;
}

static void load_options(void)
{
    if (options_loaded || !forge_fs_mountSaveData()) return;
    void *file = fopen(options_path, "rb");
    if (file) {
        uint8_t value = 0;
        if (fread(&value, 1, 1, file) == 1) {
            book_precise_guard[0] = (value & 1u) != 0;
            book_shield_charge[0] = (value & 2u) != 0;
            book_shield_tackle[0] = (value & 4u) != 0;
            book_precise_guard[1] = (value & 8u) != 0;
            book_shield_charge[1] = (value & 16u) != 0;
            book_shield_tackle[1] = (value & 32u) != 0;
            active_book = (value >> 6) & 1u;
        }
        fclose(file);
    }
    forge_fs_unmountSaveData();
    options_loaded = true;
}

static void save_options(void)
{
    uint8_t value = (uint8_t)((book_precise_guard[0] ? 1u : 0u) |
        (book_shield_charge[0] ? 2u : 0u) | (book_shield_tackle[0] ? 4u : 0u) |
        (book_precise_guard[1] ? 8u : 0u) | (book_shield_charge[1] ? 16u : 0u) |
        (book_shield_tackle[1] ? 32u : 0u) | (active_book ? 64u : 0u));
    bool saved = false;
    if (forge_fs_mountSaveData()) {
        void *file = fopen(options_path, "wb");
        if (file) {
            unsigned count = fwrite(&value, 1, 1, file);
            saved = !fclose(file) && count == 1;
        }
        forge_fs_unmountSaveData();
    }
    options_loaded = true;
    options_dirty = false;
    if (!saved) forge_log(2, "[rise-lance] control options could only be kept for this session");
}

static unsigned character_mask(void)
{
    Word manager = FIELD(Word, base, CHARACTER_MANAGER);
    unsigned slot = manager ? FIELD(Word, manager, CHARACTER_INDEX) : CHARACTERS;
    return slot < CHARACTERS ? 1u << slot : 0;
}

static bool preview_selected(void)
{
    load_setting();
    return (selected & character_mask()) != 0;
}

static void select_style(bool enable)
{
    unsigned mask = character_mask();
    if (!mask) return;
    load_setting();
    uint8_t next = (uint8_t)(enable ? selected | mask : selected & ~mask);
    if (next == selected) return;
    selected = next;
    settings_loaded = true;
    bool saved = false;
    if (forge_fs_mountSaveData()) {
        void *file = fopen(settings_path, "wb");
        if (file) {
            unsigned count = fwrite(&selected, 1, 1, file);
            saved = !fclose(file) && count == 1;
        }
        forge_fs_unmountSaveData();
    }
    if (!saved) forge_log(2, "[rise-lance] style change could only be kept for this session");
}

static void set_text(Word ui, Word node, Word part, const char *text)
{
    call(0x56ea08, ui, node, part, (Word)(uintptr_t)text);
}

static void label_current(Word menu)
{
    bool active = !FIELD(Word, menu, 104) && preview_selected();
    call(0x56e530, menu, STYLE_NODE, 1, active);
    if (!active) return;
    call(0x56e530, menu, GUILD_NODE, 1, 0);
    set_text(menu, 0x55, 1, name);
}

static void refresh_list(Word box, bool restore)
{
    Word menu = FIELD(Word, box, 4);
    Word list = FIELD(Word, menu, 88);
    Word cursor = box + 12;
    uint8_t row = FIELD(uint8_t, cursor, 13);
    call(0x54edec, cursor, STYLE_ROW + 1, 1, 0);
    if (restore && !FIELD(Word, menu, 104) && preview_selected()) row = STYLE_ROW;
    FIELD(uint8_t, cursor, 13) = row;
    call(0x5c5500, list, STYLE_ROW + 1, 0, 0);
    set_text(menu, STYLE_NODE, 2, name);
    label_current(menu);
    call(0x548e24, box, 0, 0, 0);
}

/* 2.0.238: one entry point for the whole active book (guard mode, tackle mode,
 * charge mode, both hunter arts and their native slots), used after a cart,
 * actor rebind, native record rewrite or book switch. */
static void sync_book_profile(Word actor, const char *reason, bool reset_runtime);

#include "arts.inc"

static const char *settings_heading(unsigned book)
{
    return book ? "蓝书替换技" : "红书替换技";
}

static const Word settings_nodes[6] = {7, 8, 9, 0xa, 0x46, 0x47};

static const char *setting_title(unsigned row)
{
    static const char *const titles[5] = {"ZR 防御", "ZR+X", "ZR+A+X", "狩技1", "狩技2"};
    return row < 5 ? titles[row] : "";
}

static unsigned setting_choice_count(unsigned row)
{
    return row < 3 ? 2 : 6;
}

static const char *setting_choice_text(unsigned row, unsigned choice)
{
    static const char *const guard[2] = {"精准防御", "普通防御"};
    static const char *const tackle[2] = {"盾撞", "防御冲刺"};
    static const char *const charge[2] = {"盾牌冲锋", "突进"};
    static const char *const arts[6] = {"无", "锚泊蓄能", "流转突刺", "冲天突刺",
                                        "绝对回避", "绝对准备"};
    if (choice >= setting_choice_count(row)) return "";
    switch (row) {
    case 0: return guard[choice];
    case 1: return tackle[choice];
    case 2: return charge[choice];
    default: return arts[choice];
    }
}

static unsigned setting_current_choice(unsigned book, unsigned row)
{
    switch (row) {
    case 0: return book_precise_guard[book] ? 0 : 1;
    case 1: return book_shield_tackle[book] ? 0 : 1;
    case 2: return book_shield_charge[book] ? 0 : 1;
    default: return art_choice_index(book_art_choice(book, row - 3));
    }
}

static const char *setting_row_text(unsigned book, unsigned row)
{
    static const char *const text[3][2] = {
        {"ZR 防御：精准防御", "ZR 防御：普通防御"},
        {"ZR+X：盾撞", "ZR+X：防御冲刺"},
        {"ZR+A+X：盾牌冲锋", "ZR+A+X：突进"},
    };
    if (row < 3) return text[row][setting_current_choice(book, row)];
    if (row == 3) return book_art_row_text(book, 0);
    if (row == 4) return book_art_row_text(book, 1);
    return "";
}

static void settings_prompt(Word box, const char *text)
{
    Word root = FIELD(Word, base, 0x1838bd8);
    Word gui = root ? FIELD(Word, root, 0) : 0;
    Word screen = gui ? call(0x55d2b4, gui, 0, 0, 0) : 0;
    Word help = screen ? call(0x65cb3c, screen, 4, 0, 0) : 0;
    if (!help) return;
    FIELD(uint16_t, help, 0x5a) = 0;
    call(0x54a7b0, box, 0, 0, 0);
    if (text) {
        Call draw = (Call)(uintptr_t)FIELD(Word, FIELD(Word, help, 0), 0x64);
        draw(help, (Word)(uintptr_t)text, 0, 0);
    }
}

static void show_settings_page(Word box, unsigned book, unsigned selected)
{
    Word menu = FIELD(Word, box, 4), down = FIELD(Word, box, 8);
    choose_preview = false;
    if (!settings_open)
        settings_detail_visible = call(0x545600, FIELD(Word, down, 0x24), 6, 0, 0);
    settings_open = true;
    settings_picker = false;
    settings_pick_row = 0;
    settings_book = (uint8_t)book;
    if (selected >= 5) selected = 0;
    call(0x56e528, down, 6, 0, 0);
    Word cursor = box + 12;
    call(0x54edec, cursor, 5, 1, 0);
    FIELD(uint8_t, box, 25) = (uint8_t)selected;
    Word list = FIELD(Word, menu, 88);
    call(0x5c5500, list, 5, 0, 0);
    set_text(menu, 5, 3, settings_heading(book));
    for (unsigned i = 0; i < 5; ++i) {
        call(0x56e530, menu, settings_nodes[i], 1, i == selected);
        set_text(menu, settings_nodes[i], 2, setting_row_text(book, i));
        call(0x56e530, menu, settings_nodes[i], 3, 0);
    }
    call(0x548e24, box, 0, 0, 0);
    settings_prompt(box, "L/R 切换书页  A 选择  B 返回");
}

static void show_picker_page(Word box, unsigned book, unsigned row, unsigned selected)
{
    Word menu = FIELD(Word, box, 4);
    settings_open = true;
    settings_picker = true;
    settings_pick_row = (uint8_t)row;
    settings_book = (uint8_t)book;
    unsigned count = setting_choice_count(row);
    if (!count) return;
    if (selected >= count) selected = 0;
    Word cursor = box + 12;
    call(0x54edec, cursor, count, 1, 0);
    FIELD(uint8_t, box, 25) = (uint8_t)selected;
    Word list = FIELD(Word, menu, 88);
    call(0x5c5500, list, count, 0, 0);
    set_text(menu, 5, 3, setting_title(row));
    for (unsigned i = 0; i < count; ++i) {
        call(0x56e530, menu, settings_nodes[i], 1, i == selected);
        set_text(menu, settings_nodes[i], 2, setting_choice_text(row, i));
        call(0x56e530, menu, settings_nodes[i], 3, 0);
    }
    call(0x548e24, box, 0, 0, 0);
    settings_prompt(box, "A 确认  B 返回");
}

static void close_settings(Word box)
{
    Word menu = FIELD(Word, box, 4), down = FIELD(Word, box, 8);
    settings_open = false;
    settings_picker = false;
    settings_pick_row = 0;
    /* The six row nodes are the other six style rows in the native style
     * list.  We overwrite them while editing; restore their native labels
     * from the game's message cache before returning to the style list. */
    for (unsigned i = 0; i < 6; ++i)
        call(0x56e530, menu, settings_nodes[i], 3, 0);
    call(0x56e528, down, 6, settings_detail_visible, 0);
    Word owner = FIELD(Word, base, 0x1838bd4);
    Word messages = owner ? FIELD(Word, owner, 0) : 0;
    if (messages) {
        for (unsigned i = 0; i < 6; ++i) {
            Word message = FIELD(Word, base, 0x16398f0 + i * 4);
            call(0x56e808, menu, settings_nodes[i], 2,
                 call(0x55bc4c, messages, 1, message, 0));
        }
    }
    set_text(menu, 5, 3, "选择风格");
    call(0x638c20, menu, FIELD(Word, menu, 100), FIELD(Word, menu, 104), 0);
    FIELD(uint8_t, box, 25) = STYLE_ROW;
    refresh_list(box, false);
    settings_prompt(box, 0);
}

static void update_settings(Word box)
{
    Word pad = FIELD(Word, base, MENU_PAD);
    if (!pad) return;
    Word pressed = FIELD(Word, pad, PRESSED);
    uint8_t row = FIELD(uint8_t, box, 25);
    if (settings_picker) {
        if (pressed & MENU_B) {
            show_settings_page(box, settings_book, settings_pick_row);
            call(0x54f260, 0, 2, 0, 0);
            return;
        }
        if (pressed & (MENU_UP | MENU_DOWN)) {
            call(0x54ee98, box + 12, pressed & (MENU_UP | MENU_DOWN), 0, 0);
            call(0x548e24, box, 0, 0, 0);
            return;
        }
        if (pressed & MENU_A) {
            unsigned count = setting_choice_count(settings_pick_row);
            if (row >= count) return;
            if (settings_pick_row < 3) {
                bool on = row == 0;
                switch (settings_pick_row) {
                case 0: book_precise_guard[settings_book] = on; break;
                case 1: book_shield_tackle[settings_book] = on; break;
                default: book_shield_charge[settings_book] = on; break;
                }
                save_options();
            } else {
                choose_book_art(settings_book, settings_pick_row - 3, row);
            }
            show_settings_page(box, settings_book, settings_pick_row);
            call(0x54f260, 0, 1, 0, 0);
        }
        return;
    }
    Word menu = FIELD(Word, box, 4);
    set_text(menu, 5, 3, settings_heading(settings_book));
    if (pressed & MENU_B) {
        close_settings(box);
        call(0x54f260, 0, 2, 0, 0);
        return;
    }
    if (pressed & (MENU_L | MENU_R)) {
        settings_book ^= 1u;
        show_settings_page(box, settings_book, row < 5 ? row : 0);
        call(0x54f260, 0, 0, 0, 0);
        return;
    }
    if (pressed & (MENU_UP | MENU_DOWN)) {
        call(0x54ee98, box + 12, pressed & (MENU_UP | MENU_DOWN), 0, 0);
        call(0x548e24, box, 0, 0, 0);
        return;
    }
    if ((pressed & MENU_A) && row < 5) {
        show_picker_page(box, settings_book, row, setting_current_choice(settings_book, row));
        call(0x54f260, 0, 1, 0, 0);
    }
}

static Word open_menu(Word box, Word menu, Word down, Word flags)
{
    art_menu_begin(false);
    Word result = native_open(box, menu, down, flags);
    art_menu_end();
    if (installed && menu && down && FIELD(Word, box, 128) == 1 && is_lance(local_record())) {
        style_box = box;
        choose_preview = false;
        settings_open = false;
        refresh_list(box, true);
    }
    return result;
}

static Word describe(Word down, Word kind, Word row, Word page)
{
    if (!installed || !style_box || down != FIELD(Word, style_box, 8) || kind || row != STYLE_ROW)
        return native_describe(down, kind, row, page);
    Word result = native_describe(down, kind, 0, page);
    set_text(down, 2, 2, name);
    set_text(down, 3, 2, help);
    return result;
}

static void confirm_style(Word box)
{
    FIELD(uint8_t, box, 120) = 0;
    FIELD(Word, box, 128) = 2;
    call(0x54ecc0, box + 12, 0, 0, 0);
    call(0x54ecc0, box + 84, 0, 0, 0);
    call(0x54f260, 0, 1, 0, 0);
    call(0x54ecc0, box + 12, 1, 0, 0);
    call(0x54ecc0, box + 84, 1, 0, 0);
}

static void refresh_art_menu(Word box)
{
    art_menu_begin(false);
    call(0x54aae4, box + 140, FIELD(Word, box, 136), 0, 0);
    call(0x54edec, box + 48, 8, 1, 0);
    call(0x54ee34, box + 48, FIELD(Word, box, 144), 3, 0);
    call(0x549e24, box, 0, 0, 0);
    art_menu_end();
}

static void show_art_slots(Word box)
{
    Word menu = FIELD(Word, box, 4);
    if (arts_style()) {
        call(0x54edec, box + 12, 2, 1, 1);
        call(0x548e24, box, 0, 0, 0);
    }
    label_current(menu);
}

static Word tick_menu(Word box, Word b, Word c, Word d)
{
    if (!installed || box != style_box) return native_tick(box, b, c, d);
    if (settings_open) {
        update_settings(box);
        return 1;
    }
    unsigned state = FIELD(Word, box, 128);
    uint8_t row = FIELD(uint8_t, box, 25);
    if (state == 1) {
        Word pad = FIELD(Word, base, MENU_PAD);
        Word pressed = pad ? FIELD(Word, pad, PRESSED) : 0;
        if ((pressed & MENU_X) && row == STYLE_ROW) {
            settings_book = active_book;
            show_settings_page(box, settings_book, 0);
            call(0x54f260, 0, 1, 0, 0);
            return 1;
        }
        if ((pressed & ACCEPT) && (row == STYLE_ROW || (!row && preview_selected()))) {
            choose_preview = row == STYLE_ROW;
            Word record = local_record();
            if (choose_preview && is_lance(record) &&
                !FIELD(uint8_t, record, NATIVE_STYLE) && preview_selected()) {
                settings_book = active_book;
                show_settings_page(box, settings_book, 0);
                call(0x54f260, 0, 1, 0, 0);
            } else {
                confirm_style(box);
            }
            return 1;
        }
    }
    if (state == 3 && choose_preview) {
        FIELD(uint8_t, box, 25) = 0;
        FIELD(uint16_t, box, 28) = 0;
    }
    // Native style changes normalize the stock equipment. Present its own arts during that step.
    committing_style = state == 3;
    art_menu_begin(state >= 5);
    Word result = native_tick(box, b, c, d);
    art_menu_end();
    committing_style = false;
    unsigned next = FIELD(Word, box, 128);
    if (state == 3 && next == 4) select_style(choose_preview);
    if (next == 1 && next != state) {
        choose_preview = false;
        refresh_list(box, false);
    }
    if (next == 5 && next != state) {
        if (state == 4 && choose_preview && preview_selected()) {
            call(0x548f94, box, 1, 0, 0);
            settings_book = active_book;
            show_settings_page(box, settings_book, 0);
            return result;
        }
        if (state == 4) refresh_art_menu(box);
        show_art_slots(box);
    }
    if (next >= 5 && arts_style()) set_text(FIELD(Word, box, 4), 0x55, 1, name);
    if (!next) {
        style_box = 0;
        settings_open = false;
    }
    return result;
}

static bool shows_preview(Word record)
{
    return installed && is_lance(record) && record == local_record() &&
        !FIELD(uint8_t, record, NATIVE_STYLE) && preview_selected();
}

static Word status_large(Word ui, Word record, Word detail, Word d)
{
    Word result = native_status_large(ui, record, detail, d);
    if (shows_preview(record)) {
        set_text(ui, 0x5c, 1, name);
        Word cursor = FIELD(Word, ui, 80);
        if (detail && cursor && !FIELD(uint8_t, cursor, 13)) {
            set_text(ui, 0x14, 1, name);
            set_text(ui, 0x14, 2, help);
        }
    }
    return result;
}

static Word status_small(Word ui, Word b, Word c, Word d)
{
    Word result = native_status_small(ui, b, c, d);
    if (shows_preview(FIELD(Word, ui, 76))) set_text(ui, 0x69, 2, name);
    return result;
}

static bool load_preview(void)
{
    if (preview) return true;
    if (archive_failed) return false;
    if (!archive) {
        Word manager = FIELD(Word, base, RESOURCE_MANAGER);
        if (!manager) return false;
        typedef Word (*LoadArc)(Word, Word, const char *, unsigned);
        LoadArc load = (LoadArc)(uintptr_t)FIELD(Word, FIELD(Word, manager, 0), 0x30);
        archive = load(manager, base + ARC_TYPE, "arc/forge/rise_lance_preview", 1);
    }
    if (archive) {
        unsigned flags = FIELD(uint8_t, archive, 0x50);
        if (!(flags & 0x50)) {
            if (!(flags & 1)) return false;
            Word objects = FIELD(Word, archive, 0x64);
            if (objects && FIELD(Word, archive, 0x68) == 1) {
                Word object = FIELD(Word, objects, 0);
                if (!object) return false;
                unsigned child_flags = FIELD(uint8_t, object, 0x50);
                if (!(child_flags & 0x50)) {
                    if (!(child_flags & 1)) return false;
                    Word data = FIELD(Word, object, MOTION_DATA);
                    if (FIELD(Word, object, 0) == base + LMT_VTABLE &&
                        data && FIELD(Word, data, 0) == 0x00544d4c &&
                        FIELD(uint16_t, data, 4) == 67 && FIELD(uint16_t, data, 6) == 256) {
                        preview = object;
                        return true;
                    }
                }
            }
        }
    }
    archive_failed = true;
    forge_log(3, "[rise-lance] could not load the preview motion archive");
    return false;
}


#include "ground.inc"
#include "weapon_mount.inc"

static void sync_book_profile(Word actor, const char *reason, bool reset_runtime)
{
    if (!actor) return;
    active_book &= 1u;
    /* The three switch skills live in this mod's read_input/guard/charge code
     * and are read from the active book on every frame.  A cart can leave
     * per-life input buffers, pending book-switch requests and charge-chord
     * state from the previous life, so clear those when the profile is
     * reapplied.  The two hunter arts also have native record slots; those
     * are rewritten by sync_art_slots immediately below. */
    if (reset_runtime) {
        book_switch_pending = false;
        book_switch_age = 0;
        guard_chord_pending = 0;
        guard_chord_grace = 0;
        guard_queue_actor = 0;
        guard_queue_input = WAIT;
        guard_return_actor = 0;
        guard_return_ttl = 0;
        guard_blockstun_actor = 0;
        guard_blockstun_ttl = 0;
        charge_chord_actor = 0;
        charge_chord_ttl = 0;
        charge_human_cart_chord_actor = 0;
        charge_human_cart_chord_ttl = 0;
        charge_human_cart_chord_landed = 0;
        charge_landing_buffer = 0;
        charge_landing_ttl = 0;
        clear_just_combo();
    }
    if (arts_ready) sync_art_slots(actor);
    Word record = FIELD(Word, actor, EQUIP_RECORD);
    unsigned raw0 = record ? FIELD(uint16_t, record + 4, 0) : 0;
    unsigned raw1 = record ? FIELD(uint16_t, record + 4, 2) : 0;
    forge_log(1, "[rise-lance] book settings applied (%s): book=%s guard=%s tackle=%s charge=%s art0=%u art1=%u raw0=%u raw1=%u",
        reason, active_book ? "BLUE" : "RED",
        book_precise_guard[active_book] ? "precise" : "normal",
        book_shield_tackle[active_book] ? "shield_tackle" : "guard_dash",
        book_shield_charge[active_book] ? "shield_charge" : "dash",
        equipped_art(0), equipped_art(1), raw0, raw1);
}

static void update_motion_bank(void)
{
    Word manager = FIELD(Word, base, PLAYER_MANAGER);
    Word actor = manager ? call(LOCAL_ACTOR, manager, 0, 0, 0) : 0;
    bool is_local_lance = actor && FIELD(Word, actor, 0) == base + LANCE_VTABLE &&
        !FIELD(Word, actor, 0x13c8);
    Word bank = is_local_lance ? FIELD(Word, actor, MOTION_BANK) : 0;
    Word record = is_local_lance ? FIELD(Word, actor, EQUIP_RECORD) : 0;
    bool wants_preview = bank && is_lance(record) && !FIELD(uint8_t, record, NATIVE_STYLE) &&
        FIELD(int16_t, actor, 0x13d6) > 0 && preview_selected();

    if (held_stock && (actor != bound_actor || bank != preview || !wants_preview)) {
        if (ground_active(actor)) clear_ground(actor);
        else ground.actor = 0;
        native_guard_step_cancel();
        walking_actor = dash_air_actor = 0;
        if (actor == bound_actor) {
            if (anchor_buff_actor == actor) {
                FIELD(uint8_t, actor, ENRAGED_COLOR) = 0xff;
                FIELD(float, actor, ENRAGED_TIME) = 0.f;
            }
            if (bank == preview) {
                call(SET_MOTION_BANK, actor, held_stock, LANCE_BANK, 0);
                bank = held_stock;
            }
        }
        call(RELEASE_RESOURCE, held_stock, 0, 0, 0);
        held_stock = bound_actor = art_buff_actor = anchor_buff_actor = 0;
        anchor_restart_ticks = 0;
        spiral_buff_left = 0.f;
    }
    if (!wants_preview || held_stock || FIELD(Word, bank, 0) != base + LMT_VTABLE ||
        !load_preview()) return;

    call(RETAIN_RESOURCE, bank, 0, 0, 0);
    held_stock = bank;
    bound_actor = actor;
    call(SET_MOTION_BANK, actor, preview, LANCE_BANK, 0);
    if (arts_ready) {
        current_art_ids[0] = current_art_ids[1] = 0;
        FIELD(uint16_t, actor, ART_REQUIRED + 4) = 0;
        FIELD(uint16_t, actor, ART_POINTS + 4) = 0;
    }
    sync_book_profile(actor, "actor bind", true);
    forge_log(1, "[rise-lance] loaded the ground motion preview");
}

EXPORT void forge_onLoad(PluginInitParam *params)
{
    params->major = 2;
    params->minor = 0;
    params->patch = 287;
const char plugin_name[] = "riseLance: Unbound Edition";
    for (unsigned i = 0; i < sizeof(plugin_name); ++i) params->name[i] = plugin_name[i];
}

EXPORT void forge_onInit(void)
{
    base = forge_mem_getMainTextAddr();
    forge_log(1, "[rise-lance] riseLance Unbound build 2.0.287 loaded: base=0x%08x", base);
}

static void install(void)
{
    const struct { Word address, first, second; Call replacement; Call *original; } hooks[] = {
        {0x6394b8, 0xe92d48f0, 0xe24dd008, describe, &native_describe},
        {0x62fb78, 0xe92d4ff0, 0xe24dd004, status_large, &native_status_large},
        {0x633450, 0xe92d4ff0, 0xe24dd014, status_small, &native_status_small},
        {0x5490fc, 0xe92d4ff0, 0xe24dd004, tick_menu, &native_tick},
        {0x548b7c, 0xe92d4ff0, 0xe24dd014, open_menu, &native_open},
    };
    if (FIELD(Word, base, SET_MOTION_BANK) != 0xe92d48f0 ||
        FIELD(Word, base, SET_MOTION_BANK + 4) != 0xe1a04002) {
        forge_log(3, "[rise-lance] unsupported motion bank setter");
        return;
    }
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        Word first = FIELD(Word, base, hooks[i].address);
        Word second = FIELD(Word, base, hooks[i].address + 4);
        if ((first != hooks[i].first || second != hooks[i].second) &&
            (first != 0xe51ff004 || !second)) {
            forge_log(3, "[rise-lance] unsupported style menu entry %x", hooks[i].address);
            return;
        }
    }
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        forge_hook_create((void *)(uintptr_t)(base + hooks[i].address),
            (void *)hooks[i].replacement, (void **)hooks[i].original);
        if (!*hooks[i].original) {
            forge_log(3, "[rise-lance] could not attach style menu entry %x", hooks[i].address);
            return;
        }
    }
    Word input_entry = base + 0x2a79cc;
    Word input_first = FIELD(Word, input_entry, 0), input_second = FIELD(Word, input_entry, 4);
    if ((input_first == 0xe92d4ff0u && input_second == 0xe24dd014u) ||
        (input_first == 0xe51ff004u && input_second))
        forge_hook_create((void *)(uintptr_t)input_entry, (void *)lance_quest_input,
            (void **)&native_quest_input);
    if (!native_quest_input)
        forge_log(3, "[rise-lance] could not attach ZR defence mapping (entry %08x %08x)",
            input_first, input_second);
    Word pl_entry = base + 0x27ca28;
    Word pl_first = FIELD(Word, pl_entry, 0), pl_second = FIELD(Word, pl_entry, 4);
    if ((pl_first == 0xe92d4bf0u && pl_second == 0xe24dd008u) ||
        (pl_first == 0xe51ff004u && pl_second))
        forge_hook_create((void *)(uintptr_t)pl_entry, (void *)lance_pl_input,
            (void **)&native_pl_input);
    if (!native_pl_input)
        forge_log(3, "[rise-lance] could not attach R auto-sheathe (entry %08x %08x)",
            pl_first, pl_second);
    if (native_quest_input && native_pl_input)
        forge_log(1, "[rise-lance] control remap active: ZR guard/tackle, R sprint/sheathe");
    ground_ready = install_lance_placement() && install_ground();
    installed = ground_ready;
    if (installed && !install_arts()) forge_log(3, "[rise-lance] Hunter Art hooks unavailable");
    forge_log(1, "[rise-lance] equipment style ready");
}

EXPORT void forge_onUpdate(float dt)
{
    (void)dt;
    load_options();
    if (book_switch_seen) {
        forge_log(1, "[rise-lance] scroll switched to %s", book_switch_to ? "BLUE" : "RED");
        book_switch_seen = false;
    }
    if (options_dirty) {
        options_dirty = false;
        save_options();
    }
    static bool logged_hook_called, logged_remap_applied, logged_sheath;
    static bool logged_power_end, logged_power_counter, logged_power_leap;
    if (input_hook_called && !logged_hook_called) {
        logged_hook_called = true;
        forge_log(1, "[rise-lance] quest input hook entered");
    }
    if (input_remap_applied && !logged_remap_applied) {
        logged_remap_applied = true;
        forge_log(1, "[rise-lance] control remap applied to local lancer");
    }
    if (sheath_injected && !logged_sheath) {
        logged_sheath = true;
        forge_log(1, "[rise-lance] R auto-sheathe injected");
    }
    if (power_end_entered && !logged_power_end) {
        logged_power_end = true;
        forge_log(1, "[rise-lance] power guard release state entered");
    }
    if (power_counter_follow && !logged_power_counter) {
        logged_power_counter = true;
        forge_log(1, "[rise-lance] power guard release counter triggered");
    }
    if (power_leap_follow && !logged_power_leap) {
        logged_power_leap = true;
        forge_log(1, "[rise-lance] power guard release leap triggered");
    }
    if (!attempted && base) {
        attempted = true;
        install();
    }
      if (installed && ground_ready) {
          if (guard_stamina_actor) {
              if (guard_stamina_ttl) {
                  float guard_stamina_now = FIELD(float, guard_stamina_actor, STAMINA);
                  if (guard_stamina_now < guard_stamina_floor) {
                      FIELD(float, guard_stamina_actor, STAMINA) = guard_stamina_floor;
                      forge_log(1, "[rise-lance] guard stamina protected: current=%.1f floor=%.1f ttl=%u",
                          (double)guard_stamina_now, (double)guard_stamina_floor,
                          (unsigned)guard_stamina_ttl);
                  }
                  if (--guard_stamina_ttl == 0) guard_stamina_actor = 0;
              } else {
                  guard_stamina_actor = 0;
              }
          }
          if (guard_cost_actor) {
              if (guard_cost_ttl) {
                  float guard_cost_now = FIELD(float, guard_cost_actor, STAMINA);
                  if (guard_cost_now < guard_cost_last) {
                      float guard_cost_spent = guard_cost_last - guard_cost_now;
                      FIELD(float, guard_cost_actor, STAMINA) =
                          guard_cost_last - guard_cost_spent / 3.f;
                      forge_log(1, "[rise-lance] guard stamina cost 1/3: spent=%.1f now=%.1f",
                          (double)guard_cost_spent,
                          (double)FIELD(float, guard_cost_actor, STAMINA));
                      guard_cost_actor = 0;
                      guard_cost_ttl = 0;
                  } else {
                      guard_cost_last = guard_cost_now;
                      if (--guard_cost_ttl == 0) guard_cost_actor = 0;
                  }
              } else {
                  guard_cost_actor = 0;
              }
          }
          if (bound_actor && ground.stamina_hold_live) hold_move_stamina(bound_actor);
        if (bound_actor && ground.dash_recovery_live) halve_dash_recovery(bound_actor);
        if (bound_actor) record_field_snapshot(bound_actor);
        hit_damage_probe_update();
        native_guard_flag_maintain(bound_actor);
        if (guard_return_actor) {
            Word return_actor = guard_return_actor;
            unsigned return_group = FIELD(uint16_t, return_actor, ACTION_GROUP);
            if (return_group != 16 && return_group != 32) {
                guard_return_actor = 0;
                guard_return_ttl = 0;
            } else if (return_group == 32 &&
                       (FIELD(uint16_t, return_actor, BUTTONS_HELD) & guard_button())) {
                /* While ZR stays held in guard, keep suppressing the
                 * precise-guard entry from this return. */
                guard_return_ttl = 250;
            } else if (guard_return_ttl && --guard_return_ttl == 0) {
                guard_return_actor = 0;
            }
        } else if (guard_return_ttl && --guard_return_ttl == 0) {
            guard_return_actor = 0;
        }
        if (terrain_climb_ttl && --terrain_climb_ttl == 0) terrain_climb_actor = 0;
        if (sheathed_guard_ttl && --sheathed_guard_ttl == 0) sheathed_guard_actor = 0;
        if (guard_blockstun_ttl && --guard_blockstun_ttl == 0)
            guard_blockstun_actor = 0;
        if (charge_jump_mute_sound_ttl && --charge_jump_mute_sound_ttl == 0)
            charge_jump_mute_sound_actor = 0;
        static Word field_trace_actor;
        static uint16_t field_trace_group, field_trace_action, field_trace_motion;
        static uint8_t swap_tail_watch;
        if (bound_actor) {
            unsigned field_group = FIELD(uint16_t, bound_actor, ACTION_GROUP);
            unsigned field_action = FIELD(uint16_t, bound_actor, ACTION_NO);
            unsigned field_motion = FIELD(uint16_t, bound_actor, MOTION);
            bool swap_motion = field_motion >= 0x518 && field_motion <= 0x520;
            if (swap_motion) swap_tail_watch = 24;
            else if (swap_tail_watch) --swap_tail_watch;
            bool changed = bound_actor != field_trace_actor ||
                field_group != field_trace_group || field_action != field_trace_action;
            bool tail_changed = !changed && (field_group == 1 || field_group == 2) &&
                field_motion != field_trace_motion && (swap_motion || swap_tail_watch);
            if (changed) {
                field_trace_actor = bound_actor;
                field_trace_group = (uint16_t)field_group;
                field_trace_action = (uint16_t)field_action;
                if (field_group == 1 || field_group == 2 || field_group == 4) {
                    forge_log(1, "[rise-lance] field action trace: state=%u action=%u motion=0x%x frame=%.1f physics=%u landed=%u heading=%u contact=0x%x pos=%.1f,%.1f,%.1f",
                        field_group, field_action,
                        (unsigned)FIELD(uint16_t, bound_actor, MOTION),
                        FIELD(float, bound_actor, MOTION_FRAME),
                        (unsigned)FIELD(uint8_t, bound_actor, PHYSICS_MODE),
                        landed(bound_actor) ? 1u : 0u,
                        (unsigned)FIELD(uint16_t, bound_actor, HEADING),
                        (unsigned)FIELD(Word, bound_actor, 0x2770),
                        (double)FIELD(float, bound_actor, POSITION_X),
                        (double)FIELD(float, bound_actor, POSITION_Y),
                        (double)FIELD(float, bound_actor, POSITION_Z));
                    if ((field_group == 1 &&
                         (field_action == 137 || field_action == 138)) ||
                        (field_group == 4 && field_action == 17)) {
                        dump_field_history(bound_actor, "native climb state");
                    }
                }
            }
            /* 2.0.217: trace group1/2 idle-walk motion changes for a short
             * window after a swap/swap-evade clip.  A visible post-swap twitch
             * can be a motion flicker that the action-level trace above never
             * prints because group/action stay the same. */
            if (tail_changed) {
                forge_log(1, "[rise-lance] post-swap motion: state=%u action=%u motion=0x%x frame=%.1f heading=%u",
                    field_group, field_action, field_motion,
                    FIELD(float, bound_actor, MOTION_FRAME),
                    (unsigned)FIELD(uint16_t, bound_actor, HEADING));
            }
            field_trace_motion = (uint16_t)field_motion;
        }
        update_motion_bank();
        swap_fx_preload();
        /* Sheathed actions do not enter the weapon callback at the same
         * point. Consume the chord here if the weapon hook has not already
         * done so; the action itself is still driven by the weapon hook. */
        age_book_switch_request();
        if (book_switch_pending && bound_actor) try_begin_scroll_swap(bound_actor);
#ifdef LANCE_TEST
        Word a = bound_actor;
        if (a) {
            forge_log(1, "[L] %u %u %x %u %u %u %x %u %u %u %d %d",
                FIELD(uint16_t,a,ACTION_GROUP), FIELD(uint16_t,a,ACTION_NO),
                FIELD(uint16_t,a,MOTION), (unsigned)FIELD(float,a,MOTION_FRAME),
                ground.move, ground.count, FIELD(uint16_t,a,BUTTONS_PRESSED),
                FIELD(uint16_t,a,STICK_MAGNITUDE), FIELD(uint16_t,a,HEADING),
                ground.buffered, (int)FIELD(float,a,0x40), (int)FIELD(float,a,0x48));
        }
#endif
        if (anchor_restart_ticks && !--anchor_restart_ticks) {
            FIELD(uint8_t, anchor_buff_actor, ENRAGED_COLOR) = anchor_color;
            FIELD(float, anchor_buff_actor, ENRAGED_TIME) = 1800.f;
        }
        update_art_charge(bound_actor);
        update_lance_feedback(bound_actor);
        update_absolute_art_draw(bound_actor);
        update_absolute_art_guard(bound_actor);
        update_attack_cliff_jump(bound_actor);
        update_charge_human_cart(bound_actor);
        human_cart_speed_update(bound_actor);
        update_backstep_air(bound_actor);
        swap_veil_update(dt);
        swap_extra_update(dt);
    }
    if (art_buff_actor) {
        float step = FIELD(float, art_buff_actor, 28);
        spiral_buff_left -= step;
        if (spiral_buff_left <= 0.f) art_buff_actor = 0;
    }
}
