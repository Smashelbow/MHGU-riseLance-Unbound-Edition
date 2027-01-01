enum {
    ART_EVASION = 1, ART_READINESS = 2, ART_ANCHOR = 53, ART_SPIRAL = 50, ART_SKYWARD = 47, ART_NO_SELECTION = 3,
    ART_SELECTION = 0x2754, ART_POINTS = 0x2758, ART_REQUIRED = 0x275e,
    ART_MEDIUM = 500, ART_LARGE = 830, ART_MEDIUM_GAUGE = 2, ART_LARGE_GAUGE = 1,
};

static const struct {
    uint8_t id, action, gauge;
    uint16_t cost, charge_frames;
    const char *name, *description;
} lance_arts[] = {
    {ART_ANCHOR, 75, ART_LARGE_GAUGE, ART_LARGE, 20 * 60, "锚泊蓄能", "架盾承接攻击，之后突刺反击并短暂强化。"},
    {ART_SPIRAL, 71, ART_MEDIUM_GAUGE, ART_MEDIUM, 15 * 60, "流转突刺", "用摇杆选择突刺方向。第一段后可转向接第二段。"},
    {ART_SKYWARD, 53, ART_MEDIUM_GAUGE, ART_MEDIUM, 15 * 60, "冲天突刺", "持枪向上突刺，随后向下落地连刺。"},
};

static Call original_art_get, original_art_set, original_art_sp, original_art_set_sp;
static Call original_art_entry, original_art_unlocked, original_art_text;
static Call original_art_hud;
static Word hud_art_record;
static bool arts_ready, arts_menu, arts_write, arts_loaded, arts_dirty;
static uint8_t art_picks[CHARACTERS][2][2] = {
    {{ART_ANCHOR, ART_SPIRAL}, {ART_ANCHOR, ART_SPIRAL}},
    {{ART_ANCHOR, ART_SPIRAL}, {ART_ANCHOR, ART_SPIRAL}},
    {{ART_ANCHOR, ART_SPIRAL}, {ART_ANCHOR, ART_SPIRAL}},
};
static const char art_save_path[] = "savedata:/rise_lance_arts.bin";
static const char book_art_save_path[] = "savedata:/rise_lance_book_arts.bin";
static uint8_t current_art_ids[2];
static float art_charge_carry[2];
/* 2.0.204: the native hit-gain routine (main+0x2a2808) clamps ART_POINTS
 * down to ART_REQUIRED and raises its full-gauge event whenever the value
 * changes and ends >= required.  Writing an overcharged value into the
 * native field therefore made every hit clamp it down and replay that event
 * (audible as the art-full cue during multi-hit attacks).  Keep the shared
 * overcharge here and expose only min(stored, required) to the native field;
 * the extra is restored when switching to a more expensive art. */
static uint16_t art_charge_stored[2];
static Word art_charge_actor;
static void load_art_picks(void);
static void save_art_picks(void);

static unsigned art_index(unsigned id)
{
    for (unsigned i = 0; i < sizeof(lance_arts) / sizeof(*lance_arts); ++i) {
        if (lance_arts[i].id == id) return i;
    }
    return 3;
}

static bool absolute_art(unsigned id)
{
    return id == ART_EVASION || id == ART_READINESS;
}

static unsigned art_charge_cost(unsigned id)
{
    unsigned idx = art_index(id);
    if (idx < 3) return lance_arts[idx].cost;
    if (absolute_art(id)) return id == ART_EVASION ? 250 : 420;
    return 0;
}

static unsigned art_charge_frames(unsigned id)
{
    unsigned idx = art_index(id);
    if (idx < 3) return lance_arts[idx].charge_frames;
    if (absolute_art(id)) return id == ART_EVASION ? 10 * 60 : 15 * 60;
    return 0;
}

/* 2.0.181: one shared gauge capacity for every slot: the largest cost among
 * all selectable hunter arts (currently ART_ANCHOR = 830).  ART_REQUIRED is
 * still the equipped art's own cost, so the native art gate (0x2a26c8) and
 * the art command scanner keep letting a low-cost art fire at its own
 * threshold.  2.0.204 keeps the shared overcharge in art_charge_stored and
 * exposes only min(stored, required) through ART_POINTS, so switching books
 * can still hand a full gauge to a more expensive art without giving the
 * native hit-gain clamp an overcharged field.  Using an art clears the whole
 * slot.  2.0.242: the native hit-gain entry (main+0x2a2720) is hooked and
 * disabled for the local Rise-style lance, and the visible-gain capture below
 * is removed.  Attacks no longer fill the gauge; only our time-based fill
 * changes the hidden gauge, and using an art still clears the whole slot. */
static unsigned art_charge_cap(void)
{
    static const uint8_t ids[] = {
        ART_ANCHOR, ART_SPIRAL, ART_SKYWARD, ART_EVASION, ART_READINESS,
    };
    unsigned cap = 0;
    for (unsigned i = 0; i < sizeof(ids) / sizeof(*ids); ++i) {
        unsigned cost = art_charge_cost(ids[i]);
        if (cost > cap) cap = cost;
    }
    return cap;
}

static void art_charge_sync_actor(Word actor)
{
    if (!actor || art_charge_actor == actor) return;
    art_charge_actor = actor;
    art_charge_stored[0] = FIELD(uint16_t, actor, ART_POINTS);
    art_charge_stored[1] = FIELD(uint16_t, actor, ART_POINTS + 2);
}

static void art_charge_show(Word actor, unsigned slot, unsigned required)
{
    unsigned stored = art_charge_stored[slot];
    /* 2.0.242: native attack charge is disabled.  Any visible increase is
     * ignored; the hidden stored gauge is the only source of truth and is
     * restored/clamped to the current art's requirement here. */
    FIELD(uint16_t, actor, ART_POINTS + 2*slot) =
        stored < required ? stored : required;
}

static bool selectable_art(unsigned id)
{
    return absolute_art(id) || art_index(id) < 3;
}

static unsigned art_choice_index(unsigned id)
{
    if (id == ART_ANCHOR) return 1;
    if (id == ART_SPIRAL) return 2;
    if (id == ART_SKYWARD) return 3;
    if (id == ART_EVASION) return 4;
    if (id == ART_READINESS) return 5;
    return 0;
}

static unsigned book_art_choice(unsigned book, unsigned slot)
{
    unsigned mask = character_mask();
    if (!mask) return 0;
    load_art_picks();
    return art_picks[__builtin_ctz(mask)][book & 1u][slot & 1u];
}

static const char *book_art_row_text(unsigned book, unsigned slot)
{
    static const char *const text[2][6] = {
        {"狩技1：无", "狩技1：锚泊蓄能", "狩技1：流转突刺", "狩技1：冲天突刺",
         "狩技1：绝对回避", "狩技1：绝对准备"},
        {"狩技2：无", "狩技2：锚泊蓄能", "狩技2：流转突刺", "狩技2：冲天突刺",
         "狩技2：绝对回避", "狩技2：绝对准备"},
    };
    return text[slot & 1u][art_choice_index(book_art_choice(book, slot))];
}

static bool arts_style(void)
{
    Word record = local_record();
    return arts_ready && !committing_style && is_lance(record) &&
        !FIELD(uint8_t, record, NATIVE_STYLE) && preview_selected();
}

static bool arts_record(Word equipment)
{
    if (!equipment || !arts_style()) return false;
    return equipment == local_record() + 4 ||
        (bound_actor && equipment == FIELD(Word, bound_actor, EQUIP_RECORD) + 4) ||
        equipment == hud_art_record;
}

static void load_art_picks(void)
{
    if (arts_loaded || !forge_fs_mountSaveData()) return;
    bool loaded_new = false;
    void *file = fopen(book_art_save_path, "rb");
    if (file) {
        uint8_t saved[CHARACTERS][2][2];
        unsigned n = fread(saved, 1, sizeof(saved), file);
        fclose(file);
        if (n == sizeof(saved)) {
            for (unsigned i = 0; i < CHARACTERS; ++i) {
                for (unsigned book = 0; book < 2; ++book) {
                    unsigned a = saved[i][book][0], b = saved[i][book][1];
                    if ((a && !selectable_art(a)) || (b && !selectable_art(b)) || (a && a == b)) continue;
                    art_picks[i][book][0] = a;
                    art_picks[i][book][1] = b;
                }
            }
            loaded_new = true;
        }
    }
    if (!loaded_new) {
        file = fopen(art_save_path, "rb");
        if (file) {
            uint8_t saved[CHARACTERS][2];
            unsigned n = fread(saved, 1, sizeof(saved), file);
            fclose(file);
            if (n == sizeof(saved)) {
                for (unsigned i = 0; i < CHARACTERS; ++i) {
                    unsigned a = saved[i][0], b = saved[i][1];
                    if ((a && !selectable_art(a)) || (b && !selectable_art(b)) || (a && a == b)) continue;
                    for (unsigned book = 0; book < 2; ++book) {
                        art_picks[i][book][0] = a;
                        art_picks[i][book][1] = b;
                    }
                }
            }
        }
    }
    forge_fs_unmountSaveData();
    arts_loaded = true;
}

static void save_art_picks(void)
{
    if (!arts_dirty || !forge_fs_mountSaveData()) return;
    void *file = fopen(book_art_save_path, "wb");
    if (file) {
        unsigned wrote = fwrite(art_picks, 1, sizeof(art_picks), file);
        arts_dirty = fclose(file) || wrote != sizeof(art_picks);
    }
    forge_fs_unmountSaveData();
}

static unsigned equipped_art(unsigned slot)
{
    load_art_picks();
    unsigned mask = character_mask();
    if (!mask || slot >= 2) return 0;
    return art_picks[__builtin_ctz(mask)][active_book & 1u][slot];
}

static void sync_art_slots(Word actor)
{
    if (!actor) return;
    art_charge_sync_actor(actor);
    Word record = FIELD(Word, actor, EQUIP_RECORD);
    for (unsigned slot = 0; slot < 2; ++slot) {
        unsigned id = equipped_art(slot);
        /* 2.0.179/181: switching books must not wipe the hunter-art gauge.
         * ART_REQUIRED remains the equipped art's own activation threshold,
         * while ART_POINTS may already have charged up to the shared cap from
         * art_charge_cap().  Only required/cost and current_art_ids change
         * when the equipped art changes. */
        // GU hunterArtsData.hta, non-SP costs. Every selectable art,
        // including native Absolute Evasion/Readiness, auto-charges in the
        // Rise style via update_art_charge().
        unsigned cost = art_charge_cost(id);
        FIELD(uint16_t, actor, ART_REQUIRED + 2*slot) = cost;
        current_art_ids[slot] = id;
        /* 2.0.234: the engine's art command scanner can bypass art_get and
         * read the raw equipment-record slots directly.  Those slots only
         * changed when the GU arts menu wrote them, so after a book switch or
         * cart respawn the old book's art could still fire (the reported
         * Absolute Evasion out of a BLUE Skyward book).  Keep both raw slots
         * equal to the current book every time the mod synchronizes them. */
        if (record)
            FIELD(uint16_t, record + 4, 2*slot) = (uint16_t)id;
        art_charge_show(actor, slot, cost);
    }
    FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
}

static void choose_book_art(unsigned book, unsigned slot, unsigned choice)
{
    static const uint8_t choices[] = {
        0, ART_ANCHOR, ART_SPIRAL, ART_SKYWARD, ART_EVASION, ART_READINESS,
    };
    if (choice >= sizeof(choices) / sizeof(*choices)) return;
    unsigned mask = character_mask();
    if (!mask) return;
    load_art_picks();
    uint8_t *picks = art_picks[__builtin_ctz(mask)][book & 1u];
    unsigned next = choices[choice];
    if (next && picks[(slot & 1u) ^ 1u] == next) picks[(slot & 1u) ^ 1u] = 0;
    picks[slot & 1u] = (uint8_t)next;
    arts_dirty = true;
    save_art_picks();
    if ((book & 1u) == active_book && bound_actor)
        sync_book_profile(bound_actor, "art choice", false);
}

static void update_art_charge(Word actor)
{
    if (!actor || !arts_ready || !arts_style() || style_box ||
        (FIELD(uint8_t, actor, 0x13cc) & 5) != 1) return;
    float step = FIELD(float, actor, 28);
    if (step <= 0.f) return;
    art_charge_sync_actor(actor);
    /* 2.0.234: if the game rewrites the raw equipment slots (respawn/cart,
     * menu or save reload), put the current book back immediately.  This is
     * the authoritative source for the engine's art command scanner; no
     * action-level fallback is needed when the raw slots are always right. */
    Word record = FIELD(Word, actor, EQUIP_RECORD);
    if (record) {
        bool slots_dirty = false;
        for (unsigned slot = 0; slot < 2; ++slot) {
            if (FIELD(uint16_t, record + 4, 2*slot) != current_art_ids[slot])
                slots_dirty = true;
        }
        if (slots_dirty) {
            forge_log(1, "[rise-lance] native art slots resynced to current book: book=%s slot0=%u slot1=%u",
                active_book ? "BLUE" : "RED", equipped_art(0), equipped_art(1));
            sync_book_profile(actor, "native art slots reset", true);
        }
    }

    for (unsigned slot = 0; slot < 2; ++slot) {
        unsigned id = current_art_ids[slot];
        unsigned cost = art_charge_cost(id), duration = art_charge_frames(id);
        unsigned cap = art_charge_cap();
        unsigned offset = ART_POINTS + 2 * slot;
        unsigned visible = FIELD(uint16_t, actor, offset);
        unsigned stored = art_charge_stored[slot];
        /* 2.0.242: do not absorb native visible increases here.  The hit-gain
         * routine is disabled for this local lance; any remaining increase is
         * overwritten by the time-based stored value below. */
        if (cost && visible == 0 && stored > 0) {
            /* An art was used outside begin_lance_art (for example ukemi-c's
             * forced Absolute Evasion); the engine cleared the visible slot. */
            stored = 0;
            art_charge_carry[slot] = 0.f;
        }
        if (cost && duration && cap && stored < cap) {
            /* Fill the hidden shared gauge at the current art's own rate and
             * keep the native-visible value capped at its requirement. */
            float charge = art_charge_carry[slot] + cost * step;
            unsigned added = (unsigned)(charge / duration + .00001f);
            art_charge_carry[slot] = charge - added * duration;
            stored += added;
            if (stored > cap) stored = cap;
        } else if (stored >= cap) {
            art_charge_carry[slot] = 0.f;
        }
        art_charge_stored[slot] = (uint16_t)stored;
        unsigned required = FIELD(uint16_t, actor, ART_REQUIRED + 2*slot);
        FIELD(uint16_t, actor, offset) = stored < required ? stored : required;
    }
}

static Word art_get(Word record, Word slot, Word c, Word d)
{
    if (arts_record(record)) return equipped_art(slot);
    return original_art_get(record, slot, c, d);
}

static Word art_set(Word record, Word slot, Word art, Word d)
{
    if (!arts_write || !arts_record(record)) return original_art_set(record, slot, art, d);
    unsigned mask = character_mask();
    if (!mask || slot >= 2 || (art && !selectable_art(art))) return record;
    load_art_picks();
    uint8_t *picks = art_picks[__builtin_ctz(mask)][active_book & 1u];
    if (picks[slot] != art) {
        if (art && picks[slot ^ 1] == art) picks[slot ^ 1] = 0;
        picks[slot] = art;
        arts_dirty = true;
    }
    return record + 2 * slot;
}

static Word art_sp(Word record, Word slot, Word c, Word d)
{
    return arts_record(record) ? 0 : original_art_sp(record, slot, c, d);
}

static Word art_set_sp(Word record, Word slot, Word c, Word d)
{
    return arts_write && arts_record(record) ? record : original_art_set_sp(record, slot, c, d);
}

static Word art_unlocked(Word options, Word id, Word c, Word d)
{
    if (arts_menu) return selectable_art(id);
    return original_art_unlocked(options, id, c, d);
}

static Word art_entry(Word manager, Word id, Word c, Word d)
{
    Word result = original_art_entry(manager, id, c, d);
    unsigned idx = art_index(id);
    if (!result || idx == 3 || !arts_style()) return result;
    static Word entries[3][8];
    Word clone = (Word)(uintptr_t)entries[idx];
    for (unsigned i = 0; i < 8; ++i) FIELD(Word, clone, 4 * i) = FIELD(Word, result, 4 * i);
    FIELD(Word, clone, 8) = lance_arts[idx].cost;
    FIELD(uint8_t, clone, 24) = lance_arts[idx].gauge;
    FIELD(uint8_t, clone, 25) = lance_arts[idx].gauge;
    FIELD(uint16_t, clone, 26) = lance_arts[idx].cost;
    return clone;
}

static Word art_text(Word table, Word offset, Word c, Word d)
{
    if (table && table == FIELD(Word, base, 0x1896b9c)) {
        unsigned idx = art_index(offset >> 2);
        if (idx != 3 && arts_style()) {
            if ((offset & 3) < 2) return (Word)(uintptr_t)lance_arts[idx].name;
            return (Word)(uintptr_t)lance_arts[idx].description;
        }
    }
    return original_art_text(table, offset, c, d);
}

static void art_menu_begin(bool write)
{
    arts_menu = arts_style();
    arts_write = arts_menu && write;
}

static void art_menu_end(void)
{
    if (arts_dirty && bound_actor && arts_menu)
        sync_book_profile(bound_actor, "art menu", false);
    arts_menu = arts_write = false;
    save_art_picks();
}

static Word art_hud(Word ui, Word b, Word c, Word d)
{
    static struct {
        Word widget, actor;
        unsigned slot, art;
        bool custom;
    } labels[13];
    unsigned node = FIELD(Word, ui, 192), slot = FIELD(Word, ui, 136);
    Word manager = FIELD(Word, base, PLAYER_MANAGER);
    Word actor = manager ? call(0x276278, manager, 0, 0, 0) : 0;
    if (!actor || slot >= 3 || node < 35 || node > 47)
        return original_art_hud(ui, b, c, d);

    unsigned layout = node - 35;
    Word record = FIELD(Word, actor, EQUIP_RECORD);
    // The training area can hide the HUD while swapping the menu and field hunters.
    if (!record || (FIELD(uint8_t, actor, 0x13cc) & 4)) {
        labels[layout].actor = 0;
        return original_art_hud(ui, b, c, d);
    }

    bool custom = is_lance(record) && arts_style();
    if (custom) hud_art_record = record + 4;
    unsigned id = art_get(record + 4, slot, 0, 0);
    if (labels[layout].art != id) {
        forge_log(1, "[rise-lance] art HUD refresh: node=%u slot=%u id=%u old=%u book=%s",
            node, slot, id, labels[layout].art,
            active_book ? "BLUE" : "RED");
    }
    if ((custom || labels[layout].custom) &&
        (labels[layout].widget != ui || labels[layout].actor != actor ||
         labels[layout].slot != slot || labels[layout].art != id || labels[layout].custom != custom ||
         (FIELD(uint8_t, ui, 229) != 0) != (id == 0))) {
        Word hud = FIELD(Word, base, 0x1899458);
        if (hud) {
            unsigned active_slot = FIELD(uint8_t, hud, 509);
            call(0x64cc34, ui, slot, 0, 0);
            FIELD(uint8_t, hud, 509) = active_slot;
            call(0x56e528, ui, node, id != 0, 0);
        }
    }
    labels[layout].widget = ui;
    labels[layout].actor = actor;
    labels[layout].slot = slot;
    labels[layout].art = id;
    labels[layout].custom = custom;
    Word result = original_art_hud(ui, b, c, d);
    hud_art_record = 0;
    return result;
}

static bool install_arts(void)
{
    const struct { Word entry, first, second; Call detour; Call *original; } hooks[] = {
        {0xe79c8, 0xe1a02000, 0xe3a00000, art_get, &original_art_get},
        {0xe79b4, 0xe3510002, 0x90800081, art_set, &original_art_set},
        {0xe7a6c, 0xe1a02000, 0xe3a00000, art_sp, &original_art_sp},
        {0xe7a20, 0xe3510002, 0x812fff1e, art_set_sp, &original_art_set_sp},
        {0x524040, 0xe1a022a1, 0xe201101f, art_unlocked, &original_art_unlocked},
        {0x4cf2d0, 0xe590001c, 0xeafffce4, art_entry, &original_art_entry},
        {0xb84114, 0xe5902088, 0xe1520001, art_text, &original_art_text},
        {0x64cfc0, 0xe92d47f0, 0xe24dd028, art_hud, &original_art_hud},
    };
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        Word address = base + hooks[i].entry;
        Word first = FIELD(Word, address, 0), second = FIELD(Word, address, 4);
        if ((first != hooks[i].first || second != hooks[i].second) && (first != 0xe51ff004 || !second))
            return false;
    }
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        forge_hook_create((void *)(uintptr_t)(base + hooks[i].entry),
            (void *)hooks[i].detour, (void **)hooks[i].original);
        if (!*hooks[i].original) return false;
    }
    return arts_ready = true;
}
