/* Switch Skill Swap audio and GU-native body-effect layers.
 * Audio cues and the 48x4 stock effect table are taken from the installed
 * Rise LS v1.40.0 standard build. The two sound/VFX ARC names are private to
 * this plug-in so the reference mod's files are never modified. */
#include "swap_sound_data.h"
#include "generated/swap_veil_data.h"

enum {
    SWAP_SOUND_MANAGER = 0x1896f5c,
    SWAP_SOUND_PLAY = 0x4ee980,
    SWAP_EFFECT_MANAGER = 0x18509e8,
    SWAP_EFFECT_MANAGER_CHECK = 0x188a0d4,
    SWAP_EFFECT_MANAGER_VTABLE = 0x1731534,
    SWAP_EFFECT_LIVE = 0x1850a50,
    SWAP_PEL_VTABLE = 0x175261c,
    SWAP_EFFECT_ACQUIRE = 0x3268d8,
    SWAP_EFFECT_RELEASE = 0x326c78,
    SWAP_EFFECT_REQUEST_BEGIN = 0x40b10,
    SWAP_EFFECT_REQUEST_END = 0x40b50,
    SWAP_QUEST_MANAGER = 0x188ad90,
    SWAP_QUEST_VTABLE = 0x1753b30,
    SWAP_SOUND_VTABLE = 0x1794210,
    SWAP_EFFECT_LIVE_LIMIT = 112,
    SWAP_SE_EXTRA_START = 18,
    SWAP_SE_EXTRA_END = 19,
};

static Word swap_audio_arc, swap_audio_request, swap_audio_extra_request;
static bool swap_audio_failed;
static bool swap_audio_manager_warned;
static bool swap_audio_shared;
static unsigned swap_audio_index;
static struct {
    Word actor;
    enum Move move;
    unsigned cursor, rng;
} swap_audio;
static struct {
    Word actor;
    uint8_t area;
    bool active, pending_end;
    float elapsed;
} swap_extra;

static Word swap_veil_std_arc, swap_veil_data_arc, swap_veil_pel;
static Word swap_veil_handle, swap_veil_manager;
static unsigned swap_veil_index;
static bool swap_veil_failed;
static struct {
    Word actor;
    unsigned next;
    uint8_t blue;
    bool active, started;
    float elapsed;
} swap_veil;

static bool swap_is_start_move(enum Move move)
{
    return move == SWAP_DRAWN || move == SWAP_SHEATHED || move == SWAP_SPRINT ||
        move == SWAP_UPPER || move == SWAP_SPIRIT;
}

static bool swap_resource_path(Word resource, const char *path)
{
    const char *name = (const char *)(uintptr_t)(resource + 8);
    for (unsigned i = 0; i < 64; ++i) {
        char c = name[i] == '\\' ? '/' : name[i];
        if (c != path[i]) return false;
        if (!c) return true;
    }
    return false;
}

static Word swap_load_arc(const char *path)
{
    Word manager = FIELD(Word, base, RESOURCE_MANAGER);
    if (!manager) return 0;
    Word vtable = FIELD(Word, manager, 0);
    if (!vtable) return 0;
    typedef Word (*LoadArc)(Word, Word, const char *, unsigned);
    LoadArc load = (LoadArc)(uintptr_t)FIELD(Word, vtable, 0x30);
    return load(manager, base + ARC_TYPE, path, 2);
}

static bool swap_arc_ready(Word arc)
{
    if (!arc) return false;
    unsigned flags = FIELD(uint8_t, arc, 0x50);
    if (flags & 0x50) return false;
    if (!(flags & 1)) return false;
    Word count = FIELD(Word, arc, 0x68);
    Word children = FIELD(Word, arc, 0x64);
    if (!children) return true;
    for (unsigned i = 0; i < count; ++i) {
        Word child = FIELD(Word, children, 4 * i);
        if (!child) return false;
        unsigned state = FIELD(uint8_t, child, 0x50);
        if (state & 0x50) return false;
        if (!(state & 1)) return false;
    }
    return true;
}

static unsigned swap_quest_stage(void)
{
    Word quest = FIELD(Word, base, SWAP_QUEST_MANAGER);
    return quest && FIELD(Word, quest, 0) == base + SWAP_QUEST_VTABLE ?
        FIELD(uint8_t, quest, 0x50) : 0xffu;
}

static bool swap_veil_owned(void)
{
    Word manager = FIELD(Word, base, SWAP_EFFECT_MANAGER);
    if (!swap_veil_handle || !swap_veil_pel || !manager ||
        manager != swap_veil_manager ||
        manager != FIELD(Word, base, SWAP_EFFECT_MANAGER_CHECK) ||
        FIELD(Word, manager, 0) != base + SWAP_EFFECT_MANAGER_VTABLE)
        return false;
    if (swap_veil_index >= FIELD(Word, manager, 0x5c)) return false;
    Word table = FIELD(Word, manager, 0x60);
    Word handles = FIELD(Word, manager, 0x64);
    Word refs = FIELD(Word, manager, 0x68);
    return table && handles && refs &&
        FIELD(Word, table, 4 * swap_veil_index) == swap_veil_pel &&
        swap_veil_handle == handles + 8 * swap_veil_index &&
        FIELD(Word, swap_veil_handle, 4) == swap_veil_index &&
        FIELD(Word, refs, 4 * swap_veil_index) != 0;
}

static void swap_audio_load_step(void)
{
    if (swap_audio_failed || swap_audio_request) return;
    if (!swap_audio_arc) {
        swap_audio_arc = swap_load_arc("arc/forge/rise_ls_core");
        swap_audio_shared = swap_audio_arc != 0;
        if (swap_audio_arc) {
            forge_log(1, "[rise-lance] swap audio uses shared rise_ls_core bank");
        } else {
            swap_audio_arc = swap_load_arc("arc/forge/rise_lance_audio");
            if (swap_audio_arc)
                forge_log(1, "[rise-lance] swap audio uses private rise_lance_audio bank");
        }
        if (!swap_audio_arc) return;
    }
    if (!swap_arc_ready(swap_audio_arc)) {
        if (FIELD(uint8_t, swap_audio_arc, 0x50) & 0x50) swap_audio_failed = true;
        return;
    }
    Word count = FIELD(Word, swap_audio_arc, 0x68);
    Word children = FIELD(Word, swap_audio_arc, 0x64);
    Word found = 0;
    unsigned found_index = 0;
    Word found_extra = 0;
    unsigned found_extra_index = 0;
    for (unsigned i = 0; children && i < count; ++i) {
        Word child = FIELD(Word, children, 4 * i);
        if (!child) continue;
        if (FIELD(Word, child, 0) == base + SWAP_SOUND_VTABLE) {
            if (swap_resource_path(child, "sound/se/forge/rise_ls/snd_rise_ls")) {
                found = child;
                found_index = i;
            } else if (swap_resource_path(child,
                        "sound/se/forge/rise_ls_extra/snd_extra")) {
                found_extra = child;
                found_extra_index = i;
            }
        }
    }
    if (!found) {
        swap_audio_failed = true;
        forge_log(3, "[rise-lance] swap audio bank is missing snd_rise_ls");
        return;
    }
    swap_audio_request = found;
    swap_audio_index = found_index;
    swap_audio_extra_request = found_extra;
    forge_log(1, "[rise-lance] swap audio ready source=%s index=%u request=0x%08x manager=0x%08x",
        swap_audio_shared ? "shared" : "private", swap_audio_index,
        swap_audio_request, FIELD(Word, base, SWAP_SOUND_MANAGER));
    if (found_extra)
        forge_log(1, "[rise-lance] swap extra audio ready index=%u request=0x%08x",
            found_extra_index, swap_audio_extra_request);
    else
        forge_log(3, "[rise-lance] swap extra audio bank is missing snd_extra");
}

static void swap_veil_load_step(void)
{
    if (swap_veil_failed) return;
    if (swap_veil_handle) {
        if (swap_veil_owned()) return;
        swap_veil_handle = 0;
        swap_veil_manager = 0;
        swap_veil_index = 0;
    }
    if (!swap_veil_data_arc) {
        swap_veil_data_arc = swap_load_arc("arc/forge/rise_lance_vfx_data");
        if (!swap_veil_data_arc) return;
    }
    if (!swap_veil_std_arc) {
        swap_veil_std_arc = swap_load_arc("arc/forge/rise_lance_vfx_std");
        if (!swap_veil_std_arc) return;
    }
    if (!swap_arc_ready(swap_veil_data_arc) || !swap_arc_ready(swap_veil_std_arc)) {
        if ((FIELD(uint8_t, swap_veil_data_arc, 0x50) & 0x50) ||
            (FIELD(uint8_t, swap_veil_std_arc, 0x50) & 0x50))
            swap_veil_failed = true;
        return;
    }
    if (!swap_veil_pel) {
        Word count = FIELD(Word, swap_veil_std_arc, 0x68);
        Word children = FIELD(Word, swap_veil_std_arc, 0x64);
        for (unsigned i = 0; children && i < count; ++i) {
            Word child = FIELD(Word, children, 4 * i);
            if (child && FIELD(Word, child, 0) == base + SWAP_PEL_VTABLE &&
                swap_resource_path(child, "effect/pel/pl/rise_ls_vfx_std")) {
                swap_veil_pel = child;
                break;
            }
        }
        if (!swap_veil_pel) {
            swap_veil_failed = true;
            forge_log(3, "[rise-lance] swap FX PEL is missing");
            return;
        }
    }
    Word manager = FIELD(Word, base, SWAP_EFFECT_MANAGER);
    if (!manager || manager != FIELD(Word, base, SWAP_EFFECT_MANAGER_CHECK) ||
        FIELD(Word, manager, 0) != base + SWAP_EFFECT_MANAGER_VTABLE)
        return;
    if (FIELD(Word, base, SWAP_EFFECT_RELEASE) != 0xe92d4070u ||
        FIELD(Word, base, SWAP_EFFECT_RELEASE + 4) != 0xe1a05001u)
        return;
    Word handle = ((Word (*)(Word, Word))(uintptr_t)(base + SWAP_EFFECT_ACQUIRE))
        (manager, swap_veil_pel);
    if (!handle) return;
    Word handles = FIELD(Word, manager, 0x64);
    if (!handles || (handle - handles) & 7u) return;
    swap_veil_index = (handle - handles) / 8;
    swap_veil_manager = manager;
    swap_veil_handle = handle;
    if (!swap_veil_owned()) {
        ((void (*)(Word, Word))(uintptr_t)(base + SWAP_EFFECT_RELEASE))
            (manager, swap_veil_handle);
        swap_veil_handle = 0;
        swap_veil_manager = 0;
        swap_veil_index = 0;
        return;
    }
    forge_log(1, "[rise-lance] swap FX ready");
}

static void swap_fx_preload(void)
{
    unsigned stage = swap_quest_stage();
    if (stage != 1 && stage != 2) return;
    swap_audio_load_step();
    swap_veil_load_step();
}

static void swap_audio_reset(void)
{
    swap_audio.actor = 0;
    swap_audio.move = NONE;
    swap_audio.cursor = 0;
    swap_extra.actor = 0;
    swap_extra.area = 0;
    swap_extra.active = false;
    swap_extra.pending_end = false;
    swap_extra.elapsed = 0.f;
}

static void swap_audio_tick(Word actor, enum Move move, float frame)
{
    const RiseSoundCue *cues = 0;
    const unsigned short *offsets = 0;
    unsigned slot = 0;
    if (move == SWAP_DRAWN || move == SWAP_SHEATHED || move == SWAP_SPRINT) {
        cues = rise_scroll_sound_cues;
        offsets = rise_scroll_sound_offsets;
        slot = (unsigned)move - (unsigned)SWAP_DRAWN;
    } else if (is_swap_evade(move)) {
        cues = rise_scroll_evade_sound_cues;
        offsets = rise_scroll_evade_sound_offsets;
        slot = (unsigned)move - (unsigned)SWAP_EVADE_F;
    } else if (move == SWAP_UPPER || move == SWAP_SPIRIT) {
        cues = rise_scroll_follow_sound_cues;
        offsets = rise_scroll_follow_sound_offsets;
        slot = (unsigned)move - (unsigned)SWAP_UPPER;
    } else {
        swap_audio.actor = 0;
        return;
    }
    if (swap_audio.actor != actor || swap_audio.move != move) {
        swap_audio.actor = actor;
        swap_audio.move = move;
        swap_audio.cursor = offsets[slot];
        forge_log(1, "[rise-lance] swap audio start move=%u frame=%u",
            (unsigned)move, (unsigned)frame);
    }
    Word sound_manager = FIELD(Word, base, SWAP_SOUND_MANAGER);
    if (!sound_manager || !swap_audio_request) {
        if (!swap_audio_manager_warned) {
            swap_audio_manager_warned = true;
            forge_log(3, "[rise-lance] swap sound manager not ready: manager=0x%08x request=0x%08x",
                sound_manager, swap_audio_request);
        }
        return;
    }
    unsigned end = offsets[slot + 1];
    float point[4];
    point[0] = FIELD(float, actor, 0x40);
    point[1] = FIELD(float, actor, 0x44) + 80.f;
    point[2] = FIELD(float, actor, 0x48);
    point[3] = 0.f;
    while (swap_audio.cursor < end && frame >= cues[swap_audio.cursor].frame) {
        const RiseSoundCue *cue = cues + swap_audio.cursor;
        unsigned r = swap_audio.rng;
        if (!r) r = 0x9e3779b9u;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        swap_audio.rng = r;
        unsigned count = cue->count ? cue->count : 1;
        unsigned selection = cue->first + r % count;
        unsigned bus = FIELD(uint8_t, actor, 0x111a) ? 13u : 12u;
        ((void (*)(void *, unsigned, void *, unsigned, void *, const float *, void *))
            (uintptr_t)(base + SWAP_SOUND_PLAY))
            ((void *)(uintptr_t)sound_manager, bus,
             (void *)(uintptr_t)swap_audio_request, selection,
             (void *)(uintptr_t)actor, point, (void *)(uintptr_t)actor);
        forge_log(1, "[rise-lance] swap audio cue move=%u frame=%u selection=%u bus=%u",
            (unsigned)move, (unsigned)frame, selection, bus);
        ++swap_audio.cursor;
    }
}

static bool swap_extra_play(Word actor, unsigned selection)
{
    Word sound_manager = FIELD(Word, base, SWAP_SOUND_MANAGER);
    if (!sound_manager || !swap_audio_extra_request) return false;
    float point[4];
    point[0] = FIELD(float, actor, 0x40);
    point[1] = FIELD(float, actor, 0x44) + 80.f;
    point[2] = FIELD(float, actor, 0x48);
    point[3] = 0.f;
    unsigned bus = FIELD(uint8_t, actor, 0x111a) ? 13u : 12u;
    ((void (*)(void *, unsigned, void *, unsigned, void *, const float *, void *))
        (uintptr_t)(base + SWAP_SOUND_PLAY))
        ((void *)(uintptr_t)sound_manager, bus,
         (void *)(uintptr_t)swap_audio_extra_request, selection,
         (void *)(uintptr_t)actor, point, (void *)(uintptr_t)actor);
    forge_log(1, "[rise-lance] swap extra audio selection=%u bus=%u",
        selection, bus);
    return true;
}

/* The stock swap start/end live in the extra bank, not the compact core. */
static void swap_extra_begin(Word actor)
{
    swap_extra.actor = actor;
    swap_extra.area = FIELD(uint8_t, actor, 0x1054);
    swap_extra.active = true;
    swap_extra.pending_end = true;
    swap_extra.elapsed = 0.f;
    swap_extra_play(actor, SWAP_SE_EXTRA_START);
}

static bool swap_cog_point(Word actor, float *point)
{
    Word vtable = FIELD(Word, actor, 0);
    if (!vtable) return false;
    Call joint = (Call)(uintptr_t)FIELD(Word, vtable, 0xd0);
    Word matrix = joint(actor, 0, 0, 0);
    if (!matrix) return false;
    point[0] = FIELD(float, matrix, 48);
    point[1] = FIELD(float, matrix, 52) + 10.f;
    point[2] = FIELD(float, matrix, 56);
    return true;
}

static void swap_emit_body(Word actor, unsigned uid, const float *point, unsigned heading)
{
    if (!uid || !swap_veil_owned()) return;
    Word manager = FIELD(Word, base, SWAP_EFFECT_MANAGER);
    if (!manager || manager != swap_veil_manager) return;
    if (*((volatile Word *)(uintptr_t)(base + SWAP_EFFECT_LIVE)) >= SWAP_EFFECT_LIVE_LIMIT)
        return;
    unsigned char request[0x110] __attribute__((aligned(16)));
    ((void (*)(void *))(uintptr_t)(base + SWAP_EFFECT_REQUEST_BEGIN))(request);
    FIELD(Word, request, 20) |= 3u;
    for (unsigned k = 0; k < 3; ++k) FIELD(float, request, 32 + 4 * k) = point[k];
    FIELD(Word, request, 44) = 0;
    FIELD(float, request, 48) = 0.f;
    FIELD(float, request, 52) = (float)heading * (360.f / 65536.f);
    FIELD(float, request, 56) = uid == 0x700a ? -90.f : 0.f;
    Word vtable = FIELD(Word, actor, 0);
    if (vtable) {
        typedef Word (*Emit)(Word, Word, Word, Word, Word, Word);
        Emit emit = (Emit)(uintptr_t)FIELD(Word, vtable, 0x138);
        emit(actor, swap_veil_handle, 2, uid, (Word)(uintptr_t)request,
             FIELD(Word, actor, 0x3310));
    }
    ((void (*)(void *))(uintptr_t)(base + SWAP_EFFECT_REQUEST_END))(request);
}

static void swap_veil_emit_tick(Word actor, unsigned tick)
{
    if (tick >= 48) return;
    float point[3];
    if (!swap_cog_point(actor, point)) return;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned uid = swap_veil_layers[tick][i];
        if (uid) swap_emit_body(actor, uid, point, 0);
    }
    if (tick < 22) {
        unsigned accent = (swap_veil.blue ? 0x6b00u : 0x6b20u) + tick;
        swap_emit_body(actor, accent, point, 0);
    }
}

static void swap_veil_reset(void)
{
    swap_veil.started = false;
    swap_veil.active = false;
    swap_veil.actor = 0;
    swap_veil.next = 0;
    swap_veil.elapsed = 0.f;
}

static void swap_veil_tick(Word actor, enum Move move, float frame)
{
    if (!swap_is_start_move(move) || swap_veil.started || frame < 40.f) return;
    if (!swap_veil_handle) return;
    swap_veil.started = true;
    swap_veil.active = true;
    swap_veil.actor = actor;
    swap_veil.elapsed = 0.f;
    swap_veil.next = 1;
    swap_veil.blue = active_book;
    swap_veil_emit_tick(actor, 0);
    forge_log(1, "[rise-lance] swap veil start move=%u page=%s frame=%u",
        (unsigned)move, swap_veil.blue ? "BLUE" : "RED", (unsigned)frame);
}

static void swap_veil_update(float dt)
{
    if (!swap_veil.active) return;
    Word actor = swap_veil.actor;
    if (!actor || actor != bound_actor || FIELD(int16_t, actor, 0x13d6) <= 0) {
        swap_veil.active = false;
        return;
    }
    if (!(dt > 0.f) || dt > 0.25f) dt = 1.f / 60.f;
    swap_veil.elapsed += dt;
    while (swap_veil.next < 48 && swap_veil.elapsed * 60.f >= (float)swap_veil.next) {
        swap_veil_emit_tick(actor, swap_veil.next);
        ++swap_veil.next;
    }
    if (swap_veil.next >= 48) swap_veil.active = false;
}
