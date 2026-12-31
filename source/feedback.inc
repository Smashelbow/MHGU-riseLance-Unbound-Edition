/* Use the original Lance charge effects and weapon sounds. */
enum { FX_GUARD, FX_CHARGE, LANCE_CHARGE_RED = 500, LANCE_CHARGE_ORANGE = 501,
       VALOR_GUARD_FLASH = 520, VALOR_GUARD_SOUND = 81,
       CHARGE_FLASH_FRAMES = 24, CHARGE_FADE_FRAMES = 12, GUARD_CHARGE_YELLOW_FRAME = 36,
       LANCE_MEDIUM_SHAKE = 12, LANCE_THRUST_SHAKE = 13,
       LANCE_LIGHT_SHAKE = 25, EFFECT_MANAGER = 0x18509e8 };
static Word guard_sound_archive, guard_sound_request;
static Word armor_step_archive, armor_step_request;
static Word rise_audio_archive, rise_audio_request, rise_audio_fx_request;
static bool guard_sound_missing_logged;
static bool armor_step_missing_logged;
static bool rise_audio_missing_logged;
static bool rise_audio_entries_logged;
static unsigned rise_audio_rng;
static struct {
    Word actor, manager, proof;
    uint8_t area;
    float left;
} charge_flash;
static Word guard_charge_actor, guard_charge_proof, guard_charge_manager;
static uint16_t guard_charge_uid;
static uint8_t guard_charge_area;
static float guard_charge_left;
static Word guard_charge_done_actor;
static uint16_t guard_charge_done_uid;
static Call native_charge_sprite, native_charge_model;

static Word pending_flash_actor;
static unsigned pending_flash_mode;

static bool lance_fx_path(Word object, const char *expected)
{
    const char *name = (const char *)(uintptr_t)(object + 8);
    for (unsigned i = 0; i < 64; ++i) {
        char c = name[i] == '\\' ? '/' : name[i];
        if (c != expected[i]) return false;
        if (!c) return true;
    }
    return false;
}

static bool lance_fx_path_prefix(Word object, const char *prefix)
{
    const char *name = (const char *)(uintptr_t)(object + 8);
    for (unsigned i = 0; i < 64; ++i) {
        char c = name[i] == '\\' ? '/' : name[i];
        if (!prefix[i]) return true;
        if (c != prefix[i]) return false;
    }
    return false;
}

static Word load_lance_archive(Word *archive, const char *name)
{
    if (!*archive) {
        Word resources = FIELD(Word, base, RESOURCE_MANAGER);
        if (!resources) return 0;
        typedef Word (*Load)(Word, Word, const char *, unsigned);
        Load load = (Load)(uintptr_t)FIELD(Word, FIELD(Word, resources, 0), 0x30);
        *archive = load(resources, base + ARC_TYPE, name, 1);
    }
    return *archive;
}

static Word lance_archive_member(Word archive, Word vtable, const char *name)
{
    if (!archive || (FIELD(uint8_t, archive, 0x50) & 0x51) != 1) return 0;
    Word objects = FIELD(Word, archive, 0x64);
    if (!objects) return 0;
    for (unsigned i = 0; i < FIELD(Word, archive, 0x68); ++i) {
        Word object = FIELD(Word, objects, 4 * i);
        if (object && (FIELD(uint8_t, object, 0x50) & 0x51) == 1 &&
            (!vtable || FIELD(Word, object, 0) == base + vtable) && lance_fx_path(object, name))
            return object;
    }
    return 0;
}

static Word lance_spawn_fx(Word actor, unsigned uid)
{
    Word handle = FIELD(Word, actor, 0x3304);
    if (!handle) return 0;
    uint8_t storage[0x110] __attribute__((aligned(16)));
    Word request = (Word)(uintptr_t)storage;
    call(0x40b10, request, 0, 0, 0);
    FIELD(Word, request, 8) = 2;
    Word table = FIELD(Word, actor, 0);
    FIELD(Word, request, 0x1c) |= 2;
    FIELD(Word, request, 0xd0) = ((Call)(uintptr_t)FIELD(Word, table, 0x130))(actor, 0, 0, 0);
    typedef Word (*Spawn)(Word, Word, Word, Word, Word, Word);
    Word proof = ((Spawn)(uintptr_t)FIELD(Word, table, 0x138))(
        actor, handle, 2, uid, request, 0);
    call(0x40b50, request, 0, 0, 0);
    return proof;
}

static void lance_charge_flash(Word actor)
{
    /* 2.0.230: charge now flashes at 1/3, 2/3 and full.  End the previous
     * flash before spawning the next so its proof cannot be lost. */
    if (charge_flash.proof && charge_flash.actor == actor &&
        charge_flash.manager == FIELD(Word, base, EFFECT_MANAGER) &&
        charge_flash.area == FIELD(uint8_t, actor, 0x1054) &&
        FIELD(Word, charge_flash.proof, 0) == base + 0x1731578) {
        call(0x32a400, charge_flash.proof, 1, 0, 0);
        charge_flash.proof = 0;
    }
    // w03_000 group 2 UID 501 shares the Hammer's cm001_500 orange group.
    charge_flash.proof = lance_spawn_fx(actor, LANCE_CHARGE_ORANGE);
    charge_flash.actor = actor;
    charge_flash.manager = FIELD(Word, base, EFFECT_MANAGER);
    charge_flash.area = FIELD(uint8_t, actor, 0x1054);
    charge_flash.left = CHARGE_FLASH_FRAMES;
}

static void update_charge_flash(Word actor, float step)
{
    Word proof = charge_flash.proof;
    if (!proof) return;
    if (!actor || actor != charge_flash.actor || charge_flash.manager != FIELD(Word, base, EFFECT_MANAGER) ||
        charge_flash.area != FIELD(uint8_t, actor, 0x1054)) {
        charge_flash.proof = 0;
        return;
    }
    if ((charge_flash.left -= step) > 0.f) return;
    charge_flash.proof = 0;
    if (FIELD(Word, proof, 0) == base + 0x1731578)
        call(0x32a400, proof, 1, 0, 0);
}

/* Type-0 sprites and type-5 models take the native draw opacity in r2. */
static Word charge_draw_opacity(Word generator, Word opacity)
{
    Word proof = charge_flash.proof;
    if (proof && charge_flash.left < CHARGE_FADE_FRAMES &&
        charge_flash.manager == FIELD(Word, base, EFFECT_MANAGER) &&
        FIELD(Word, proof, 0) == base + 0x1731578 &&
        FIELD(Word, generator, 8) == FIELD(Word, proof, 0x150))
        return (Word)(opacity * (charge_flash.left / CHARGE_FADE_FRAMES));
    return opacity;
}

static Word draw_charge_sprite(Word generator, Word render, Word opacity, Word output)
{
    return native_charge_sprite(generator, render,
        FIELD(uint8_t, generator, 0x46) == 0 ? charge_draw_opacity(generator, opacity) : opacity,
        output);
}

static Word draw_charge_model(Word generator, Word render, Word opacity, Word output)
{
    return native_charge_model(generator, render,
        FIELD(uint8_t, generator, 0x46) == 5 ? charge_draw_opacity(generator, opacity) : opacity,
        output);
}

static void update_guard_charge_flash(Word actor, float step)
{
    Word manager = FIELD(Word, base, EFFECT_MANAGER);
    unsigned area = actor ? FIELD(uint8_t, actor, 0x1054) : 0;
    unsigned uid = 0;
    if (actor && ground.actor == actor) {
        if (ground.move == COUNTER)
            uid = FIELD(float, actor, MOTION_FRAME) < GUARD_CHARGE_YELLOW_FRAME ?
                LANCE_CHARGE_RED : LANCE_CHARGE_ORANGE;
        else if (ground.move == POWER_START || ground.move == POWER_LOOP ||
                 ground.move == POWER_LEFT || ground.move == POWER_RIGHT)
            uid = LANCE_CHARGE_ORANGE;
    }
    if (guard_charge_proof && (uid != guard_charge_uid || actor != guard_charge_actor ||
        manager != guard_charge_manager || area != guard_charge_area)) {
        if (actor && actor == guard_charge_actor && manager == guard_charge_manager &&
            area == guard_charge_area && FIELD(Word, guard_charge_proof, 0) == base + 0x1731578)
            call(0x32a400, guard_charge_proof, 0, 0, 0);
        guard_charge_proof = 0;
        guard_charge_left = 0.f;
    }
    if (!uid || !manager) {
        guard_charge_left = 0.f;
        guard_charge_done_actor = 0;
        guard_charge_done_uid = 0;
        return;
    }
    if (!guard_charge_proof &&
        !(guard_charge_done_actor == actor && guard_charge_done_uid == uid)) {
        guard_charge_proof = lance_spawn_fx(actor, uid);
        guard_charge_actor = actor;
        guard_charge_manager = manager;
        guard_charge_area = area;
        guard_charge_uid = uid;
        guard_charge_left = (float)GUARD_CHARGE_YELLOW_FRAME;
    }
    if (guard_charge_proof && guard_charge_left > 0.f) {
        guard_charge_left -= step;
        if (guard_charge_left <= 0.f) {
            if (FIELD(Word, guard_charge_proof, 0) == base + 0x1731578)
                call(0x32a400, guard_charge_proof, 1, 0, 0);
            forge_log(1, "[rise-lance] guard charge flash one-shot ended: uid=%u",
                guard_charge_uid);
            guard_charge_proof = 0;
            guard_charge_left = 0.f;
            guard_charge_done_actor = actor;
            guard_charge_done_uid = uid;
        }
    }
}

/* Play a GU sound-request element through the same engine path used by the
 * upstream Valor guard effect. Requests are plain SRQR resources, so the
 * material/armor archives can be reused without touching riseTachi. */
static bool lance_sound_cue(Word actor, Word *archive, Word *request,
                            const char *arc_path, const char *sound_path,
                            unsigned selection, const char *tag)
{
    if (!actor) return false;
    if (!*archive) load_lance_archive(archive, arc_path);
    if (!*request)
        *request = lance_archive_member(*archive, SWAP_SOUND_VTABLE, sound_path);
    Word manager = FIELD(Word, base, 0x1896f5c);
    if (!manager || !*request) return false;
    float point[4] = {FIELD(float, actor, 0x40), FIELD(float, actor, 0x44),
                      FIELD(float, actor, 0x48), 0.f};
    point[1] += 80.f;
    unsigned channel = FIELD(uint8_t, actor, 0x111a) ? 13 : 12;
    typedef void (*Play)(Word, unsigned, Word, unsigned, Word, const float *, Word);
    ((Play)(uintptr_t)(base + 0x4ee980))(manager, channel, *request, selection,
                                      actor, point, actor);
    forge_log(1, "[rise-lance] %s sound selection=%u channel=%u", tag, selection, channel);
    return true;
}

static bool lance_play_guard_sound(Word actor)
{
    // Valor LS success uses w07_000 group 2 UID 520. w03_000 has the identical GU binding.
    bool played = lance_sound_cue(actor, &guard_sound_archive, &guard_sound_request,
        "arc/weapon/w07/snd/mat", "sound/se/pl/wp/swo/com/snd_wp_swo_com",
        VALOR_GUARD_SOUND, "guard");
    if (!played && !guard_sound_missing_logged) {
        guard_sound_missing_logged = true;
        forge_log(3, "[rise-lance] guard sound unavailable: manager=0x%08x request=0x%08x",
            FIELD(Word, base, 0x1896f5c), guard_sound_request);
    }
    return played;
}

static bool lance_play_armor_step(Word actor)
{
    bool played = lance_sound_cue(actor, &armor_step_archive, &armor_step_request,
        "arc/player/com/arm/04", "sound/se/pl/arm/snd_pl_arm_04", 1, "armor step");
    if (!played && !armor_step_missing_logged) {
        armor_step_missing_logged = true;
        forge_log(3, "[rise-lance] armor step sound unavailable: manager=0x%08x request=0x%08x",
            FIELD(Word, base, 0x1896f5c), armor_step_request);
    }
    return played;
}

static unsigned lance_rise_variant(unsigned first, unsigned count)
{
    unsigned r = rise_audio_rng;
    if (!r) r = 0x9e3779b9u;
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    rise_audio_rng = r;
    return first + r % count;
}

static unsigned rise_audio_wave_count(Word archive)
{
    if (!archive || (FIELD(uint8_t, archive, 0x50) & 0x51) != 1) return 0;
    unsigned wavs = 0;
    Word objects = FIELD(Word, archive, 0x64);
    unsigned count = FIELD(Word, archive, 0x68);
    for (unsigned i = 0; objects && i < count; ++i) {
        Word child = FIELD(Word, objects, 4 * i);
        if (child && lance_fx_path_prefix(child,
            "sound/se/forge/rise_lan/wav/w")) ++wavs;
    }
    return wavs;
}

static bool lance_play_rise_request(Word actor, Word *request, const char *sound_path,
                                    unsigned first, unsigned count, const char *tag)
{
    /* Selections 5..8 only exist in the 2.0.66+ Rise audio ARC (11 entries).
     * If the device still has the older 5-WAV ARC, requesting them is silent;
     * fall back to the GU guard/step cue instead of pretending it played. */
    if (first + count > 5) {
        Word archive = rise_audio_archive;
        if (!archive) {
            load_lance_archive(&rise_audio_archive,
                               "arc/forge/rise_lance_rise_audio");
            archive = rise_audio_archive;
        }
        if (!archive || (FIELD(uint8_t, archive, 0x50) & 0x51) != 1)
            return false;
        unsigned wavs = rise_audio_wave_count(archive);
        /* Selections 9..11 are the 2.0.68 Rise EPV effect layers: the
         * 11-WAV ARC still supports guard selections 5..8, so only the new
         * effect selections demand the 12-WAV layout. */
        unsigned need = first + count > 9 ? 12 : 9;
        if (wavs < need) {
            static bool stale_logged;
            if (!stale_logged) {
                stale_logged = true;
                forge_log(3, "[rise-lance] rise audio arc is stale: wavs=%u (need %u for selections 5..11); replace rise_lance_rise_audio.arc",
                    wavs, need);
            }
            return false;
        }
    }
    bool played = lance_sound_cue(actor, &rise_audio_archive, request,
        "arc/forge/rise_lance_rise_audio", sound_path,
        lance_rise_variant(first, count), tag);
    if (!played && !rise_audio_missing_logged) {
        rise_audio_missing_logged = true;
        forge_log(3, "[rise-lance] rise audio unavailable: manager=0x%08x archive=0x%08x request=0x%08x",
            FIELD(Word, base, 0x1896f5c), rise_audio_archive, *request);
    }
    return played;
}

static bool lance_play_rise_cue(Word actor, unsigned first, unsigned count,
                                const char *tag)
{
    return lance_play_rise_request(actor, &rise_audio_request,
        "sound/se/forge/rise_lan/snd_lan", first, count, tag);
}

/* 2.0.69: the equipment layer and the EPV effect layer are queued in the same
 * frame.  The GU PlaySoundRequest path consumes one SRQR selection per call/
 * frame, so a second call on the same request used to overwrite the first.
 * Keep a separate SRQR+bank pair (snd_lan_fx) for the EPV effect layer. */
static bool lance_play_rise_fx_cue(Word actor, unsigned first, unsigned count,
                                   const char *tag)
{
    return lance_play_rise_request(actor, &rise_audio_fx_request,
        "sound/se/forge/rise_lan/snd_lan_fx", first, count, tag);
}

static void update_lance_attack_sound(Word actor, float frame)
{
    enum { THRUST, SWING, STRONG_THRUST, SHIELD_SWING, ARMOR_STEP };
    static const struct { uint8_t first, second, kind; } cues[] = {
        [MID] = {20, 0, THRUST}, [HIGH] = {14, 0, THRUST}, [GUARD_POKE] = {5, 0, THRUST},
        [LEAP] = {24, 0, STRONG_THRUST}, [SWEEP] = {20, 0, SWING},
        [BASH] = {8, 0, SHIELD_SWING}, [TACKLE] = {8, 0, SHIELD_SWING},
        [DASH_F] = {1, 0, ARMOR_STEP}, [DASH_L] = {1, 0, ARMOR_STEP},
        [DASH_R] = {1, 0, ARMOR_STEP}, [DASH_B] = {1, 0, ARMOR_STEP},
        [COUNTER_THRUST] = {22, 0, STRONG_THRUST}, [COUNTER_WEAK] = {14, 0, THRUST},
        [RUN_DOUBLE] = {7, 27, STRONG_THRUST}, [TURN_SWEEP] = {24, 0, SWING}, [CROSS] = {14, 47, SWING},
        [SHIELD_THRUST] = {8, 0, STRONG_THRUST}, [SHIELD_BASH] = {9, 0, SHIELD_SWING},
        [ANCHOR_THRUST] = {ANCHOR_STRIKE_START, 0, STRONG_THRUST},
        [SPIRAL] = {SPIRAL_FIRST_LUNGE, 0, STRONG_THRUST},
        [SPIRAL_SECOND] = {SPIRAL_SECOND_LUNGE, 0, STRONG_THRUST}, [SPIRAL_FINISH] = {24, 0, STRONG_THRUST},
        [SKY_UP] = {1, 0, STRONG_THRUST}, [SKY_DOWN] = {9, 0, STRONG_THRUST},
    };
    unsigned move = ground.move;
    /* 2.0.208 (log137): skipping only the mod's swing cue was not enough;
     * the native action still played its own weapon sound.  Keep the mute
     * armed through the first follow-up thrust (the engine hook below also
     * drops its native PlayWeaponSound calls).  The animation and all later
     * attacks keep their sounds. */
    if (charge_jump_mute_sound_actor == actor) {
        if (move == MID || move == HIGH) {
            unsigned at = cues[move].first;
            if (frame >= (float)at) {
                if (ground.sound_cue < 2) {
                    ground.sound_cue = 2;
                    forge_log(1, "[rise-lance] charge jump landing follow-up sound muted: move=%u frame=%.1f",
                        move, (double)frame);
                }
                if (frame >= (float)at + 15.f) {
                    charge_jump_mute_sound_actor = 0;
                    charge_jump_mute_sound_ttl = 0;
                }
                return;
            }
            return;
        }
        if (move != LAND_THRUST) {
            charge_jump_mute_sound_actor = 0;
            charge_jump_mute_sound_ttl = 0;
        }
    }
    /* 2.0.66: the imported Rise counter-guard and power-guard motions have
     * no native animation sound events in the GU preview bank, so play the
     * authored SoundTriggerTrack events from the Switch 16.0.1
     * plw_Lance_100.motlist.484 with the private Rise WEM bank:
     *   COUNTER (Rise MOT 104):    F21 0x3bf5a58b (guard raise),
     *                              F40 0x4ad282a6 (guard settle),
     *                              F48 0x60b3ce7d (step)
     *   POWER_START (MOT 107):     F18 0x60b3ce7d (step),
     *                              F20 0x4ad282a6 (guard settle)
     * ARC selections: 5/6 = guard raise (2 variants), 7/8 = guard settle
     * (2 variants), 2/3/4 = step (3 variants, shared with DASH_F).
     * 2.0.68 adds the separate Rise EPV effect layer on top of them:
     *   selection 9 = counter/power guard raise FX,
     *   selection 10 = shield impact FX, selection 11 = dash FX.
     * 2.0.69: guard FX moves to F5 (with the 5-frame guard chord grace it is
     * ~0.2 s after pressing ZR+A/B); the equipment layer keeps the Rise MOT
     * frames.  SHIELD_RUN uses its own MOT 151 events, not the shield impact:
     *   F11 0x60b3ce7d (step), F24 0x3bf5a58b (guard/shield sound). */
    if (move == COUNTER) {
        if (ground.fx_cue == 0 && frame >= 5.f) {
            ++ground.fx_cue;
            lance_play_rise_fx_cue(actor, 9, 1, "counter guard FX");
        }
        if (ground.sound_cue == 0 && frame >= 21.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 5, 2, "counter guard raise"))
                lance_play_guard_sound(actor);
        }
        if (ground.sound_cue == 1 && frame >= 40.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 7, 2, "counter guard settle"))
                lance_play_guard_sound(actor);
        }
        if (ground.sound_cue == 2 && frame >= 48.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 2, 3, "counter guard step"))
                lance_play_armor_step(actor);
        }
        return;
    }
    if (move == POWER_START) {
        if (ground.fx_cue == 0 && frame >= 5.f) {
            ++ground.fx_cue;
            lance_play_rise_fx_cue(actor, 9, 1, "power guard FX");
        }
        if (ground.sound_cue == 0 && frame >= 18.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 2, 3, "power guard step"))
                lance_play_armor_step(actor);
        }
        if (ground.sound_cue == 1 && frame >= 20.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 7, 2, "power guard settle"))
                lance_play_guard_sound(actor);
        }
        return;
    }
    if (move == SHIELD_RUN) {
        /* 2.0.69: Rise Shield Charge MOT 151 carries its own events:
         *   F11 0x60b3ce7d (step: WEM 466771053/412887238/858686852)
         *   F24 0x3bf5a58b (guard/shield sound: WEM 648537997/482157173)
         * The old shared SHIELD_SWING path used the SHIELD_BASH impact
         * (0x3d2c0cd9) at F11; that is the sharper-than-original sound.
         * 2.0.70: layer the Rise EPV dash/speed-up sound (selection 11,
         * WEM 607411563) from F1 on top of the equipment layer. */
        if (ground.fx_cue == 0 && frame >= 1.f) {
            ++ground.fx_cue;
            lance_play_rise_fx_cue(actor, 11, 1, "shield charge FX");
        }
        if (ground.sound_cue == 0 && frame >= 11.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 2, 3, "shield charge step"))
                lance_play_armor_step(actor);
        }
        if (ground.sound_cue == 1 && frame >= 24.f) {
            ++ground.sound_cue;
            if (!lance_play_rise_cue(actor, 5, 2, "shield charge guard"))
                lance_play_guard_sound(actor);
        }
        return;
    }
    if (move >= sizeof cues / sizeof *cues || ground.sound_cue >= 2) return;
    unsigned at = ground.sound_cue ? cues[move].second : cues[move].first;
    if (!at || frame < at) return;
    Word manager = FIELD(Word, base, 0x1896f5c);
    if (!manager) return;
    ++ground.sound_cue;

    /* w03 MSS 0x66 routes to the equipped lance or its material bank.
     * 0x64 adds the original matching thrust or sweep air sound. */
    typedef Word (*PlayWeaponSound)(Word, Word, Word, Word, Word, Word, int);
    PlayWeaponSound play = (PlayWeaponSound)(uintptr_t)(base + 0x4f0be8);
    unsigned kind = cues[move].kind;

    /* 2.0.68: add the Rise EPV effect layer at the same cue point.  The
     * equipment/step cue below is still played; these selections are a
     * separate, brighter signal (shield crack or dash wind) from the rise
     * EPV media bank. */
    if (kind == SHIELD_SWING)
        lance_play_rise_fx_cue(actor, 10, 1, "shield FX");
    else if (kind == ARMOR_STEP)
        lance_play_rise_fx_cue(actor, 11, 1, "dash FX");

    if (kind == SHIELD_SWING)
        forge_log(1, "[rise-lance] shield swing sound request move=%u frame=%u",
            move, (unsigned)frame);
    if (kind == SHIELD_SWING) {
        /* Rise SHIELD_BASH motion 155 frame 25 (Wwise event 0x3d2c0cd9):
         * two real shield-impact variants from oneoff_110. GU's Valor guard
         * clamp stays as the fallback if the private ARC is unavailable. */
        if (lance_play_rise_cue(actor, 0, 2, "rise shield")) return;
        if (lance_play_guard_sound(actor)) return;
        play(manager, actor, 91, 6, 2, 4, 0);
    } else if (kind == ARMOR_STEP) {
        /* Rise guard-dash DASH_F motion 441 frame 32 (event 0xa7f10d05):
         * three random step variants from oneoff_110. Fall back to the GU
         * armor footstep request, then the native weapon call. */
        if (lance_play_rise_cue(actor, 2, 3, "rise step")) return;
        if (lance_play_armor_step(actor)) return;
        play(manager, actor, 91, 6, 2, 4, 0);
    } else {
        play(manager, actor, kind == SWING ? 6 : 1, 2, 3, 4, 1);
        play(manager, actor, kind == THRUST ? 160 : 162, kind == SWING ? 19 : 16, 0, 0, -1);
    }
}

static void lance_guard_flash(Word actor)
{
    // Valor LS success uses w07_000 group 2 UID 520. w03_000 has the identical GU binding.
    lance_spawn_fx(actor, VALOR_GUARD_FLASH);
    lance_play_guard_sound(actor);
}

static void install_lance_feedback(void)
{
    const struct { Word entry, compare; Call draw; Call *native; } charge_draws[] = {
        {0xa7b580, 0xe3530018, draw_charge_sprite, &native_charge_sprite},
        {0xa956d8, 0xe353001e, draw_charge_model, &native_charge_model},
    };
    for (unsigned i = 0; i < sizeof charge_draws / sizeof *charge_draws; ++i) {
        Word entry = base + charge_draws[i].entry;
        Word first = FIELD(Word, entry, 0);
        Word second = FIELD(Word, entry, 4);
        if ((first == 0xe5d03046 && second == charge_draws[i].compare) ||
            (first == 0xe51ff004 && second))
            forge_hook_create((void *)(uintptr_t)entry, (void *)charge_draws[i].draw,
                              (void **)charge_draws[i].native);
    }
}

static void update_lance_feedback(Word actor)
{
    static bool installed_feedback;
    if (actor && !installed_feedback) {
        install_lance_feedback();
        installed_feedback = true;
    }
    if (actor) {
        load_lance_archive(&guard_sound_archive, "arc/weapon/w07/snd/mat");
        load_lance_archive(&armor_step_archive, "arc/player/com/arm/04");
        load_lance_archive(&rise_audio_archive, "arc/forge/rise_lance_rise_audio");
        if (rise_audio_archive && !rise_audio_entries_logged &&
            (FIELD(uint8_t, rise_audio_archive, 0x50) & 0x51) == 1) {
            rise_audio_entries_logged = true;
            forge_log(1, "[rise-lance] rise audio archive entries=%u wavs=%u",
                FIELD(Word, rise_audio_archive, 0x68),
                rise_audio_wave_count(rise_audio_archive));
        }
    }
    float step = actor ? FIELD(float, actor, 28) : 1.f;
    update_charge_flash(actor, step);
    update_guard_charge_flash(actor, step);
    if (pending_flash_actor) {
        if (pending_flash_actor == actor) {
            if (pending_flash_mode == FX_GUARD) lance_guard_flash(actor);
            else lance_charge_flash(actor);
        }
        pending_flash_actor = 0;
    }
}
