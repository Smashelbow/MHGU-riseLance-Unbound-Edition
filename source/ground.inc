#include "ground_motion_ids.h"
#include "swap_motion_ids.h"

typedef Word (__attribute__((pcs("aapcs-vfp"))) *PlayMotion)(
    Word, Word, Word, Word, float, float, float);
typedef void (__attribute__((pcs("aapcs-vfp"))) *SpendStamina)(Word, Word, float);
typedef struct {
    void *address;
    Word length;
    const void *data, *original;
    bool enabled;
} Patch;
extern Patch forge_patch_create(void *, const void *, Word, Word);
extern void forge_patch_enable(Patch *);
extern void forge_patch_disable(Patch *);
extern void forge_patch_destroy(Patch *);
extern bool forge_graphics_isMenuOpen(void);

enum {
    ACTION_GROUP = 0x2506, ACTION_NO = 0x250a, PHYSICS_MODE = 0x2505,
    DRAWN = 0x2749, HEADING = 0xfec, TARGET_HEADING = 0x14a0,
    MOTION = 0x4b4, HDP_MOTION_FRAME = 0x4fc, MOTION_FRAME = 0x500, ACTION_FLAGS = 0x2510,
    POSITION_X = 0x40, POSITION_Y = 0x44, POSITION_Z = 0x48,
    FLOOR_Y = 0x10f0, VELOCITY = 0x1010, JUMP_FLAG = 0x2ed3, ROLL_AREA = 0x1054,
    MOTION_RATE = 0x50c, PLAYER_MOTION_RATE = 0x14b0, WALK_RATE_SCALE = 0x273c,
    GUARD_FLAG = 0x10, ARMOR_FLAG = 0x80000000u,
    /* 2.0.182: native invulnerability countdown in frames (same field as
     * riseTachi's SetInvulnerability / ROLL_INVULNERABILITY at +0x2b40). */
    INVULNERABILITY_TIME = 0x2b40,
    BUTTONS_HELD = 0x13fc, BUTTONS_PRESSED = 0x1404, STICK_MAGNITUDE = 0x1410,
    HUNTER_X = 0x20, HUNTER_A = 0x100, HUNTER_B = 0x80, HUNTER_Y = 0x10,
    HUNTER_R = 0x40, HUNTER_ZL = 0x200, HUNTER_ZR = 0x800, HUNTER_L = 0x400,
    HUNTER_SPECIAL = 0x4000, HUNTER_WEAPON_R = 0x8000,
    PAD_SINGLETON = 0x2126888, PAD_HELD = 0x1d0, PAD_L = 0x100,
    QUEST_PAD = 0x188c670, QUEST_BUTTONS = 0x6b98, AIR_STATE = 0x2514,
    PAD_ZL = 0x400,
    ATTACK_WORK = 0x3020, HIT_ENABLE = 0x3025,
    HIT_FLAGS = 0x3050, HIT_ID = 0x3054, HIT_ART = ATTACK_WORK + 0x9c, HIT_MV = 0x3058, HIT_REACTION = 0x305a, HIT_TARGET = 0x30d0,
    AERIAL_LANCE_REACTION = 0x24,
    HIT_NO_SHARPNESS = 0x08000000, ENEMY_MANAGER = 0x1851fe0, COLLISION_MANAGER = 0x1857830,
    SHARPNESS_DAMAGE_RETURN = 0x1780b0,
    HIT_ATTRIBUTES = 0x3068, HIT_ELEMENT = 0x3070, HIT_STUN = 0x3076,
    HIT_DELAY = 0x307c, HIT_TIME = 0x3080, HIT_STOP = ATTACK_WORK + 0x6c, STAMINA = 0x13e0,
    WEAPON_ELEMENT_MASK = 0x2f0, WEAPON_STATUS_MASK = 0x20007, GUARD_MEDIUM = 40, GUARD_HEAVY = 50,
    /* 2.0.182: precise-guard judgement window cut to two thirds of the old
     * 32 frames: 32 * 2 / 3 = 21 frames (integer division). */
    GUARD_OPENING = 32 * 2 / 3, GUARD_EARLY_CANCEL_FRAME = 16,
    GUARD_HOLD_FRAME = 41, GUARD_HALF_ARC = 25486,
    /* Naming used from 2.0.201: JUST is an in-place/whiffed precise guard
     * (no attack blocked yet); JUST_HIT is a successful precise guard that
     * actually blocked an attack.  Their re-guard windows differ. */
    JUST_HIT_REGUARD_EARLY = 24,
    JUST_WHIFF_REGUARD_DIVISOR = 5,
    /* 2.0.235: after a successful guard-dash or precise-guard block, refund
     * any guard stamina cost for a short window.  The window ends before the
     * first normal follow-up can start (JUST_HIT F30, guard dash F35). */
    GUARD_STAMINA_FREE_FRAMES = 24,
    ENRAGED_COLOR = 0x332c, ENRAGED_TIME = 0x3330,
    LANCE_GROUND_ACTION = 0x19, LANCE_GUARD_ACTION = 0x16, LANCE_JUMP_THRUST = 0x56,
    LANCE_DASH_ACTION = 3, SWEEP_RELEASE_FRAME = 42, SWEEP_CHARGE_START = 30,
    SWEEP_FULL_CHARGE = 30, SWEEP_AUTO_RELEASE = 60,
    SWEEP_THIRD_CHARGE = SWEEP_FULL_CHARGE / 3,
    SWEEP_TWO_THIRDS_CHARGE = (SWEEP_FULL_CHARGE * 2) / 3,
       SHIELD_RUN_STAMINA_PER_FRAME = 2,
    /* 2.0.276: match each aerial hit to its ground counterpart using GU's
     * native HDP rows (pl_we03_hitdata): row 7 MV 16 is the ground cart's
     * continuous hit (action 3), row 8 MV 50 is the ground charge finisher
     * (action 6), and row 9 MV 30 is the native aerial thrust (action 86 /
     * motion 0x596). */
    GROUND_CART_MV = 16, GROUND_FINISHER_MV = 50,
    AERIAL_DASH_MV = GROUND_CART_MV, AERIAL_FINISHER_MV = GROUND_FINISHER_MV,
    AERIAL_DASH_HIT_STOP = 4,
    ANCHOR_HOLD_EXIT = 20, ANCHOR_STRIKE_START = 64, ANCHOR_STRIKE_END = 78,
    ANCHOR_TURN_SPEED = 65536 / 64, ANCHOR_CHAIN_TURN_SPEED = 65536 / 32,
    SPIRAL_FIRST_LUNGE = 56, LANCE_TRANSITION_BLEND = 10,
    CLIMB_RECOVERY_HOP_FRAME = 34,
    TURN_30_DEGREES = 65536 / 12, TURN_20_DEGREES = 65536 / 18,
    /* 2.0.181: a step-climb handoff opens only while the left stick is still
     * pushed toward the ledge (within +/-45 degrees of the hop/dash/tackle's
     * captured facing).  Merely holding the stick somewhere else while a
     * hop->thrust is in progress must not cancel it into a climb/lunge. */
    STEP_CLIMB_STICK_ARC = 65536 / 8,
    /* Rise's Shield Charge only nudges the facing when it is used as a
     * follow-up to an attack or recovery: the hunter does not snap to the
     * full left-stick direction.  Start with +/-5 degrees (360/72) and keep
     * it easy to tune from the user's in-game feedback. */
    SHIELD_CHARGE_ENTRY_TURN = 65536 / 72,
    /* Rise's Shield Charge turns slowly, but with the stick held the full
     * 106-frame run can bend close to 90 degrees by the time it stops.
     * The 85 degrees of steering below plus the +/-5 degree entry correction
     * gives ~90 degrees total.  65536/448 is 0.8036 degree per 60 Hz frame
     * (~48.2 deg/s); FIELD(actor, 0x1c) keeps the real-time rate identical
     * at 30/60/120 fps. */
    SHIELD_CHARGE_TURN_SPEED = 65536 / 448,
    LEAP_TURN_SPEED = 65536 / 96, LEAP_TURN_END = 16,
    /* 2.0.137: guard dash pre-input F14.  2.0.286: left/right hops open at
     * F8 (HOP_SIDE_PREINPUT_FRAME); all other hops stay at F12
     * (the shared POSE buffer is follow - preinput;
     * the cancel node is the hop's own follow frame).  This covers B hops,
     * attacks, guard/guard-dash and arts after every hop.
     * LEAP's human cart, guard dash and B hop open at F14, earlier than its
     * normal follow pre-input (F46), so an early input is not dropped and
     * turned into guard.  They still execute at LEAP's own follow frame. */
    GUARD_DASH_PREINPUT_FRAME = 14, HOP_PREINPUT_FRAME = 12,
    HOP_SIDE_PREINPUT_FRAME = 8,
    HOP_CHAIN_CANCEL_EARLY = 4,
    HOP_ATTACK_CANCEL_EARLY = 8,
    /* 2.0.222: do not count the hop's acceleration frames as a slowed step.
     * log145's low step triggered native 137 at F2~F8 with peak 0.85..1.41
     * before the hop had reached it, then dropped back down. */
    HOP_STEP_CLIMB_ARM_FRAME = 10,
    LEAP_CHARGE_PREINPUT_FRAME = 14,
    /* 2.0.217: LAND_THRUST's normal follow node (and the frame at which the
     * queued landing shield tackle is allowed to execute). */
    LAND_THRUST_FOLLOW_FRAME = 32,
    /* 2.0.125: free-state walk turn is still damped (keeps the working
     * limited_direction integration), just 3x faster. */
    FREE_TURN_RATE_MULTIPLIER = 3,
};

enum Move {
    NONE, MID, HIGH, GUARD_POKE, DASH_F, DASH_L, DASH_R, DASH_B, LEAP, BASH, TACKLE,
    CHARGE, SWEEP, MID_FROM_LEAP, HIGH_FROM_LEAP, MID_FROM_SWEEP, HIGH_FROM_SWEEP,
    COUNTER, COUNTER_THRUST, COUNTER_WEAK, POWER_START, POWER_LOOP, POWER_END, JUST, JUST_HIT, CROSS,
    SHIELD_RUN, SHIELD_STOP, SHIELD_THRUST, SHIELD_BASH,
    HOP_F, HOP_L, HOP_R, HOP_B, HOP_LONG,
    ANCHOR, ANCHOR_HOLD, ANCHOR_MISS, ANCHOR_THRUST, SPIRAL, SPIRAL_SECOND, SPIRAL_FINISH,
    SKY_START, SKY_UP, SKY_DOWN, SKY_LAND, POKE_HOLD, POKE_LOWER,
    POWER_LEFT, POWER_RIGHT, RUN_GUARD, TURN_SWEEP, TURN_END, LAND_THRUST, LAND_END,
    PULL_LEFT, PULL_RIGHT, PULL_BACK, PULL_LATE, PULL_LATE_BACK, RUN_DOUBLE,
    SWAP_DRAWN, SWAP_SHEATHED, SWAP_SPRINT,
    SWAP_EVADE_F, SWAP_EVADE_R, SWAP_EVADE_B, SWAP_EVADE_L,
    SWAP_UPPER, SWAP_SPIRIT,
};

static inline bool is_swap_slot(unsigned slot)
{
    return slot >= M_SWAP_DRAWN && slot <= M_SWAP_SPIRIT;
}

static inline bool is_swap_move(enum Move move)
{
    return move >= SWAP_DRAWN && move <= SWAP_SPIRIT;
}

static inline bool is_swap_evade(enum Move move)
{
    return move >= SWAP_EVADE_F && move <= SWAP_EVADE_L;
}

/* End-of-clip head-bone world yaw of the four imported Swap Evade clips,
 * sampled from the LMT pelvis/spine/neck/head chain relative to the start
 * heading: forward +0.6 deg, right +90.5 deg, back +0.6 deg, left -89.4 deg.
 * The right/left evades finish in a quarter-turn pivot toward the opposite
 * side, so the following human cart must use that facing, not the heading at
 * the cancel frame or the current stick.  Keep these as easy-to-edit quarter
 * turns for hand-feel adjustments. */
static uint16_t swap_evade_final_heading(enum Move move, uint16_t heading)
{
    if (move == SWAP_EVADE_R) return (uint16_t)(heading + 16384u);
    if (move == SWAP_EVADE_L) return (uint16_t)(heading - 16384u);
    return heading;
}

/* 2.0.172: facing for a swap-evade that is jumping DOWN a step.  Unlike
 * swap_evade_final_heading (the end-of-clip pivot for a following human
 * cart), this is the clip's actual movement direction relative to the
 * heading at evade start.  The native jump must leave along that direction,
 * not the pre-hop facing. */
static uint16_t swap_evade_move_heading(enum Move move, uint16_t heading)
{
    if (move == SWAP_EVADE_R) return (uint16_t)(heading - 16384u);
    if (move == SWAP_EVADE_L) return (uint16_t)(heading + 16384u);
    if (move == SWAP_EVADE_B) return (uint16_t)(heading + 32768u);
    return heading;
}

/* Guard against a new NRO paired with an old ARC. The nine slots must hold
 * the imported clips; the old generated MOT_* clips have different lengths. */
static __attribute__((noinline)) bool swap_assets_ready(void)
{
    Word bank = FIELD(Word, preview, MOTION_DATA);
    if (!bank || FIELD(uint16_t, bank, 6) <= M_SWAP_SPIRIT) return false;
    static const Word frames[] = {
        97, 129, 33, 106, 107, 110, 107, 18, 42,
    };
    for (unsigned i = 0; i < sizeof(frames) / sizeof(*frames); ++i) {
        unsigned slot = M_SWAP_DRAWN + i;
        Word header = FIELD(Word, bank, 8 + 4 * slot);
        if (!header || FIELD(Word, header, 8) != frames[i]) return false;
    }
    return true;
}

#include "swap_fx.inc"

enum Input {
    WAIT, INPUT_MID, INPUT_HIGH, INPUT_SWEEP, INPUT_STEP, INPUT_GUARD, INPUT_COUNTER,
    INPUT_DASH, INPUT_SHIELD_RUN, INPUT_TACKLE, INPUT_GUARD_POKE, INPUT_EVADE, INPUT_SHEATHE, INPUT_POWER, INPUT_REVERSE,
};

struct Hit { uint8_t start, end, row, power, element; };
struct Motion {
    uint8_t slot, end, follow, buffer, guard_end;
    struct Hit hits[3];
};

#define POSE(id, follow, buffer, block) M_##id, F_##id, follow, buffer, block
/* Sunbreak Lance FSM command windows and RCOL request timing. Rows select
 * the corresponding cutting or shield collision in GU's Lance HDP. */
static const struct Motion ground_motions[] = {
    [PULL_LEFT]       = {POSE(PULL_LEFT,      28, 14,  0)},
    [PULL_RIGHT]      = {POSE(PULL_RIGHT,     28, 14,  0)},
    [PULL_BACK]       = {POSE(PULL_BACK,      28, 14,  0)},
    [PULL_LATE]       = {POSE(PULL_LATE,      28, 20,  0)},
    [PULL_LATE_BACK]  = {POSE(PULL_LATE_BACK, 28, 20,  0)},
    [RUN_DOUBLE]      = {POSE(RUN_DOUBLE,     72, 30,  0),
                          {{9, 22, 8, 35, 100}, {29, 48, 8, 60, 100}}},
    [POWER_LEFT]      = {POSE(POWER_LEFT,      0,  0, 255)},
    [POWER_RIGHT]     = {POSE(POWER_RIGHT,     0,  0, 255)},
    [RUN_GUARD]       = {POSE(RUN_GUARD,      72, 30, 255)},
    [TURN_SWEEP]      = {POSE(TURN_SWEEP,     58,  0,  0), {{26, 41, 13, 50, 100}}},
    [TURN_END]        = {POSE(TURN_END,       60,  0,  0)},
    /* The B-jump aerial finisher lands into this clip.  Shift its 36/20
     * follow window 4 frames earlier (same step as the ground finisher), so
     * pre-input opens at F12 and a buffered follow-up releases at F32. */
    [LAND_THRUST]     = {POSE(LAND_THRUST,    32, 20,  0)},
    [LAND_END]        = {POSE(LAND_END,       54,  0,  0)},
    [POKE_HOLD]       = {POSE(POKE_HOLD,        0,  0, 255)},
    [POKE_LOWER]      = {POSE(POKE_LOWER,       0,  0,  0)},
    /* 2.0.126: normal thrust follow cancel F36→F32 (buffer stays 15). */
    /* 2.0.209: pre-input opens three frames earlier (buffer 15 -> 18);
     * the cancel/execute node stays at F32. */
    [MID]             = {POSE(MID,            32, 18,  0), {{22, 37,  1, 24, 100}}},
    [HIGH]            = {POSE(HIGH,           32, 18,  0), {{16, 32,  4, 27, 100}}},
    [GUARD_POKE]      = {POSE(GUARD_POKE,      18, 10,  0), {{ 6, 18,  6, 15, 100}}},
    [DASH_F]          = {POSE(DASH_F,         35, 35 - GUARD_DASH_PREINPUT_FRAME, 80)},
    [DASH_L]          = {POSE(DASH_L,         36, 36 - GUARD_DASH_PREINPUT_FRAME, 80)},
    [DASH_R]          = {POSE(DASH_R,         36, 36 - GUARD_DASH_PREINPUT_FRAME, 80)},
    [DASH_B]          = {POSE(DASH_B,         36, 36 - GUARD_DASH_PREINPUT_FRAME, 80)},
    [LEAP]            = {POSE(LEAP,           56, 14,  0),
                          {{26, 33, 1, 24, 150}, {33, 40, 1, 20, 100}, {40, 48, 1, 20, 100}}},
    [BASH]            = {POSE(BASH,            37, 12,  0), {{10, 29, 14, 15,   0}}},
    /* 2.0.142: shield tackle follow-ups buffer from F8 (buffer=34) instead of
     * F27 (15), so inputs after the tackle are not lost. Follow stays F42. */
    /* 2.0.228: user asked for guard through the entire 156-frame Shield
     * Tackle clip (previously guard_end=42 stopped it at F42).  A held ZR
     * can still guard-cancel to the native guard hold at F52. */
    [TACKLE]          = {POSE(TACKLE,         42, 34, 255), {{ 9, 42, 30, 20,   0}}},
    [CHARGE]          = {POSE(CHARGE,          0,  0,  0)},
    [SWEEP]           = {POSE(SWEEP_CHARGE,   52, 12,  0), {{22, 36, 13, 28, 100}}},
    [MID_FROM_LEAP]   = {POSE(LEAP_MID,        0,  0,  0)},
    [HIGH_FROM_LEAP]  = {POSE(LEAP_HIGH,       0,  0,  0)},
    [MID_FROM_SWEEP]  = {POSE(SWEEP_MID,       0,  0,  0)},
    [HIGH_FROM_SWEEP] = {POSE(SWEEP_HIGH,      0,  0,  0)},
    [COUNTER]         = {POSE(COUNTER,        42, 42, 255)},
    [COUNTER_THRUST]  = {POSE(COUNTER_THRUST, 51, 15,  0), {{25, 40,  8, 70, 150}}},
    [COUNTER_WEAK]    = {POSE(HIGH,           36, 15,  0), {{16, 32,  4, 22, 100}}},
    [POWER_START]     = {POSE(POWER_START,    45, 19, 255)},
    [POWER_LOOP]      = {POSE(POWER_LOOP,      0,  0, 255)},
    [POWER_END]       = {POSE(POWER_END,     20, 10,  0)},
    /* Like other combo moves: pre-input opens 15 frames before F30 and a
     * buffered follow-up cancels the remaining guard recovery. */
    [JUST]            = {POSE(JUST,           30, 15, GUARD_OPENING)},
    [JUST_HIT]        = {POSE(JUST_HIT,       30, 15,  0)},
    [CROSS]           = {POSE(CROSS,          66, 15,  0),
                          {{16, 36, 13, 50, 150}, {50, 65, 13, 80, 150}}},
    [SHIELD_RUN]      = {POSE(SHIELD_RUN,     42, 20, 255), {{30, 140, 26, 25, 0}}},
    [SHIELD_STOP]     = {POSE(SHIELD_STOP,    30, 30,  0)},
    [SHIELD_THRUST]   = {POSE(SHIELD_THRUST,  44, 30,  0), {{ 9, 30,  8, 50, 100}}},
    [SHIELD_BASH]     = {POSE(SHIELD_BASH,    70, 30,  0), {{10, 34, 25, 40,   0}}},
    /* 2.0.143: the user found the 2.0.141 hop timings acceptable except for
     * normal attacks.  Restore HOP_F 34, HOP_L/R/B 36, HOP_LONG 38; only
     * HOP -> Mid/High Thrust cancel 4 frames earlier (see follow_window). */
    [HOP_F]           = {POSE(HOP_F,           34, 34 - HOP_PREINPUT_FRAME,  0)},
    [HOP_L]           = {POSE(HOP_L,           36, 36 - HOP_SIDE_PREINPUT_FRAME,  0)},
    [HOP_R]           = {POSE(HOP_R,           36, 36 - HOP_SIDE_PREINPUT_FRAME,  0)},
    [HOP_B]           = {POSE(HOP_B,           36, 36 - HOP_PREINPUT_FRAME,  0)},
    [HOP_LONG]        = {POSE(HOP_LONG,        38, 38 - HOP_PREINPUT_FRAME,  0)},
    [ANCHOR]          = {POSE(ANCHOR,           0,  0, 255)},
    [ANCHOR_HOLD]     = {POSE(ANCHOR_HOLD,      0,  0, 255)},
    [ANCHOR_MISS]     = {POSE(ANCHOR_MISS,     32, 10,  0)},
    /* MOT 162's lance swings behind the hunter before the forward thrust. */
    [ANCHOR_THRUST]   = {POSE(ANCHOR_THRUST,   94, 24,  0),
                         {{ANCHOR_STRIKE_START, ANCHOR_STRIKE_END, 8, 70, 100}}},
    /* 2.0.195: the user found the hit-end cancel nodes too fast.  Move 2/3
     * of the way back toward the previous 2.0.186 values, leaving 1/3 of the
     * early shift: SPIRAL 120->98 becomes 113, SPIRAL_SECOND 98->62 becomes
     * 86, SPIRAL_FINISH 54->48 becomes 52, and SKY_LAND 72->10 becomes 51.
     * 2.0.196: Skyward was still too fast; take back 4/5 of the remaining
     * early shift, i.e. SKY_LAND 51 -> 68.
     * Skyward's SKY_START/SKY_UP/SKY_DOWN follow values are still not cancel
     * points: the hunter is airborne, so follow_window only buffers them.
 * Skyward cancellation opens at SKY_LAND F68 (after the second attack,
     * with the landing recovery no longer skipped almost entirely). */
    [SPIRAL]          = {POSE(SPIRAL,         113, 30, 30), {{SPIRAL_FIRST_LUNGE, 98, 8, 50, 100}}},
    /* 2.0.265: SPIRAL_SECOND's 0..26 intro contains a forward surge with no
     * hit window; the hit window (36..62) and the real second lunge are the
     * 36..56 surge.  Starting at frame 0 made that intro look like the
     * second thrust happened twice, with the first one dealing no damage.
     * Start at 28 so only the real second lunge plays.
     * 2.0.287: the second thrust has no guard in Rise.  guard_end 0 keeps
     * it on the plain ground-action carrier with no GUARD_FLAG and no
     * contact guard; only SPIRAL's first thrust keeps its startup guard. */
    [SPIRAL_SECOND]   = {POSE(SPIRAL_SECOND,   86, 30,  0), {{SPIRAL_SECOND_LUNGE, 62, 8, 80, 100}}},
    [SPIRAL_FINISH]   = {POSE(LEAP,           52, 30,  0), {{26, 48, 1, 90, 100}}},
    [SKY_START]       = {POSE(SKY_START,       40,  0,  0)},
    [SKY_UP]          = {POSE(SKY_UP,          20,  0,  0), {{4, 20, 4, 40, 100}}},
    /* RCOL request 32 uses one dive collider with hit-ID renewals 10 and 4 frames apart. */
    [SKY_DOWN]        = {POSE(SKY_DOWN,        17,  0,  0),
                         {{0, 10, 8, 80, 150}, {10, 14, 8, 80, 150}, {14, F_SKY_DOWN + 1, 8, 80, 150}}},
    [SKY_LAND]        = {POSE(SKY_LAND,        68, 30,  0), {{0, 10, 8, 30, 100}}},
    /* Rise Long Sword Switch Skill Swap clips imported into the Lance bank.
     * Drawn exits at 96, the sheathed clip ends at 32, and the shared cancel
     * points follow the Sunbreak tables used by the reference mod. */
    [SWAP_DRAWN]      = {POSE(SWAP_DRAWN,      60, 20,  0)},
    [SWAP_SHEATHED]   = {POSE(SWAP_SHEATHED,   70, 20,  0)},
    [SWAP_SPRINT]     = {POSE(SWAP_SPRINT,      0,  0,  0)},
    [SWAP_EVADE_F]    = {POSE(SWAP_EVADE_F,    66, 20,  0)},
    [SWAP_EVADE_R]    = {POSE(SWAP_EVADE_R,    66, 20,  0)},
    [SWAP_EVADE_B]    = {POSE(SWAP_EVADE_B,    66, 20,  0)},
    [SWAP_EVADE_L]    = {POSE(SWAP_EVADE_L,    66, 20,  0)},
    [SWAP_UPPER]      = {POSE(SWAP_UPPER,       0,  0,  0)},
    [SWAP_SPIRIT]     = {POSE(SWAP_SPIRIT,      0,  0,  0)},
};
#undef POSE

typedef float (__attribute__((pcs("aapcs-vfp"))) *AttackMultiplier)(Word);
typedef float (__attribute__((pcs("aapcs-vfp"))) *FloatQuery2)(Word, Word);
static Call native_action, native_group1, native_movement, native_weapon, native_guard, native_guard_angle, native_guard_power, native_contact;
static Call native_hit_init;
static Call native_art_active, native_monster_push, native_monster_air_push;
static Call native_terrain_action, native_floor;
typedef Word (*LancePlayWeaponSound)(Word, Word, Word, Word, Word, Word, int);
static LancePlayWeaponSound native_play_weapon_sound;
static Word (*native_camera_shake)(Word, Word, Word);
static Word guard_shake_actor;
static AttackMultiplier native_enraged_multiplier;
static Word (*native_art_request)(Word);
static void (*native_air)(Word);
static Word dash_air_actor, charge_jump_actor;
static unsigned charge_jump_ttl;
static bool charge_jump_aimed;
static bool charge_jump_chain;
static uint16_t charge_jump_chain_heading;
static bool charge_jump_attacked;
static unsigned charge_jump_attack_wait;
static bool charge_jump_landing_done;
/* 2.0.207: suppress only the first ground-thrust swing sound that follows an
 * attacked aerial charge-jump landing; the action itself remains native. */
static Word charge_jump_mute_sound_actor;
static uint8_t charge_jump_mute_sound_ttl;
    /* 2.0.114/220: every follow-up input pressed during the aerial finisher's
     * hitstop/landing (0x596/0x595) is remembered here.  2.0.206 removed the
     * automatic LAND_THRUST carry; 2.0.220 consumes any queued action uniformly
     * at LAND_THRUST_FOLLOW_FRAME after touchdown. */
static enum Input charge_jump_follow;
static uint16_t charge_jump_follow_direction;
static bool charge_jump_follow_directed;
static uint8_t charge_landing_buffer;
static uint8_t charge_landing_ttl;
static bool charge_landing_fast;
static Word charge_attack_frame_actor;
static unsigned charge_attack_frame_motion;
static Word charge_attack_frame_bits;
/* 2.0.223: B+forward during the native Dash Attack arms an airborne rank-4
 * hit for motion 0x598 (Rise Aerial Dash Attack).  The hit is a continuous
 * row-8 collision with MV 11 until 0x596 (aerial thrust) or touchdown. */
static Word charge_air_actor;
static uint8_t charge_air_ttl;
static Word charge_air_hit_actor;
static uint16_t charge_air_hit_id;
static bool charge_air_hit_live;
static float charge_air_rearm_timer;
static bool charge_air_rearm_live;
static unsigned charge_air_rearm_logged;
static unsigned hop_follow_early_logged;
static unsigned hop_follow_buffer_logged;
static unsigned hop_follow_execute_logged;
/* 2.0.280: delayed target-HP probe for the most recent registered hit. */
static Word hit_probe_target;
static int hit_probe_hp;
static uint8_t hit_probe_ttl;
static uint32_t hit_probe_frames;
static uint16_t hit_probe_group, hit_probe_action, hit_probe_motion;
static uint16_t hit_probe_mv, hit_probe_hit_id;
static unsigned hit_damage_logged;
static bool charge_thrust_steering;
static Word charge_chord_actor;
static uint8_t charge_chord_ttl;
/* 2.0.238: a complete ZR+X+A pressed in the air, during the native Dash
 * Attack loop, or on the ground must survive until the native input path has
 * heard it.  The original game can enter 16:41 -> 16:47/0x59a -> 16:47/0x566
 * before our normal ground chord handler sees it.  With Shield Charge
 * selected for the current book, charge_step consumes this request and
 * replaces that Dash before 0x566. */
static Word charge_human_cart_chord_actor;
static uint8_t charge_human_cart_chord_ttl;
static uint8_t charge_human_cart_chord_landed;
static bool shield_charge_steer_logged;
static Word trace_actor;
static unsigned trace_group, trace_action, trace_motion;
/* Must cover every entry in install_ground's hooks table.  2.0.178 added
 * group1's +0x318 hook; leaving the old [12] meant the 13th iteration wrote
 * past this array, which is undefined behaviour and made the optimiser
 * discard the art branch/installers.  Keep this in sync with hooks[]. */
static Patch lance_patches[13];
static bool ground_ready;
typedef Word (*EnemyHit)(Word, Word, Word, const float *, const float *, const float *, Word, Word);
static EnemyHit native_enemy_hit;
static Word (*native_lance_sharpness)(Word);
#include "contact.inc"
static Word leap_replay_actor;
static struct {
    Word target, target_info, hurtboxes, hurtbox, attack_resource, attack_shape, sharpness;
    struct PartPose pose;
    float points[3][4];
} leap_contact;
static Word art_buff_actor, anchor_buff_actor;
static float spiral_buff_left;
static unsigned anchor_color, anchor_restart_ticks;

static struct {
    Word actor;
    enum Move move;
    enum Input buffered;
    uint8_t count, hit_index, art_slot, sound_cue, fx_cue;
    uint16_t hit_id, direction, leap_start, turn_target, art_direction, swap_evade_heading;
    float swap_evade_hist_x[4], swap_evade_hist_z[4];
    float swap_evade_dir_x, swap_evade_dir_z;
    uint8_t swap_evade_hist_next, swap_evade_hist_count;
    bool swap_evade_dir_live;
    float sky_origin, sweep_charge;
    uint16_t spiral_to, sky_to;
    bool spiral_lock_logged;
    bool sky_lock_logged;
    uint16_t hop_heading;
    float stamina_hold_cap;
    bool stamina_hold_live;
    float dash_stamina_spent;
    float dash_recovery_prev;
    bool dash_recovery_live;
    float shield_run_stamina_cap;
    uint8_t shield_run_stamina_bucket;
    bool shield_run_stamina_live;
    uint8_t sweep_charge_stage;
    uint16_t step_direction;
    float step_x, step_z, step_frame, step_forward, step_peak;
    uint8_t step_slow;
    bool step_armed, step_skip, step_monster_push;
    bool hit_live, hit_shaken, charged, blocked, directed;
    bool sweep_released, aim_attack;
} ground;

#include "feedback.inc"

static bool ground_active(Word actor)
{
    return actor && ground.actor == actor;
}

static bool preview_actor(Word actor)
{
    return actor == bound_actor && actor && FIELD(Word, actor, MOTION_BANK) == preview &&
        FIELD(int16_t, actor, 0x13d6) > 0;
}

static bool landed(Word actor)
{
    return preview_actor(actor) && !FIELD(uint8_t, actor, PHYSICS_MODE);
}

/* 2.0.182: grant the native invulnerability timer after a successful precise
 * guard.  The game counts this field down in frames; keep a larger existing
 * timer rather than shortening it (matching native SetInvulnerability's
 * keep-max mode). */
static void grant_invulnerability(Word actor, float frames)
{
    if (FIELD(float, actor, INVULNERABILITY_TIME) < frames)
        FIELD(float, actor, INVULNERABILITY_TIME) = frames;
}

static unsigned action_for(enum Move move)
{
    return ground_motions[move].guard_end ? LANCE_GUARD_ACTION : LANCE_GROUND_ACTION;
}

static bool in_carrier(Word actor)
{
    return FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == action_for(ground.move);
}

static Word (*native_quest_input)(Word);
static void (*native_pl_input)(Word);
static volatile bool input_hook_called, input_remap_applied;
/* 2.0.176: the quest input hook stores the raw physical held bits before its
 * shoulder ZR mask.  lance_weapon must use this (not FIELD(BUTTONS_HELD),
 * which has ZR hidden while step_guard_hold_actor is active) to know whether
 * the player kept holding ZR through a handoff climb.  log114 proved the
 * previous FIELD-based test never fired: six handoffs, zero restore logs. */
static Word raw_input_actor;
static Word raw_input_held;
/* 2.0.251: physical button edge before any synthetic face/chord injection.
 * Used to distinguish a real follow-up press from engine/step synthetic bits
 * during the native guard-advance step and its brief grace period. */
static Word raw_input_pressed;
static Word sheath_actor;
static volatile bool sheath_wait, sheath_injected;
static volatile bool power_end_entered, power_counter_follow, power_leap_follow;
/* 2.0.217: the imported POWER_LEFT/RIGHT clip reports the engine's early
 * "ended" status bit on its first frame.  Honour a wall-clock clip length
 * instead, so Power Guard turning cannot flip LOOP -> pivot -> LOOP every
 * frame. */
static Word power_pivot_actor;
static float power_pivot_elapsed;
static volatile bool book_switch_seen;
static volatile uint8_t book_switch_to;
static volatile bool book_switch_pending;
static volatile uint8_t book_switch_target;
enum { BOOK_SWITCH_BUFFER_FRAMES = 96, BOOK_CHORD_GRACE_FRAMES = 4,
       GUARD_CHORD_GRACE_FRAMES = 10, ATTACK_CHORD_GRACE_FRAMES = 6,
       GUARD_DASH_CART_EARLY_FRAMES = 6,
       SWEEP_CHORD_GRACE_FRAMES = 4,
       CHARGE_FINISH_INPUT_FRAME = 14, CHARGE_FINISH_FOLLOW_FRAME = 44,
       DRAW_ATTACK_OPEN_FRAME = 50, DRAW_ATTACK_INPUT_FRAME = 34,
       GUARD_BLOCK_CANCEL_FRAMES = 12 };
static uint8_t book_switch_age;
static Word chord_actor;
static bool chord_previous;
/* 2.0.201: track how old each face-button press is while held.  A leftover A
 * from a mount/finisher must not turn a fresh ZL+X art press into the
 * ZL+X+A book-swap chord. */
static uint8_t book_chord_x_age = 255, book_chord_a_age = 255;
/* Temporary quest-entry diagnostics: log the first few raw button presses
 * after a new quest actor is bound, and any action-hook request they cause. */
static uint16_t chord_face_pending;
static uint8_t chord_face_grace;
static uint16_t guard_chord_pending;
static uint8_t guard_chord_grace;
static uint16_t sweep_chord_pending;
static uint8_t sweep_chord_grace;
/* 2.0.210: both human-cart (ZR+X+A) and sweep (X+A) chords are recovered
 * after the first face's action has started, so do not hold a single face
 * before passing it to the game.  Keeping this disabled removes the added
 * input delay for normal single-face attacks and guard responses. */
static bool chord_single_face_hide;
static uint8_t zr_sheath_age;
static bool zr_sheath_actionable_prev;
static bool zr_drawn_actionable_prev;
static bool zr_synthetic_faces;
static bool follow_attack_input(enum Input input);
static bool stick(Word actor);
static uint16_t input_direction(Word actor);
static bool menu_owns_input(void);
static unsigned native_motion_total(Word actor);
static Word absolute_draw_actor;
static Word absolute_guard_actor;
static Word draw_attack_queue_actor;
static enum Input draw_attack_queue_input;
/* 2.0.236: a down-step jump (action38) requested by an attack, or by a native
 * hop/tackle, must not turn a stale attack request into an automatic ground
 * thrust after landing.  Track the fall until the first landing frame; only a
 * fresh X/A press during the fall (or after landing) permits the attack. */
static Word cliff_jump_guard_actor;
static uint8_t cliff_jump_guard_seen;
static uint8_t cliff_jump_guard_grace;
static uint8_t cliff_jump_guard_fresh_attack;
static uint8_t cliff_jump_guard_age;
static uint8_t cliff_jump_guard_landing_ttl;
static uint16_t absolute_draw_heading;
static uint16_t absolute_guard_heading;
static Word absolute_invuln_actor;
static Word just_combo_actor;
static uint16_t just_combo_heading;
static uint8_t just_combo_ttl;
static bool just_combo_pending;
static bool just_combo_hop_tail;
static Word guard_queue_actor;
static enum Input guard_queue_input;
static uint16_t guard_queue_direction;
static bool guard_queue_directed;
static Word guard_busy_actor;
static uint8_t guard_busy_age;
/* 2.0.243: a normal guard block reaction (action 5 -> 3) must not be cut short
 * by the 12-frame guard-follow cancel or by releasing ZR.  Keep a separate
 * state-derived lock so unblocked guard raise/walk/lower cancels stay intact. */
static Word guard_blockstun_actor;
static uint8_t guard_blockstun_ttl;
static Word guard_release_started_actor;
static Word guard_release_static_actor;
/* 2.0.219: preserve a short re-guard window after a whiffed precise guard
 * hands off to native guard walk/action6.  A fresh ZR press in that window
 * must restart JUST instead of being swallowed by guard_busy_actor. */
static Word whiff_reguard_actor;
static float whiff_reguard_ttl;
static const float WHIFF_REGUARD_GRACE_FRAMES = 30.f;
static Word power_guard_drain_actor;
static float power_guard_drain_cap;
static unsigned power_guard_drain_bucket;
/* 2.0.235: guard block stamina is sometimes deducted by native code after the
 * contact callback returns.  Remember the pre-block stamina and restore any
 * drop during this short window instead of trying to guess the native path. */
static Word guard_stamina_actor;
static float guard_stamina_floor;
static uint8_t guard_stamina_ttl;
/* 2.0.261: ordinary guard blocks cost one third of the native guard stamina.
 * Precise JUST_HIT and guard-dash blocks keep the zero-cost window above.
 * Native guard stamina may be deducted after the contact callback, so this
 * pending window catches the first later drop and refunds two thirds of it. */
static Word guard_cost_actor;
static float guard_cost_last;
static uint8_t guard_cost_ttl;
/* After a guard dash or shield tackle, return to the native guard loop
 * directly instead of letting the state machine replay the guard raise. */
static Word guard_return_actor;
static uint8_t guard_return_ttl;
/* 2.0.188: sheathed ZR uses the native R+X+A draw-guard entry, which enters
 * native guard state 32 without passing begin_guard.  Remember that draw
 * guard attempt briefly so lance_guard can honour the precise-guard book
 * (start JUST) instead of leaving the player in ordinary guard/guard walk. */
static Word sheathed_guard_actor;
static uint8_t sheathed_guard_ttl;
/* 2.0.169: after a shield-tackle / forward guard-dash climb handoff, do not
 * let the engine see a fresh guard press during the climb.  2.0.175: this
 * mask is only transient: once the handoff climb itself has started/finished,
 * holding physical ZR enters the native guard hold immediately (see
 * step_guard_climb_actor / step_guard_unmask_actor below). */
static Word step_guard_hold_actor;
/* 2.0.175: set when the engine's 137/138 climb actually starts after a
 * step handoff, so the brief pre-climb 1:0 frame cannot be mistaken for the
 * climb end.  unmask tells the input hook to keep the old ZR bits in
 * previous for one frame, avoiding a synthetic fresh-press edge when the
 * physical ZR was held through the whole climb. */
static Word step_guard_climb_actor;
static Word step_guard_unmask_actor;
/* 2.0.174: log112 showed six consecutive 1/56 requests were cancelled while
 * B was held, then the engine launched action56/motion0x50e on the frame B
 * was released.  Latch the cancellation for this 16:87/motion0x569 climb
 * recovery episode until that state ends; a fresh B press after recovery is
 * unaffected. */
static Word drawn_climb_b_block_actor;
/* 2.0.191: log127 showed a B press during the climb recovery (16:87) could
 * disappear entirely when the engine did not issue its own 55/56 request
 * (e.g. B tapped before the request frame and released).  Buffer B and its
 * stick direction across the recovery phases and release a combo-state hop
 * at the 0x569 F34 follow node (or immediately on the transition tail), so
 * the follow-up is consistently combo-state with early pre-input. */
static Word climb_hop_buffer_actor;
static uint8_t climb_hop_buffer_ttl;
static uint16_t climb_hop_direction;
static bool climb_hop_directed;
/* 2.0.141: set when GU requests a terrain drop (group 4 action 1).  A free
 * state B hop must not override that pending/falling terrain transition. */
static Word terrain_drop_actor;
static uint8_t terrain_drop_ttl;
/* 2.0.153: the engine's own group4:0x11 climb request.  Do not synthesize it
 * (2.0.150/151 did and GU stuck in state=4/action17); instead defer custom B
 * input briefly so the native climb chain is not overwritten. */
static Word terrain_climb_actor;
static uint8_t terrain_climb_ttl;
static Word floor_skip_log_actor;
static unsigned guard_button(void)
{
    return input_remap_applied ? (HUNTER_ZR | HUNTER_WEAPON_R) : (HUNTER_R | HUNTER_WEAPON_R);
}

static void mask_zr_synthetic_faces(unsigned *held, unsigned *pressed)
{
    if (!zr_synthetic_faces) return;
    unsigned faces = HUNTER_X | HUNTER_A;
    Word pad = FIELD(Word, base, QUEST_PAD);
    if (pad) {
        Word *raw = (Word *)(uintptr_t)(pad + QUEST_BUTTONS);
        *held = (*held & ~faces) | (raw[1] & faces);
        *pressed = (*pressed & ~faces) | (raw[3] & faces);
    } else {
        *held &= ~faces;
        *pressed &= ~faces;
    }
}

/* The native control layout uses the R-role for both Dash and the weapon
 * action. For the local lancer, give the drawn weapon action to physical ZR
 * only, while keeping physical R as the sprint input after sheathing.
 * A sheathed ZR press mirrors the vanilla R+X+A weapon-action entry: the
 * reference LS mod maps sheathed ZR to dash|WEAPON_R, which draws into its
 * weapon action (Spirit Blade). For the Lance that native entry is guard. */
static unsigned remap_lance_shoulders(unsigned bits, unsigned sprint, bool drawn, bool can_sprint)
{
    const unsigned shoulders = HUNTER_R | HUNTER_ZR;
    if (drawn) {
        unsigned mapped = bits & ~(shoulders | HUNTER_WEAPON_R);
        if (bits & HUNTER_ZR)
            mapped |= HUNTER_ZR | HUNTER_WEAPON_R |
                (sprint == HUNTER_R ? HUNTER_R : 0u);
        return mapped;
    }
    unsigned mapped = bits;
    if (sprint == HUNTER_R) {
        mapped &= ~shoulders;
        if (bits & HUNTER_R) mapped |= HUNTER_ZR;
        if (bits & HUNTER_ZR) mapped |= HUNTER_R;
    }
    if (can_sprint && (bits & (HUNTER_X | HUNTER_A)) != (HUNTER_X | HUNTER_A))
        mapped = (mapped & ~sprint) | ((bits & HUNTER_R) ? sprint : 0u);
    if (bits & HUNTER_ZR)
        mapped |= HUNTER_ZR | sprint | HUNTER_WEAPON_R;
    return mapped;
}

static void lance_pl_input(Word actor)
{
    native_pl_input(actor);
    if (!sheath_wait || actor != sheath_actor ||
        !(FIELD(uint8_t, actor, DRAWN) & 1)) return;
    unsigned state = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    if (state == 1 && (action == 2 || action == 3 || action == 276)) {
        sheath_wait = false;
        return;
    }
    /* The game's Y sheathe keys: standing 0xd, walking 0xe, and the
     * Valor-style sheathe key 0x5c. No Y button (and no item use) is sent. */
    FIELD(Word, actor, 0x1414) |= (1u << 0x0d) | (1u << 0x0e);
    FIELD(Word, actor, 0x141c) |= 1u << 28;
    FIELD(Word, actor, 0x2500) |= 0x20000u;
    sheath_injected = true;
}

static Word lance_quest_input(Word actor)
{
    input_hook_called = true;
    Word pad = FIELD(Word, base, QUEST_PAD);
    if (!pad || !native_pl_input || FIELD(Word, actor, 0) != base + LANCE_VTABLE ||
        !(FIELD(uint8_t, actor, 0x13cc) & 1))
        return native_quest_input(actor);
    input_remap_applied = true;

    Word *buttons = (Word *)(uintptr_t)(pad + QUEST_BUTTONS);
    Word held = buttons[1], previous = buttons[2], pressed = buttons[3], released = buttons[4];
    raw_input_actor = actor;
    raw_input_held = held;
    raw_input_pressed = pressed;
    Word restore_held = held, restore_previous = previous;
    Word restore_pressed = pressed, restore_released = released;
    unsigned book_chord = HUNTER_ZL | HUNTER_X | HUNTER_A;
    bool book_chord_held = (held & book_chord) == book_chord;
    if (actor != chord_actor) {
        chord_actor = actor;
        chord_previous = false;
        book_chord_x_age = 255;
        book_chord_a_age = 255;
        chord_face_pending = 0;
        chord_face_grace = 0;
        guard_chord_pending = 0;
        guard_chord_grace = 0;
        sweep_chord_pending = 0;
        sweep_chord_grace = 0;
        absolute_draw_actor = 0;
        absolute_guard_actor = 0;
        art_charge_actor = 0;
        art_charge_stored[0] = 0;
        art_charge_stored[1] = 0;
        absolute_invuln_actor = 0;
        just_combo_actor = 0;
        just_combo_heading = 0;
        just_combo_ttl = 0;
        just_combo_hop_tail = false;
        guard_release_started_actor = 0;
        guard_release_static_actor = 0;
        whiff_reguard_actor = 0;
        whiff_reguard_ttl = 0.f;
        zr_sheath_age = 0;
        zr_sheath_actionable_prev = false;
        zr_drawn_actionable_prev = false;
        zr_synthetic_faces = false;
        sheathed_guard_actor = 0;
        sheathed_guard_ttl = 0;
        guard_stamina_actor = 0;
        guard_stamina_ttl = 0;
        guard_cost_actor = 0;
        guard_cost_ttl = 0;
        guard_blockstun_actor = 0;
        guard_blockstun_ttl = 0;
        climb_hop_buffer_actor = 0;
        climb_hop_buffer_ttl = 0;
        climb_hop_direction = 0;
        climb_hop_directed = false;
        step_guard_hold_actor = 0;
        step_guard_climb_actor = 0;
        step_guard_unmask_actor = 0;
    }
    if (!(held & HUNTER_X)) book_chord_x_age = 255;
    else if (pressed & HUNTER_X) book_chord_x_age = 0;
    else if (book_chord_x_age < 255) ++book_chord_x_age;
    if (!(held & HUNTER_A)) book_chord_a_age = 255;
    else if (pressed & HUNTER_A) book_chord_a_age = 0;
    else if (book_chord_a_age < 255) ++book_chord_a_age;
    /* Hide only the stale face from the native pad.  The fresh face must
     * still reach the single-face grace path so ZL+X fires Skyward instead of
     * being swallowed together with the old A. */
    Word stale_chord_faces = 0;
    if (book_chord_held) {
        if (book_chord_x_age > BOOK_CHORD_GRACE_FRAMES)
            stale_chord_faces |= HUNTER_X;
        if (book_chord_a_age > BOOK_CHORD_GRACE_FRAMES)
            stale_chord_faces |= HUNTER_A;
        if (stale_chord_faces) {
            held &= ~stale_chord_faces;
            previous &= ~stale_chord_faces;
            pressed &= ~stale_chord_faces;
            released &= ~stale_chord_faces;
        }
    }
    if (book_chord_held && !chord_previous) {
        if (book_chord_x_age > BOOK_CHORD_GRACE_FRAMES ||
            book_chord_a_age > BOOK_CHORD_GRACE_FRAMES) {
            forge_log(1, "[rise-lance] swap chord ignored (stale face): x_age=%u a_age=%u",
                (unsigned)book_chord_x_age, (unsigned)book_chord_a_age);
        } else if (ground_active(actor) && is_swap_move(ground.move)) {
            forge_log(1, "[rise-lance] swap chord ignored (swap in progress): move=%u",
                (unsigned)ground.move);
        } else {
            bool step = ground_active(actor) &&
                ((ground.move >= DASH_F && ground.move <= DASH_B) ||
                 (ground.move >= HOP_F && ground.move <= HOP_LONG));
            /* Avoid VFP in the emulated quest-input hook: positive float bits
             * compare monotonically.  DASH pre-input is 14.0f (0x41600000), HOP
             * pre-input is 8.0f (0x41000000). */
            Word chord_frame_bits = FIELD(Word, actor, MOTION_FRAME);
            Word min_bits = 0x41600000u;
            if (ground.move >= HOP_F && ground.move <= HOP_LONG)
                min_bits = 0x41000000u;
            if (step && chord_frame_bits < min_bits) {
                /* 2.0.119: the swap is a follow-up of every step; do not accept
                 * it before that step's pre-input node. */
                forge_log(1, "[rise-lance] swap chord ignored before step pre-input: move=%u frameBits=0x%x",
                    (unsigned)ground.move, (unsigned)chord_frame_bits);
            } else {
                book_switch_target = active_book ^ 1u;
                book_switch_pending = true;
                book_switch_age = 0;
                forge_log(1, "[rise-lance] swap chord queued: state=%u action=%u motion=0x%x frameBits=0x%x drawn=%u ground=%u move=%u",
                    (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                    (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                    (unsigned)FIELD(uint16_t, actor, MOTION),
                    (unsigned)FIELD(Word, actor, MOTION_FRAME),
                    (unsigned)(FIELD(uint8_t, actor, DRAWN) & 1),
                    ground_active(actor) ? 1u : 0u,
                    ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE);
                /* Helpful when a synthetic ZL grace replay is mistaken for a
                 * fresh chord: these are the raw and effective pad bits. */
                forge_log(1, "[rise-lance] swap chord input: raw=0x%x held=0x%x pressed=0x%x",
                    (unsigned)restore_held, (unsigned)held, (unsigned)pressed);
            }
        }
    }
    chord_previous = book_chord_held;
    bool treat_as_book_chord = book_chord_held && stale_chord_faces == 0;
    Word suppress = 0, replay = 0;
    bool chord_early_replay = false;
    if (treat_as_book_chord) {
        chord_face_pending = 0;
        chord_face_grace = 0;
        suppress = book_chord;
    } else if (chord_face_pending) {
        Word face = chord_face_pending;
        bool face_held = (held & face) == face;
        if (!face_held || !(held & HUNTER_ZL)) {
            replay = face;
            chord_face_pending = 0;
            chord_face_grace = 0;
            chord_early_replay = true;
        } else if (chord_face_grace > 1) {
            --chord_face_grace;
            suppress = chord_face_pending;
        } else {
            replay = chord_face_pending;
            chord_face_pending = 0;
            chord_face_grace = 0;
        }
    } else {
        Word face_edges = pressed & (HUNTER_X | HUNTER_A);
        if ((held & HUNTER_ZL) &&
            (face_edges == HUNTER_X || face_edges == HUNTER_A)) {
            chord_face_pending = (uint16_t)face_edges;
            chord_face_grace = BOOK_CHORD_GRACE_FRAMES;
            suppress = face_edges;
        }
    }
    if (suppress) {
        held &= ~suppress;
        previous &= ~suppress;
        pressed &= ~suppress;
        released &= ~suppress;
    }
    if (replay) {
        held |= replay | HUNTER_ZL;
        previous &= ~replay;
        pressed |= replay;
        released &= ~replay;
        if (chord_early_replay)
            forge_log(1, "[rise-lance] swap chord grace: released face replay=0x%x",
                (unsigned)replay);
        /* Replaying one face while the other face is still physically held
         * can make the effective buffer look like a full ZL+X+A chord.  Mark
         * that held chord as seen so the next hook call does not queue a
         * spurious book swap (the reported no-input swap-evade twitch). */
        if ((held & book_chord) == book_chord)
            chord_previous = true;
    }
    unsigned state = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    bool drawn = (FIELD(uint8_t, actor, DRAWN) & 1) != 0;
    /* 2.0.199: an absolute art can be started either by our own art request
     * or by the ukemi-c ZL+B escape.  The motion lasts about 78 frames and
     * the weapon callback sees the final frame only in some logs, so buffer
     * X here for the whole art and grant its invulnerability once even when
     * the art was started outside begin_lance_art(). */
    if (preview_actor(actor) && state == 0x4000 && absolute_art(action)) {
        if (absolute_invuln_actor != actor) {
            unsigned absolute_total = native_motion_total(actor);
            if (absolute_total < 80) absolute_total = 80;
            grant_invulnerability(actor, (float)absolute_total);
            forge_log(1, "[rise-lance] absolute art invulnerability: action=%u frames=%u",
                action, absolute_total);
            absolute_invuln_actor = actor;
        }
        if (((restore_held | restore_pressed) & HUNTER_X) &&
            !(restore_held & (HUNTER_ZL | HUNTER_L))) {
            if (absolute_draw_actor != actor) {
                absolute_draw_heading = stick(actor) ?
                    input_direction(actor) : FIELD(uint16_t, actor, HEADING);
                forge_log(1, "[rise-lance] absolute art draw X buffered: action=%u motion=0x%x frame=%.1f",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION),
                    FIELD(float, actor, MOTION_FRAME));
            } else if (stick(actor)) {
                absolute_draw_heading = input_direction(actor);
            }
            absolute_draw_actor = actor;
        }
        /* 2.0.204: ZR during Absolute Evasion asks to cancel into the
         * sheathed draw-guard entry.  Remember the press and its facing; the
         * guard itself is started in forge_onUpdate once the art cancel
         * window opens, through the same 32:7 draw-guard path used by ZR. */
        if ((restore_pressed & HUNTER_ZR) &&
            !(restore_held & (HUNTER_ZL | HUNTER_L))) {
            absolute_guard_heading = stick(actor) ?
                input_direction(actor) : FIELD(uint16_t, actor, HEADING);
            if (absolute_guard_actor != actor)
                forge_log(1, "[rise-lance] absolute art draw guard ZR buffered: action=%u motion=0x%x frame=%.1f",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION),
                    FIELD(float, actor, MOTION_FRAME));
            absolute_guard_actor = actor;
        } else if (absolute_guard_actor == actor &&
                   (restore_held & HUNTER_ZR) && stick(actor)) {
            absolute_guard_heading = input_direction(actor);
        }
    } else {
        if (absolute_invuln_actor == actor) absolute_invuln_actor = 0;
        if (absolute_draw_actor == actor) absolute_draw_actor = 0;
        if (absolute_guard_actor == actor) absolute_guard_actor = 0;
    }
    if (just_combo_ttl && just_combo_actor == actor) {
        if (--just_combo_ttl == 0) {
            just_combo_actor = 0;
            just_combo_heading = 0;
            just_combo_hop_tail = false;
        }
    }
    /* ZR+X+A (guard + both face buttons) is the human-cart chord, but X and A
     * are rarely pressed on the same frame on a controller.  Hide a lone
     * ZR+face press for a few frames so the other face button can arrive and
     * the game sees a real chord; if it does not arrive, replay the lone
     * press so guard poke / tackle / counter keep working. */
    Word guard_faces = HUNTER_X | HUNTER_A;
    bool guard_zr = (held & HUNTER_ZR) != 0;
    bool had_guard_pending = guard_chord_pending != 0;
    bool guard_chord_state = (state == 32 && action <= 1) ||
        ((state == 1 || state == 2) && action <= 5);
    bool attack_chord_state = false;
    if (state == 16 && ground_active(actor) &&
        ground.move >= HOP_F && ground.move <= HOP_LONG)
        guard_chord_state = true;
    /* 2.0.199: after a normal ground attack, ZR+X can also be the first two
     * buttons of the human-cart chord (late A).  Hide the lone face long
     * enough for A to arrive while preserving the attack's combo context. */
    bool attack_chord_move = ground.move == MID || ground.move == HIGH ||
        ground.move == GUARD_POKE || ground.move == SWEEP || ground.move == CROSS ||
        (ground.move >= MID_FROM_LEAP && ground.move <= HIGH_FROM_SWEEP);
    if (state == 16 && ground_active(actor) && attack_chord_move) {
        guard_chord_state = true;
        attack_chord_state = true;
    }
    /* Once ZR has already entered precise guard from an attack/hop, keep a
     * pending face alive for the remaining grace so A can still complete the
     * human-cart chord; if it never arrives, the replayed X uses the saved
     * combo heading in follow_move instead of JUST's free-state direction. */
    if (state == 16 && action == 22 &&
        FIELD(uint16_t, actor, MOTION) == 0x5d8 &&
        just_combo_actor == actor && just_combo_ttl)
        guard_chord_state = true;
    if (chord_single_face_hide && guard_chord_pending) {
        Word pending = guard_chord_pending;
        if (!guard_zr) {
            /* ZR was released before the pairing: replay the face as a
             * normal press instead of throwing the player's input away. */
            guard_chord_pending = 0;
            guard_chord_grace = 0;
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            forge_log(1, "[rise-lance] guard chord grace: guard released face replay=0x%x",
                (unsigned)pending);
        } else if (!guard_chord_state) {
            /* The guard entered hit-stun/recovery (or another non-actionable
             * state) before the other face arrived.  Deliver the face now so
             * the guard-follow queue can keep it. */
            guard_chord_pending = 0;
            guard_chord_grace = 0;
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            forge_log(1, "[rise-lance] guard chord grace: inactive state face replay=0x%x",
                (unsigned)pending);
        } else if ((held & pending) != pending) {
            /* ZR is still held but the face was tapped and released before
             * the grace ended. Replay it once instead of swallowing a quick
             * ZR+X/A tap; otherwise the hunter stays guarding and the input
             * appears ignored. */
            guard_chord_pending = 0;
            guard_chord_grace = 0;
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            forge_log(1, "[rise-lance] guard chord grace: released face replay=0x%x",
                (unsigned)pending);
        } else if ((held & guard_faces) == guard_faces) {
            /* The other face arrived in time: present the first face as a
             * fresh press too, so both faces reach the game on this frame. */
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            guard_chord_pending = 0;
            guard_chord_grace = 0;
            forge_log(1, "[rise-lance] guard chord grace: paired first=0x%x",
                (unsigned)pending);
        } else if (guard_chord_grace > 1) {
            --guard_chord_grace;
            held &= ~pending;
            previous &= ~pending;
            pressed &= ~pending;
            released &= ~pending;
        } else {
            /* No second face: replay the lone press so guard poke, tackle or
             * counter still happen (a few frames later). */
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            guard_chord_pending = 0;
            guard_chord_grace = 0;
            forge_log(1, "[rise-lance] guard chord grace: lone face=0x%x",
                (unsigned)pending);
        }
    }
    if (chord_single_face_hide && !had_guard_pending && !guard_chord_pending && drawn && guard_zr &&
        !(held & HUNTER_ZL) && guard_chord_state) {
        Word face_edges = pressed & guard_faces;
        Word face_held = held & guard_faces;
        if ((face_edges == HUNTER_X || face_edges == HUNTER_A) &&
            face_held != guard_faces) {
            guard_chord_pending = (uint16_t)face_edges;
            guard_chord_grace = attack_chord_state ?
                ATTACK_CHORD_GRACE_FRAMES : GUARD_CHORD_GRACE_FRAMES;
            held &= ~face_edges;
            previous &= ~face_edges;
            pressed &= ~face_edges;
            released &= ~face_edges;
            if (state == 16 && attack_chord_state)
                forge_log(1, "[rise-lance] attack chord grace: pending face=0x%x move=%u frame=%.1f",
                    (unsigned)face_edges, (unsigned)ground.move,
                    FIELD(float, actor, MOTION_FRAME));
            else if (state == 16)
                forge_log(1, "[rise-lance] guard chord grace: hop pending face=0x%x action=%u move=%u",
                    (unsigned)face_edges, action, (unsigned)ground.move);
        }
    }
    /* 2.0.198/210: X+A is the sweep chord, but on a real controller X can
     * reach the input hook a frame before A and the native state machine then
     * starts a plain thrust from the lone X.  Hide the first face for a few
     * frames so the second can arrive; if it does both are presented as a
     * fresh chord.  This now also covers standing idle and grounded weapon
     * actions (not only stick-walking); with both faces already physically
     * held, a fresh press on either face is promoted to a both-face press.
     * A lone face is replayed after the grace, preserving the normal thrust.
     * ZR/ZL chords are excluded so the guard/swap grace logic above stays
     * authoritative. */
    Word sweep_faces = HUNTER_X | HUNTER_A;
    bool sweep_chord_state = drawn && !(held & (HUNTER_ZR | HUNTER_ZL)) &&
        !(FIELD(Word, actor, AIR_STATE) & 0x400) &&
        (((state == 1 || state == 2) && action <= 5) ||
         (state == 16 && ground_active(actor)));
    bool had_sweep_pending = sweep_chord_pending != 0;
    if (chord_single_face_hide && sweep_chord_pending) {
        Word pending = sweep_chord_pending;
        if (!sweep_chord_state || (held & pending) != pending) {
            sweep_chord_pending = 0;
            sweep_chord_grace = 0;
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            forge_log(1, "[rise-lance] sweep chord grace: replay face=0x%x",
                (unsigned)pending);
        } else if ((held & sweep_faces) == sweep_faces) {
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            sweep_chord_pending = 0;
            sweep_chord_grace = 0;
            forge_log(1, "[rise-lance] sweep chord grace: paired first=0x%x",
                (unsigned)pending);
        } else if (sweep_chord_grace > 1) {
            --sweep_chord_grace;
            held &= ~pending;
            previous &= ~pending;
            pressed &= ~pending;
            released &= ~pending;
        } else {
            sweep_chord_pending = 0;
            sweep_chord_grace = 0;
            held |= pending;
            previous &= ~pending;
            pressed |= pending;
            released &= ~pending;
            forge_log(1, "[rise-lance] sweep chord grace: lone face=0x%x",
                (unsigned)pending);
        }
    }
    if (chord_single_face_hide && !had_sweep_pending && !sweep_chord_pending && sweep_chord_state) {
        Word face_edges = pressed & sweep_faces;
        Word face_held = held & sweep_faces;
        if (face_edges == HUNTER_X || face_edges == HUNTER_A) {
            if (face_held == sweep_faces) {
                Word other = sweep_faces ^ face_edges;
                previous &= ~other;
                pressed |= other;
                released &= ~other;
                forge_log(1, "[rise-lance] sweep chord grace: over held face=0x%x",
                    (unsigned)face_edges);
            } else if (face_held == face_edges) {
                sweep_chord_pending = (uint16_t)face_edges;
                sweep_chord_grace = SWEEP_CHORD_GRACE_FRAMES;
                held &= ~face_edges;
                previous &= ~face_edges;
                pressed &= ~face_edges;
                released &= ~face_edges;
                forge_log(1, "[rise-lance] sweep chord grace: pending face=0x%x",
                    (unsigned)face_edges);
            }
        }
    }
    bool guard_combo = (held & HUNTER_ZR) && (held & HUNTER_X) && (held & HUNTER_A);
    bool guard_combo_previous = (previous & HUNTER_ZR) &&
        (previous & HUNTER_X) && (previous & HUNTER_A);
    if (guard_combo && !guard_combo_previous) {
        forge_log(1, "[rise-lance] ZR+X+A queued: state=%u action=%u motion=0x%x frameBits=0x%x drawn=%u ground=%u move=%u",
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            (unsigned)FIELD(Word, actor, MOTION_FRAME),
            (unsigned)(FIELD(uint8_t, actor, DRAWN) & 1),
            ground_active(actor) ? 1u : 0u,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE);
        if (book_shield_charge[active_book]) {
            charge_human_cart_chord_actor = actor;
            charge_human_cart_chord_ttl = 180;
            charge_human_cart_chord_landed = 0;
            forge_log(1, "[rise-lance] charge landing human cart chord queued: book=%s action=%u motion=0x%x landed=%u physics=%u",
                active_book ? "BLUE" : "RED",
                (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                (unsigned)FIELD(uint16_t, actor, MOTION),
                landed(actor) ? 1u : 0u,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE));
        }
    }
    bool can_sprint = !drawn && (state == 1 || state == 2) && action <= 5 &&
        !(FIELD(Word, actor, AIR_STATE) & 0x400u);
    /* Physical R must stay the sprint button for every sheathed movement
     * action.  Running/turning around a monster uses group-2 actions above
     * 5 (e.g. 2:0d, 2:0f); dropping the R bit there made sprint pulse
     * on/off while the stick turned.  Keep the narrow free-state test only
     * for the sheathed-ZR re-press logic. */
    bool sprint_pass = !drawn && (state == 1 || state == 2) &&
        !(FIELD(Word, actor, AIR_STATE) & 0x400u);
    unsigned other_buttons = HUNTER_X | HUNTER_A | HUNTER_B | HUNTER_Y |
        HUNTER_ZL | HUNTER_ZR | HUNTER_L;
    bool sheath_mode = drawn && (held & HUNTER_R) && !(held & other_buttons);
    if (drawn && sheath_mode && !(previous & HUNTER_R)) {
        sheath_actor = actor;
        sheath_wait = true;
    } else if (!sheath_mode) {
        sheath_wait = false;
    }
    unsigned sprint = ((unsigned (*)(void))(uintptr_t)(base + 0x65f93c))();
    unsigned mask = HUNTER_R | HUNTER_ZR | HUNTER_WEAPON_R;
    Word mapped_held = remap_lance_shoulders(held, sprint, drawn, sprint_pass);
    Word mapped_previous = remap_lance_shoulders(previous, sprint, drawn, sprint_pass);
    /* 2.0.179: holding ZL alone in drawn idle/walk makes GU stop the walk to
     * show its art modifier state.  Rise-style movement should keep walking
     * while ZL is held; hide ZL from the native pad only while no face input
     * is present (the physical ZL still drove the swap-chord detector above).
     * When X/A arrives, ZL is presented again on that same frame so the
     * native art command and the current book/chord logic still see ZL+face. */
    /* 2.0.197: log130/user feedback showed sheathed walking (DRAWN=0) still
     * paused under ZL because this hide only applied while drawn.  Apply the
     * same hide to every free walking state; an X/A face still reveals ZL on
     * that same frame for arts/swap. */
    bool free_walk_zl_hide = (state == 1 || state == 2) && action <= 5;
    /* Once a face is pressed the swap-chord detector suppresses it for a few
     * frames while waiting for the other face; keep ZL visible during that
     * grace so the native command scanner is already in its art-modifier
     * state when the lone face is replayed.  ZL conversely stays hidden for
     * the long "just holding ZL while walking" periods. */
    bool zl_walk_show = (((held | pressed) & (HUNTER_X | HUNTER_A)) != 0) ||
        chord_face_pending != 0;
    static bool zl_walk_hidden;
    if (free_walk_zl_hide && (mapped_held & HUNTER_ZL) && !zl_walk_show) {
        mapped_held &= ~HUNTER_ZL;
        mapped_previous &= ~HUNTER_ZL;
        if (!zl_walk_hidden) {
            zl_walk_hidden = true;
            forge_log(1, "[rise-lance] walk ZL hidden (no face input)");
        }
    } else {
        zl_walk_hidden = false;
    }
    bool drawn_actionable = drawn && !(held & HUNTER_ZL) &&
        !(FIELD(Word, actor, AIR_STATE) & 0x400) &&
        (((state == 1 || state == 2) && action <= 5) || (state == 16 && action == 0));
    bool zr_drawn_retrigger = drawn_actionable && (held & HUNTER_ZR) &&
        (previous & HUNTER_ZR) && !zr_drawn_actionable_prev;
    if (step_guard_hold_actor == actor) {
        if (!(held & HUNTER_ZR)) {
            step_guard_hold_actor = 0;
            step_guard_climb_actor = 0;
            step_guard_unmask_actor = 0;
        }
        else zr_drawn_retrigger = false;
    }
    zr_drawn_actionable_prev = drawn_actionable;
    if (zr_drawn_retrigger) {
        mapped_previous &= ~(HUNTER_ZR | HUNTER_R | HUNTER_WEAPON_R);
        forge_log(1, "[rise-lance] drawn ZR held through recovery -> re-press guard");
    }
    /* A sheathed ZR press must look like the vanilla R+X+A weapon-action
     * entry (Lance: draw guard). The shoulder mapping alone did nothing;
     * GU also needs the X+A edges/held bits. Hold them for as long as the
     * physical ZR is held while sheathed, and release them with ZR. Avoid
     * touching ZL so the scroll-swap chord is not disturbed.
     * 2.0.176: retrigger whenever sheathed+ZR becomes actionable again
     * (including recovering from a knockdown), even if the engine's previous
     * ZR bit was reset while the hunter was unactionable. */
    bool zr_sheathed = !drawn && (held & HUNTER_ZR) && !(held & HUNTER_ZL);
    zr_synthetic_faces = zr_sheathed;
    bool zr_previous = !drawn && (previous & HUNTER_ZR);
    bool zr_actionable = zr_sheathed && can_sprint;
    bool zr_retrigger = zr_actionable && !zr_sheath_actionable_prev;
    zr_sheath_actionable_prev = zr_actionable;
    if (zr_retrigger) {
        zr_sheath_age = 0;
        sheathed_guard_actor = actor;
        sheathed_guard_ttl = 120;
        /* 2.0.195: this is a fresh sheathed draw-guard, not a guard-dash/
         * tackle return or a guard hit-reaction.  Clear stale busy/return
         * latches so the precise-guard conversion can happen at action 7. */
        guard_busy_actor = 0;
        guard_busy_age = 0;
        guard_return_actor = 0;
        guard_return_ttl = 0;
    }
    if (zr_sheathed) {
        if (!zr_previous) zr_sheath_age = 1;
        else if (zr_sheath_age < 255) ++zr_sheath_age;
        /* The R/sprint role is only needed for the initial R+X+A edge.
         * Holding it for the whole sheathed guard makes the hunter run for
         * a few frames before the native ZR guard takes over. Keep it for
         * two frames, then leave native ZR guard + WEAPON_R (and X/A). */
        if (sprint == HUNTER_R && zr_sheath_age > 2) {
            mapped_held &= ~HUNTER_R;
            if (zr_sheath_age == 3)
                forge_log(1, "[rise-lance] sheathed ZR sprint pulse ended: holding native ZR guard");
        }
        mapped_held |= HUNTER_X | HUNTER_A;
        if (zr_retrigger) {
            mapped_previous &= ~(HUNTER_ZR | HUNTER_R | HUNTER_WEAPON_R |
                                 HUNTER_X | HUNTER_A);
            pressed |= HUNTER_X | HUNTER_A;
            forge_log(1, "[rise-lance] sheathed ZR held through recovery -> re-press draw guard");
        } else if (zr_previous) {
            mapped_previous |= HUNTER_X | HUNTER_A;
        } else {
            pressed |= HUNTER_X | HUNTER_A;
        }
    } else {
        zr_sheath_age = 0;
        if (!(held & HUNTER_ZR) && sheathed_guard_actor == actor) {
            sheathed_guard_actor = 0;
            sheathed_guard_ttl = 0;
        }
        if (zr_previous) {
            mapped_previous |= HUNTER_X | HUNTER_A;
            released |= HUNTER_X | HUNTER_A;
        }
    }

    if (step_guard_hold_actor == actor) {
        /* 2.0.175: hide guard only during the handoff climb itself.  Once
         * lance_weapon sees the climb end with physical ZR still held it
         * clears this flag and enters the native guard hold directly. */
        mapped_held &= ~mask;
        mapped_previous &= ~mask;
    }
    if (step_guard_unmask_actor == actor) {
        /* ZR was held through the climb.  Pretend the guard bits were held
         * on the previous frame too, so unmasking does not create a fresh
         * synthetic ZR press and another precise-guard/tackle cycle. */
        mapped_previous |= mask;
        step_guard_unmask_actor = 0;
    }
    buttons[1] = mapped_held;
    buttons[2] = mapped_previous;
    buttons[3] = (pressed & ~mask) | ((mapped_held & ~mapped_previous) & mask);
    buttons[4] = (released & ~mask) | ((mapped_previous & ~mapped_held) & mask);
    Word result = native_quest_input(actor);
    buttons[1] = restore_held;
    buttons[2] = restore_previous;
    buttons[3] = restore_pressed;
    buttons[4] = restore_released;
    return result;
}

static bool menu_owns_input(void)
{
    if (forge_graphics_isMenuOpen()) return true;
    Word pad = FIELD(Word, base, PAD_SINGLETON);
    if (!pad) return false;
    unsigned player = FIELD(Word, pad, 0x6b60);
    return player < 9 && (FIELD(Word, pad + player * 0xb50, PAD_HELD) & (PAD_L | PAD_ZL));
}

/* 2.0.198: log131 showed walking still pausing under ZL even after the input
 * hook hid ZL from the mapped quest buttons.  menu_owns_input() reads the raw
 * physical pad, where ZL remains held and was treated as a menu/art modifier
 * by lance_movement.  For walking only, keep L as a camera/menu gate but
 * ignore ZL unless a face button (art/swap modifier) is also held. */
static bool movement_owns_input(Word actor)
{
    if (forge_graphics_isMenuOpen()) return true;
    Word pad = FIELD(Word, base, PAD_SINGLETON);
    if (!pad) return false;
    unsigned player = FIELD(Word, pad, 0x6b60);
    if (player >= 9) return false;
    unsigned held = FIELD(Word, pad + player * 0xb50, PAD_HELD);
    if (held & PAD_L) return true;
    if (!(held & PAD_ZL)) return false;
    unsigned buttons = FIELD(uint16_t, actor, BUTTONS_HELD);
    return (buttons & (HUNTER_X | HUNTER_A)) != 0;
}

/* The Switch Skill Swap chord itself holds ZL. menu_owns_input() treats a
 * held ZL as the native art/menu modifier, which would reject the chord and
 * abort the first swap frame. Only a real open game menu must stop it. */
static bool swap_menu_owns_input(void)
{
    return forge_graphics_isMenuOpen();
}

static bool stick(Word actor)
{
    return FIELD(uint16_t, actor, STICK_MAGNITUDE) >= 50;
}

static uint16_t input_direction(Word actor)
{
    if (!stick(actor)) return FIELD(uint16_t, actor, HEADING);
    Word old = FIELD(Word, actor, TARGET_HEADING);
    call(0x27f678, actor, 0, 0, 0);
    uint16_t direction = FIELD(uint16_t, actor, TARGET_HEADING);
    FIELD(Word, actor, TARGET_HEADING) = old;
    return direction;
}

static void face(Word actor, uint16_t direction)
{
    FIELD(uint16_t, actor, HEADING) = direction;
    FIELD(uint16_t, actor, TARGET_HEADING) = direction;
}

static uint16_t limited_direction(uint16_t heading, uint16_t direction, int limit)
{
    int turn = (int16_t)(direction - heading);
    if (turn > limit) turn = limit;
    if (turn < -limit) turn = -limit;
    return heading + turn;
}

static void turn_toward(Word actor, uint16_t direction, unsigned speed)
{
    uint16_t heading = FIELD(uint16_t, actor, HEADING);
    int step = (int)(speed * FIELD(float, actor, 28));
    face(actor, limited_direction(heading, direction, step));
}

static enum Move relative_direction(uint16_t facing, uint16_t direction)
{
    int turn = (int)(int16_t)(direction - facing);
    if (turn >= -8192 && turn < 8192) return DASH_F;
    if (turn >= 24576 || turn < -24576) return DASH_B;
    return turn > 0 ? DASH_L : DASH_R;
}

static enum Move dash_direction(Word actor, uint16_t direction)
{
    return relative_direction(FIELD(uint16_t, actor, HEADING), direction);
}

static bool is_hop(enum Move move)
{
    return move >= HOP_F && move <= HOP_LONG;
}

static unsigned hop_preinput_frame(enum Move move)
{
    return (move == HOP_L || move == HOP_R) ?
        HOP_SIDE_PREINPUT_FRAME : HOP_PREINPUT_FRAME;
}

/* 2.0.174: backsteps (HOP_B and the long backstep HOP_LONG) must not be
 * converted into the native down-step jump.  They keep their normal
 * backstep clip; forward and side hops still use the down-step jump. */
static bool is_backstep_hop(enum Move move)
{
    return move == HOP_B || move == HOP_LONG;
}

/* 2.0.139: movement actions that should cross small stair/terrain steps.
 * 2.0.175: Leaping Thrust LEAP (0x5e2) is also protected on downward steps.
 * Log113 showed a guard-dash -> A follow-up starting LEAP at a step, then the
 * engine replacing its frame-0 motion with 0x56b (the old "mystery sweep").
 * Treating LEAP like the other step moves requests the native action38 jump
 * instead, matching the existing down-step airborne handling.
 * 2.0.177: log115 showed a HOP_F -> X follow-up starting MID in the same
 * situation: motion0x5d9 at the step was replaced by 0x56b on the next frame.
 * MID/HIGH join the protection so the hop's follow-up attack also takes the
 * native down-step jump instead of the mystery sweep. */
static bool is_step_move(enum Move move)
{
    return is_hop(move) || (move >= DASH_F && move <= DASH_B) || move == TACKLE ||
        move == LEAP || move == MID || move == HIGH || is_swap_evade(move);
}

/* 2.0.164/2.0.168: forward hop HOP_F, forward guard dash DASH_F and shield
 * tackle TACKLE may hand a real high step to the native climb.  Side/back
 * hops and side/back guard dashes are still excluded. */
static bool is_climb_step_move(enum Move move)
{
    return move == HOP_F || move == DASH_F || move == TACKLE;
}

static bool is_step_motion(unsigned motion)
{
    switch (motion) {
    case 0x5d9: case 0x5da:
    case 0x5dc: case 0x5df: case 0x5e0: case 0x5e1: case 0x5e2: case 0x5e4:
    case 0x5f9: case 0x5fa: case 0x5fb: case 0x5fd: case 0x5fe:
    case 0x51b: case 0x51c: case 0x51d: case 0x51e:
        return true;
    default: return false;
    }
}

typedef float (__attribute__((pcs("aapcs-vfp"))) *LanceFloorHeight)(Word, const float *,
    const float *, Word, uint8_t *, Word, Word, void *);

/* 2.0.146: query the game's floor directly with a wider vertical window.
 * GU's own FLOOR_Y stayed on the upper platform (109.8) while the hop went
 * off a 117-unit step to -7.0 (log 86), so reading FLOOR_Y was too late.
 * This follows the allowed riseTachi floor_height use (base+0x49b4c). */
static bool probe_step_floor(Word actor, float *target, float *diff)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    _Alignas(16) float lower[4] = {x, y - 130.f, z, 0.f};
    _Alignas(16) float upper[4] = {x, y + 30.f, z, 0.f};
    _Alignas(16) float up_lower[4] = {x, y - 30.f, z, 0.f};
    _Alignas(16) float up_upper[4] = {x, y + 130.f, z, 0.f};
    uint8_t down_found = 0, up_found = 0;
    float down = floor_height(actor, lower, upper, area, &down_found, 0, 0, 0);
    float up = floor_height(actor, up_lower, up_upper, area, &up_found, 0, 0, 0);
    bool have_down = down_found && y - down > 0.5f && y - down <= 120.f;
    bool have_up = up_found && up - y > 0.5f && up - y <= 120.f;
    if (have_down && have_up) {
        if (y - down <= up - y) have_up = false;
        else have_down = false;
    }
    if (have_down) {
        *target = down;
        *diff = y - down;
        return true;
    }
    if (have_up) {
        *target = up;
        *diff = up - y;
        return true;
    }
    return false;
}

/* 2.0.196: probe_step_floor only reports a step when the height difference is
 * >0.5 and <=120, so it returns false on flat ground too.  For the backstep
 * empty-air check use a direct near-floor test.  2.0.198 widened it to 130,
 * but 2.0.199/user says the backstep still floats when going down steps; the
 * requested downward threshold is 50.  A floor up to 50 below the feet now
 * counts as support; beyond that the backstep takes the natural fall branch.
 * 2.0.217 also returns the current drop so a supported-but-hovering backstep
 * can fall when the slope ahead keeps dropping. */
static bool probe_floor_drop_near(Word actor, float *drop)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    _Alignas(16) float lower[4] = {x, y - 50.f, z, 0.f};
    _Alignas(16) float upper[4] = {x, y + 30.f, z, 0.f};
    uint8_t found = 0;
    float below = floor_height(actor, lower, upper, area, &found, 0, 0, 0);
    if (!found) return false;
    *drop = y - below;
    return true;
}

static bool probe_floor_near(Word actor)
{
    float drop = 0.f;
    return probe_floor_drop_near(actor, &drop);
}

static enum Move hop_direction(Word actor, bool directed, uint16_t heading, bool big_backstep)
{
    if (!directed) return HOP_B;
    switch (dash_direction(actor, heading)) {
    case DASH_F: return HOP_F;
    case DASH_L: return HOP_L;
    case DASH_R: return HOP_R;
    default: return big_backstep ? HOP_LONG : HOP_B;
    }
}

/* 2.0.151: when a directional hop leaves a step, make the native jump face
 * the direction the hunter actually hopped.  The hop keeps its starting
 * facing for the ground clip, so HOP_B/L/R otherwise enter action38 looking
 * the old way.  relative_direction() defines positive turns as left. */
static uint16_t hop_step_facing(enum Move move, uint16_t hop_heading)
{
    switch (move) {
    case HOP_L: return (uint16_t)(hop_heading + 0x4000u);
    case HOP_R: return (uint16_t)(hop_heading - 0x4000u);
    case HOP_B: case HOP_LONG: return (uint16_t)(hop_heading + 0x8000u);
    default: return hop_heading;
    }
}

static float lance_sine(uint16_t heading)
{
    int angle = (int16_t)heading;
    if (angle > 16384) angle = 32768 - angle;
    if (angle < -16384) angle = -32768 - angle;
    float x = (float)angle * (3.14159265f / 32768.f);
    float x2 = x * x;
    return x * (1.f + x2 * (-1.f / 6.f + x2 * (1.f / 120.f - x2 / 5040.f)));
}

/* 2.0.233: turn a world-space displacement into the 16-bit heading used by
 * face/probe_cliff_ahead.  The swap-evade clips are diagonal and their
 * instantaneous direction changes through the clip, so a fixed +/-90 degree
 * value makes the cliff jump visibly slanted away from the movement. */
static uint16_t heading_from_vector(float dx, float dz)
{
    if (dx == 0.f && dz == 0.f) return 0;
    uint16_t best = 0;
    float best_dot = -1e30f;
    for (unsigned i = 0; i < 256; ++i) {
        uint16_t h = (uint16_t)(i * 256u);
        float vx = lance_sine(h);
        float vz = lance_sine((uint16_t)(h + 0x4000u));
        float dot = vx * dx + vz * dz;
        if (dot > best_dot) {
            best_dot = dot;
            best = h;
        }
    }
    return best;
}

/* Remember a short trail of actor positions during a swap evade.  Three
 * frames (~50 ms at 60 Hz) smooth the authored root-motion steps enough to
 * give the direction the hunter was actually moving just before the cliff
 * probe fires. */
static void update_swap_evade_direction(Word actor)
{
    if (!ground_active(actor) || !is_swap_evade(ground.move)) return;
    float x = FIELD(float, actor, POSITION_X);
    float z = FIELD(float, actor, POSITION_Z);
    unsigned next = ground.swap_evade_hist_next & 3u;
    ground.swap_evade_hist_x[next] = x;
    ground.swap_evade_hist_z[next] = z;
    if (ground.swap_evade_hist_count < 4) ++ground.swap_evade_hist_count;
    ground.swap_evade_hist_next = (uint8_t)((next + 1u) & 3u);
    if (ground.swap_evade_hist_count < 2) return;
    unsigned oldest = (ground.swap_evade_hist_next + 4u -
        ground.swap_evade_hist_count) & 3u;
    float dx = x - ground.swap_evade_hist_x[oldest];
    float dz = z - ground.swap_evade_hist_z[oldest];
    if (dx * dx + dz * dz > 0.25f) {
        ground.swap_evade_dir_x = dx;
        ground.swap_evade_dir_z = dz;
        ground.swap_evade_dir_live = true;
    }
}

static uint16_t step_move_facing(Word actor)
{
    if (is_hop(ground.move)) return hop_step_facing(ground.move, ground.hop_heading);
    if (stick(actor)) return input_direction(actor);
    return FIELD(uint16_t, actor, HEADING);
}

/* 2.0.166 originally required >=100 after log105's false handoffs. 2.0.174:
 * log112 showed real step candidates at 87.9..99.5 (dist64), and an 88.3
 * step was later climbed by native 137; the noise candidates in that log
 * were only 1.1..3.5.  The user asked to try 50 as a longer-term experiment.
 * The native field request still decides whether the climb actually starts. */
static bool probe_high_step_ahead_limit(Word actor, uint16_t direction,
                                        float limit, float *height,
                                        float *distance)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    static const float distances[] = {16.f, 32.f, 48.f, 64.f, 96.f, 128.f, 160.f,
                                      224.f, 320.f, 448.f, 640.f, 896.f};
    unsigned count = (unsigned)(sizeof(distances) / sizeof(distances[0]));
    static const float slope_samples[2] = {0.5f, 0.75f};
    for (unsigned i = 0; i < count && distances[i] <= limit; ++i) {
        float px = x + lance_sine(direction) * distances[i];
        float pz = z + lance_sine((uint16_t)(direction + 0x4000u)) * distances[i];
        _Alignas(16) float lower[4] = {px, y + 50.f, pz, 0.f};
        _Alignas(16) float upper[4] = {px, y + 260.f, pz, 0.f};
        uint8_t found = 0;
        float up = floor_height(actor, lower, upper, area, &found, 0, 0, 0);
        if (found && up - y >= 50.f && up - y <= 260.f) {
            /* 2.0.216: a continuous slope can exceed the 50-unit lower bound
             * farther ahead and look like a high step (log140: 127.9 units at
             * 64, 136.7 at 128).  Reject the candidate when the floor between
             * the hunter and the candidate is itself an intermediate height:
             * a real step has either the low floor or the top at those points. */
            bool slope = false;
            for (unsigned j = 0; j < 2; ++j) {
                float mid_distance = distances[i] * slope_samples[j];
                float mx = x + lance_sine(direction) * mid_distance;
                float mz = z + lance_sine((uint16_t)(direction + 0x4000u)) * mid_distance;
                _Alignas(16) float mid_lower[4] = {mx, y + 8.f, mz, 0.f};
                _Alignas(16) float mid_upper[4] = {mx, y + 260.f, mz, 0.f};
                uint8_t mid_found = 0;
                float mid_up = floor_height(actor, mid_lower, mid_upper, area,
                                            &mid_found, 0, 0, 0);
                if (mid_found && mid_up > y + 8.f && mid_up < up - 8.f) {
                    slope = true;
                    break;
                }
            }
            if (slope) continue;
            *height = up;
            *distance = distances[i];
            return true;
        }
    }
    return false;
}

static bool probe_high_step_ahead(Word actor, uint16_t direction, float *height,
                                  float *distance)
{
    return probe_high_step_ahead_limit(actor, direction, 160.f, height, distance);
}

/* 2.0.170 diagnostic only: if no 50..260 step was accepted, show the
 * nearest higher surface that exists below that lower bound.  This tells us
 * whether an apparent "missed step" is really below 50 or a direction issue. */
static bool probe_surface_candidate(Word actor, uint16_t direction, float *height,
                                    float *distance)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    static const float distances[7] = {16.f, 32.f, 48.f, 64.f, 96.f, 128.f, 160.f};
    for (unsigned i = 0; i < 7; ++i) {
        float px = x + lance_sine(direction) * distances[i];
        float pz = z + lance_sine((uint16_t)(direction + 0x4000u)) * distances[i];
        _Alignas(16) float lower[4] = {px, y + 1.f, pz, 0.f};
        _Alignas(16) float upper[4] = {px, y + 1000.f, pz, 0.f};
        uint8_t found = 0;
        float up = floor_height(actor, lower, upper, area, &found, 0, 0, 0);
        if (found && up - y > 1.f) {
            *height = up;
            *distance = distances[i];
            return true;
        }
    }
    return false;
}

/* 2.0.185: a forward hop that reaches a cliff edge can slow to a stop while
 * still grounded; its ordinary floor probe only sees the upper floor under
 * the feet, and the upward step probe finds nothing.  Look a short distance
 * ahead with a deep vertical window so a real drop can trigger the same
 * native action38 down-step jump that shield tackle/guard dash already gets. */
static bool probe_cliff_ahead(Word actor, uint16_t direction, float *drop,
                              float *distance)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    static const float distances[7] = {16.f, 32.f, 48.f, 64.f, 96.f, 128.f, 160.f};
    static const float slope_samples[2] = {0.5f, 0.75f};
    for (unsigned i = 0; i < 7; ++i) {
        float px = x + lance_sine(direction) * distances[i];
        float pz = z + lance_sine((uint16_t)(direction + 0x4000u)) * distances[i];
        _Alignas(16) float lower[4] = {px, y - 2500.f, pz, 0.f};
        _Alignas(16) float upper[4] = {px, y + 20.f, pz, 0.f};
        uint8_t found = 0;
        float below = floor_height(actor, lower, upper, area, &found, 0, 0, 0);
        if (found && y - below > 30.f) {
            /* 2.0.216: the same continuous-slope guard for downward probes.
             * log140 showed 30..36-unit drops over 128..160 units on a slope
             * being mistaken for a cliff and forcing action38. */
            bool slope = false;
            float slope_drop = y - below;
            for (unsigned j = 0; j < 2; ++j) {
                float mid_distance = distances[i] * slope_samples[j];
                float mx = x + lance_sine(direction) * mid_distance;
                float mz = z + lance_sine((uint16_t)(direction + 0x4000u)) * mid_distance;
                _Alignas(16) float mid_lower[4] = {mx, y - 2500.f, mz, 0.f};
                _Alignas(16) float mid_upper[4] = {mx, y + 20.f, mz, 0.f};
                uint8_t mid_found = 0;
                float mid_below = floor_height(actor, mid_lower, mid_upper, area,
                                               &mid_found, 0, 0, 0);
                if (mid_found && y - mid_below > 8.f &&
                    y - mid_below < slope_drop - 8.f) {
                    slope = true;
                    break;
                }
            }
            if (slope) continue;
            *drop = y - below;
            *distance = distances[i];
            return true;
        }
    }
    return false;
}

/* 2.0.217: the guarded probe above intentionally ignores continuous slopes
 * for forward/side hops, whose step handling already follows the floor.  A
 * backstep can leave the floor while its custom clip keeps playing at
 * physics 0; on a down-slope the near-floor test can still report support.
 * Look for any lower surface ahead (without the slope filter) so the
 * backstep can enter the native fall chain before the clip ends. */
static bool probe_downslope_ahead(Word actor, uint16_t direction, float *drop,
                                  float *distance)
{
    Word area = FIELD(uint8_t, actor, ROLL_AREA);
    float x = FIELD(float, actor, POSITION_X);
    float y = FIELD(float, actor, POSITION_Y);
    float z = FIELD(float, actor, POSITION_Z);
    LanceFloorHeight floor_height = (LanceFloorHeight)(uintptr_t)(base + 0x49b4c);
    static const float distances[7] = {16.f, 32.f, 48.f, 64.f, 96.f, 128.f, 160.f};
    for (unsigned i = 0; i < 7; ++i) {
        float px = x + lance_sine(direction) * distances[i];
        float pz = z + lance_sine((uint16_t)(direction + 0x4000u)) * distances[i];
        _Alignas(16) float lower[4] = {px, y - 2500.f, pz, 0.f};
        _Alignas(16) float upper[4] = {px, y + 20.f, pz, 0.f};
        uint8_t found = 0;
        float below = floor_height(actor, lower, upper, area, &found, 0, 0, 0);
        if (found && y - below > 30.f) {
            *drop = y - below;
            *distance = distances[i];
            return true;
        }
    }
    return false;
}

static bool native_evade(unsigned action)
{
    return action == 6 || action == 13 || action == 14 || action == 55 || action == 85 || action == 86 ||
        (action >= 158 && action <= 160);
}

static void close_hit(Word actor)
{
    if (ground.hit_live && FIELD(uint16_t, actor, HIT_ID) == ground.hit_id)
        FIELD(uint8_t, actor, HIT_ENABLE) = 0;
    ground.hit_live = false;
}

static void clear_ground(Word actor)
{
    close_hit(actor);
    if (in_carrier(actor)) FIELD(Word, actor, ACTION_FLAGS) &= ~(GUARD_FLAG | ARMOR_FLAG);
    ground.actor = 0;
    ground.move = NONE;
    ground.stamina_hold_live = false;
    ground.dash_stamina_spent = 0.f;
    ground.dash_recovery_live = false;
    ground.shield_run_stamina_live = false;
    ground.sky_to = 0;
}

static void stamina(Word actor, float amount)
{
    ((SpendStamina)(uintptr_t)(base + 0x2a3e50))(actor, 0, amount);
}

/* 2.0.223: SpendStamina(actor, 0, amount) treats amount as a per-second rate
 * and multiplies it by actor+0x1c.  Passing a one-shot cost through the old
 * helper therefore debited only amount * dt (the hop's -12.5 became about
 * -0.2).  The native flag 1 selects an immediate cost and keeps the game's
 * own stamina-cost modifiers/clamping. */
static void stamina_instant(Word actor, float amount)
{
    ((SpendStamina)(uintptr_t)(base + 0x2a3e50))(actor, 1, amount);
}

/* 2.0.224/2.0.226: natural stamina recovery refilled a large part of the
 * hop cost while the custom hop clip was still playing (log147 then:
 * 600->520, then 582 before the very next hop).  Native dodges do not recover
 * during the roll, so pin the post-cost value until ground clears. */
static void hold_move_stamina(Word actor)
{
    if (!ground.stamina_hold_live || !is_hop(ground.move)) return;
    float current = FIELD(float, actor, STAMINA);
    if (current > ground.stamina_hold_cap)
        FIELD(float, actor, STAMINA) = ground.stamina_hold_cap;
    else
        ground.stamina_hold_cap = current;
}

/* 2.0.230: the guard dash ("冲刺步") is different from the hop: Rise does not
 * stop recovery during it, but the recovery runs at about half speed.  Keep
 * letting the game recover, then keep only half of each positive change since
 * the previous sample (the negative changes are passed through unchanged). */
static void halve_dash_recovery(Word actor)
{
    if (!ground.dash_recovery_live || !ground_active(actor) ||
        ground.move < DASH_F || ground.move > DASH_B) return;
    float current = FIELD(float, actor, STAMINA);
    float previous = ground.dash_recovery_prev;
    if (current > previous) {
        current = previous + (current - previous) * .5f;
        FIELD(float, actor, STAMINA) = current;
    }
    ground.dash_recovery_prev = current;
}

static bool play_lance_motion(Word actor, unsigned slot, float start, float speed, unsigned blend)
{
    PlayMotion play = (PlayMotion)(uintptr_t)FIELD(Word, FIELD(Word, actor, 0), 0xc4);
    play(actor, 0, 5000 + slot, blend ? 0x81 : 0, blend ? (float)blend : 0.f, start, speed);
    return FIELD(uint16_t, actor, MOTION) == 0x500 + slot;
}

static bool motion_ended(Word actor, float frame, unsigned last)
{
    return frame >= last || (FIELD(uint8_t, actor, MOTION + 2) & 4);
}

static float sweep_speed(bool charged)
{
    return charged ? 1.30f : .95f;
}

static bool begin_move_at(Word actor, enum Move move, unsigned count, unsigned blend, float start)
{
    /* 2.0.230: remember a guard dash's exact stamina cost before starting a
     * new move.  A late ZR+X+A chord turns that dash into Shield Charge; the
     * dash was only the first half of the chord, so refund its cost once. */
    bool from_dash = ground_active(actor) &&
        ground.move >= DASH_F && ground.move <= DASH_B;
    float dash_refund = from_dash ? ground.dash_stamina_spent : 0.f;
    bool sky_follow = ground_active(actor) &&
        ((move == SKY_DOWN && ground.move == SKY_UP) || (move == SKY_LAND && ground.move == SKY_DOWN));
    if (!preview_actor(actor) || (FIELD(uint8_t, actor, PHYSICS_MODE) && !sky_follow)) return false;
    const struct Motion *motion = &ground_motions[move];
    Word bank = FIELD(Word, preview, MOTION_DATA);
    if (!FIELD(Word, bank, 8 + 4 * motion->slot)) return false;

    bool dash = move >= DASH_F && move <= DASH_B;
    float available_stamina = FIELD(float, actor, STAMINA);
    if (move == SHIELD_RUN && from_dash && dash_refund > 0.f)
        available_stamina += dash_refund;
    if ((is_hop(move) || dash || move == SHIELD_RUN) && available_stamina <= 0.f)
        return false;
    bool charged = move == SWEEP && ground.move == CHARGE && ground.charged;
    float speed = move == CHARGE ? 1.10f : move == SWEEP ? sweep_speed(charged) : 1.f;
    if (ground_active(actor)) clear_ground(actor);
    unsigned action = action_for(move);
    if (FIELD(uint16_t, actor, ACTION_GROUP) != 16 || FIELD(uint16_t, actor, ACTION_NO) != action)
        native_action(actor, 16, action, 0);
    if (FIELD(uint16_t, actor, ACTION_GROUP) != 16 || FIELD(uint16_t, actor, ACTION_NO) != action) return false;

    call(0x282fd8, actor, 0, !motion->guard_end, 0);
    if (!play_lance_motion(actor, motion->slot, start, speed, blend ? blend - 2 : 0)) return false;

    ground.actor = actor;
    ground.move = move;
    ground.dash_stamina_spent = 0.f;
    ground.dash_recovery_live = false;
    ground.shield_run_stamina_live = false;
    if (move == SHIELD_RUN && from_dash && dash_refund > 0.f) {
        float refund_before = FIELD(float, actor, STAMINA);
        stamina_instant(actor, dash_refund);
        float refund_after = FIELD(float, actor, STAMINA);
        forge_log(1, "[rise-lance] guard dash -> shield charge stamina refund: amount=%.1f before=%.1f after=%.1f",
            (double)dash_refund, (double)refund_before, (double)refund_after);
    }
    if (move == POWER_START) {
        power_guard_drain_actor = actor;
        power_guard_drain_cap = FIELD(float, actor, STAMINA);
        power_guard_drain_bucket = (unsigned)(power_guard_drain_cap / 100.f);
        forge_log(1, "[rise-lance] power guard stamina drain start: stamina=%.1f",
            (double)power_guard_drain_cap);
    }
    if (is_hop(move)) ground.hop_heading = FIELD(uint16_t, actor, HEADING);
    ground.step_direction = step_move_facing(actor);
    ground.step_x = FIELD(float, actor, POSITION_X);
    ground.step_z = FIELD(float, actor, POSITION_Z);
    ground.step_frame = FIELD(float, actor, MOTION_FRAME);
    ground.step_forward = 0.f;
    ground.step_peak = 0.f;
    ground.step_slow = 0;
    ground.step_armed = false;
    ground.step_skip = false;
    ground.step_monster_push = false;
    ground.count = count;
    ground.buffered = WAIT;
    ground.hit_index = 0;
    leap_contact.target = 0;
    ground.hit_shaken = false;
    ground.sound_cue = 0;
    ground.fx_cue = 0;
    ground.art_slot = 2;
    ground.charged = charged;
    ground.sweep_charge = 0.f;
    ground.sweep_charge_stage = 0;
    ground.blocked = false;
    ground.sweep_released = false;
    ground.aim_attack = false;
    if (is_swap_move(move)) FIELD(uint8_t, actor, HIT_ENABLE) = 0;
    if (motion->guard_end) FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
    if (move == CHARGE || move == SWEEP) FIELD(Word, actor, ACTION_FLAGS) |= ARMOR_FLAG;
    if (dash) {
        float dash_stamina_before = FIELD(float, actor, STAMINA);
        /* 2.0.226: the guard dash ("冲刺步") has the same 160-point cost and
         * in-move recovery hold as the hop. */
        stamina_instant(actor, -160.f);
        float dash_stamina_after = FIELD(float, actor, STAMINA);
        ground.dash_stamina_spent = dash_stamina_before > dash_stamina_after ?
            dash_stamina_before - dash_stamina_after : 0.f;
        ground.dash_recovery_prev = FIELD(float, actor, STAMINA);
        ground.dash_recovery_live = true;
        forge_log(1, "[rise-lance] dash stamina cost: move=%u before=%.1f after=%.1f",
            (unsigned)move, (double)dash_stamina_before,
            (double)dash_stamina_after);
    }
    if (move == SHIELD_RUN) {
           /* 2.0.232: Shield Charge has no free run.  Its continuous drain is
            * handled in update_ground with a decreasing cap so natural recovery
            * cannot cancel it.  The user measured it at about half the native
            * Dash Attack drain at 1 point/frame, so use two internal points per
            * 60 Hz frame (about 30 displayed stamina/s; full 600 lasts ~5 s). */
        ground.shield_run_stamina_cap = FIELD(float, actor, STAMINA);
        ground.shield_run_stamina_bucket =
            (unsigned)(ground.shield_run_stamina_cap / 100.f);
        ground.shield_run_stamina_live = true;
        forge_log(1, "[rise-lance] shield charge stamina drain start: stamina=%.1f",
            (double)ground.shield_run_stamina_cap);
    }
    if (is_hop(move)) {
        call(0x2a6844, actor, 0, 0, 0);
        float hop_stamina_before = FIELD(float, actor, STAMINA);
        /* 2.0.225: after 2.0.224's recovery lock, the user judged the 80
         * point cost to be about half the native evade cost and doubled it
         * to 160; 2.0.226 keeps that cost for both hops and guard dashes. */
        stamina_instant(actor, -160.f);
        ground.stamina_hold_cap = FIELD(float, actor, STAMINA);
        ground.stamina_hold_live = true;
        forge_log(1, "[rise-lance] hop stamina cost: move=%u before=%.1f after=%.1f",
            (unsigned)move, (double)hop_stamina_before,
            (double)FIELD(float, actor, STAMINA));
    }
    if (dash || move == TACKLE) {
        guard_return_actor = actor;
        guard_return_ttl = 150;
    } else if (guard_return_actor == actor) {
        guard_return_actor = 0;
        guard_return_ttl = 0;
    }
    guard_queue_actor = 0;
    guard_queue_input = WAIT;
    return true;
}

static bool begin_move(Word actor, enum Move move, unsigned count, unsigned blend)
{
    return begin_move_at(actor, move, count, blend, 0.f);
}

static void clear_just_combo(void)
{
    just_combo_actor = 0;
    just_combo_heading = 0;
    just_combo_ttl = 0;
    just_combo_hop_tail = false;
}

static bool hop_free_tail(Word actor, enum Move move)
{
    if (!is_hop(move)) return false;
    const struct Motion *motion = &ground_motions[move];
    return FIELD(float, actor, MOTION_FRAME) >= (float)motion->follow;
}

static Word begin_guard(Word actor, Word param)
{
    if (!just_combo_pending) {
        if (ground_active(actor) && ground.move != JUST) {
            just_combo_actor = actor;
            just_combo_heading = FIELD(uint16_t, actor, HEADING);
            just_combo_ttl = 120;
            just_combo_hop_tail = hop_free_tail(actor, ground.move);
        } else {
            clear_just_combo();
        }
    } else {
        just_combo_pending = false;
    }
    /* Continuously holding guard after a guard dash / shield tackle must
     * stay in the native guard-hold state.  A guard request during that
     * return must not start the precise-guard (JUST) shake animation. */
    if (guard_return_actor == actor &&
        (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button())) {
        forge_log(1, "[rise-lance] guard return: stay hold (precise guard suppressed)");
        return native_action(actor, 32, 1, 0);
    }
    /* 2.0.209: any action chaining into a precise-guard book may choose the
     * guard facing with the left stick.  The just-combo original attack
     * heading has already been saved by begin_guard_combo, so this only
     * changes the facing of the guard itself. */
    if (book_precise_guard[active_book] && stick(actor)) {
        uint16_t guard_direction = input_direction(actor);
        forge_log(1, "[rise-lance] precise guard facing stick: heading=%u -> %u",
            (unsigned)FIELD(uint16_t, actor, HEADING), (unsigned)guard_direction);
        face(actor, guard_direction);
    }
    if (book_precise_guard[active_book] && begin_move(actor, JUST, 0, 6)) return 0;
    return native_action(actor, 32, 0, param);
}

/* 2.0.199: remember the ground attack/hop facing while a guard input cancels
 * it.  JUST may appear for a few frames before a late X arrives; following
 * guard dash should keep the attack's combo-relative direction instead of
 * turning into a free-state forward dash. */
static Word begin_guard_combo(Word actor)
{
    just_combo_actor = actor;
    just_combo_heading = FIELD(uint16_t, actor, HEADING);
    just_combo_ttl = 120;
    just_combo_hop_tail = ground_active(actor) && hop_free_tail(actor, ground.move);
    just_combo_pending = true;
    clear_ground(actor);
    return begin_guard(actor, 0);
}

static void finish_move(Word actor, unsigned group, unsigned action)
{
    guard_queue_actor = 0;
    guard_queue_input = WAIT;
    clear_ground(actor);
    native_action(actor, group, action, 0);
}

/* 2.0.178: the action dispatcher uses different vtable slots per group:
 * group1 (idle/climb) -> +0x318, group2 (walk/arrival) -> +0x31c,
 * group16 (weapon) -> +0x320, group32 (guard) -> +0x328.  Until now the
 * climb-start detector and guard restore both lived only in lance_weapon
 * (group16), so a handoff into group1/137 never set step_guard_climb_actor
 * and the post-climb group1/2 idle never ran the restore at all.  log116's
 * five handoffs still produced zero restore logs because of this coverage
 * gap, not because the physical ZR test was wrong.  Keep the detector and
 * restore in one helper called from the group1, group2 and group16
 * handlers; raw_input_held is the physical ZR captured before any mask. */
static bool step_guard_update(Word actor)
{
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    unsigned held = raw_input_actor == actor ? raw_input_held : 0u;
    if (step_guard_hold_actor == actor && step_guard_climb_actor != actor &&
        group == 1 && (action == 137 || action == 138) &&
        (motion == 0x53d || motion == 0x79)) {
        step_guard_climb_actor = actor;
        forge_log(1, "[rise-lance] step guard climb starts: state=%u/%u motion=0x%x",
            group, action, motion);
    }
    bool climb_restore_idle = (group == 1 || group == 2) && action <= 5;
    bool climb_restore_recovery = group == 16 && action == 87;
    if (step_guard_hold_actor == actor && step_guard_climb_actor == actor &&
        (held & HUNTER_ZR) && preview_actor(actor) &&
        FIELD(uint8_t, actor, PHYSICS_MODE) == 0 && !menu_owns_input() &&
        (climb_restore_idle || climb_restore_recovery)) {
        step_guard_hold_actor = 0;
        step_guard_climb_actor = 0;
        step_guard_unmask_actor = actor;
        guard_return_actor = 0;
        guard_return_ttl = 0;
        guard_queue_actor = 0;
        guard_queue_input = WAIT;
        charge_chord_actor = 0;
        charge_chord_ttl = 0;
        if (drawn_climb_b_block_actor == actor) drawn_climb_b_block_actor = 0;
        forge_log(1, "[rise-lance] step climb done -> native guard hold: state=%u/%u motion=0x%x ZR held",
            group, action, motion);
        finish_move(actor, 32, 1);
        FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
        return true;
    }
    return false;
}

static void advance_move(Word actor, enum Move move, unsigned count)
{
    /* The last two GU blend ticks are applied by the motion dispatcher. */
    unsigned blend = move == SKY_LAND ? 0 : LANCE_TRANSITION_BLEND + 2;
    if (!begin_move(actor, move, count, blend)) {
        if (ground_active(actor)) clear_ground(actor);
        native_action(actor, 1, 0, 0);
    }
}

/* 2.0.241: Spiral Thrust and Skyward Thrust must use the direction recorded
 * when their art command was accepted.  Later stick movement must not replace
 * that captured aim during the buffered activation or the opening clip. */
static bool art_uses_recorded_direction(unsigned id)
{
    return id == ART_SPIRAL || id == ART_SKYWARD;
}

static bool begin_lance_art(Word actor, unsigned slot, uint16_t direction)
{
    if (!arts_ready || slot >= 2) return false;
    unsigned id = equipped_art(slot);
    /* 2.0.275: Hunter Arts are disabled throughout the human-cart CHARGE
     * state.  The native art request and the custom ZL paths all converge
     * here, so one gate covers every entry. */
    if (ground_active(actor) && ground.move == CHARGE) {
        forge_log(1, "[rise-lance] art blocked during human cart: slot=%u id=%u state=%u action=%u motion=0x%x",
            slot, id,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION));
        return false;
    }
    if (absolute_art(id)) {
        /* 2.0.214: Absolute Evasion/Readiness are common hunter arts and may
         * be used with the lance sheathed.  The native 0x4000 action handles
         * the weapon state; do not require DRAWN here.  Other ported arts
         * still require the lance to be drawn. */
        if (!call(0x2a26c8, actor, slot, 0, 0)) return false;
        FIELD(Word, actor, ART_SELECTION) = slot;
        clear_ground(actor);
        // Absolute Evasion / Readiness move along the hunter's facing.
        // Apply the captured stick heading before starting the native art.
        face(actor, direction);
        native_action(actor, 0x4000, id, 0x40);
        /* 2.0.199: ensure the absolute art has invulnerability even when the
         * native wrapper does not apply it through our direct action call. */
        grant_invulnerability(actor, 80.f);
        /* 2.0.181: using any art clears the whole shared gauge, not just its
         * own cost (the native absolute path is cleared explicitly as well). */
        FIELD(uint16_t, actor, ART_POINTS + 2*slot) = 0;
        art_charge_stored[slot] = 0;
        art_charge_carry[slot] = 0.f;
        forge_log(1, "[rise-lance] art start: slot=%u id=%u absolute sheathed=%u",
            slot, id, (unsigned)(!(FIELD(uint8_t, actor, DRAWN) & 1)));
        return true;
    }
    if (!(FIELD(uint8_t, actor, DRAWN) & 1)) return false;
    unsigned idx = art_index(id);
    if (idx == 3 || FIELD(uint16_t, actor, ART_POINTS + 2*slot) < lance_arts[idx].cost) return false;
    static const enum Move start[] = {ANCHOR, SPIRAL, SKY_START};
    unsigned from_move = ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE;
    uint16_t before_heading = FIELD(uint16_t, actor, HEADING);
    if (!begin_move(actor, start[idx], 0, LANCE_TRANSITION_BLEND + 2)) return false;
    if (start[idx] == SPIRAL) {
        ground.spiral_to = direction;
        ground.spiral_lock_logged = false;
        face(actor, direction);
        forge_log(1, "[rise-lance] spiral aim locked: direction=%u heading=%u stick=%u",
            (unsigned)direction, (unsigned)FIELD(uint16_t, actor, HEADING),
            stick(actor) ? 1u : 0u);
    }
    if (start[idx] == SKY_START) {
        /* 2.0.235: Skyward Thrust was the one ported art that ignored the
         * direction argument.  From any source move, apply the recorded
         * direction immediately.  2.0.241 removes the later per-frame stick
         * steering; the captured aim is held for the whole startup. */
        ground.sky_to = direction;
        ground.sky_lock_logged = false;
        face(actor, direction);
        forge_log(1, "[rise-lance] skyward aim start: from=%u direction=%u heading=%u->%u stick=%u",
            from_move, (unsigned)direction, (unsigned)before_heading,
            (unsigned)FIELD(uint16_t, actor, HEADING), stick(actor) ? 1u : 0u);
    }
    FIELD(Word, actor, ART_SELECTION) = slot;
    call(0x2ac4bc, actor, 0, 0, 0);
    /* 0x2ac4bc already zeroes the selected slot; keep the explicit clear so
     * an overcharged shared gauge can never leak through a future path. */
    FIELD(uint16_t, actor, ART_POINTS + 2*slot) = 0;
    art_charge_stored[slot] = 0;
    art_charge_carry[slot] = 0.f;
    forge_log(1, "[rise-lance] art start: slot=%u id=%u ported", slot, id);
    return true;
}

/* Each silkbind uses its own command window and the equipped GU art slot. */
static bool art_window(unsigned slot, float frame, bool buffering)
{
    enum Move move = ground.move;
    unsigned art = equipped_art(slot);
    const struct Motion *motion = &ground_motions[move];
    unsigned start = motion->follow, prior = motion->buffer;
    switch (move) {
    case RUN_DOUBLE: case RUN_GUARD: case LAND_THRUST: case LAND_END: case TURN_END: break;
    /* 2.0.217: a ZL+X/A art press made during a scroll swap used to be
     * replayed while the custom swap clip was still busy and was then lost,
     * because update_swap returned before the generic art window.  Buffer it
     * for the whole swap and release it at the normal free/cancel node. */
    case SWAP_DRAWN:
        start = 76; prior = 76;
        break;
    case SWAP_SHEATHED:
        start = 70; prior = 70;
        break;
    case SWAP_EVADE_F: case SWAP_EVADE_R: case SWAP_EVADE_B: case SWAP_EVADE_L:
        start = 66; prior = 66;
        break;
    case JUST: case POWER_LEFT: case POWER_RIGHT: case POWER_LOOP: case POKE_HOLD: case POKE_LOWER: start = 0; break;
    case DASH_F: case DASH_L: case DASH_R: case DASH_B:
    case HOP_F: case HOP_L: case HOP_R: case HOP_B: case HOP_LONG:
        /* 2.0.119: each step's Hunter Arts use that step's own unified
         * pre-input node and follow cancel node (no art-only window). */
        break;
    case MID:
        if (art == ART_SKYWARD && ground.count < 3) start = 38;
        break;
    case SWEEP:
        if (art == ART_SKYWARD && ground.count == 2) {
            start = 60;
            prior = 20;
        }
        break;
    case HIGH: case GUARD_POKE: case LEAP: case BASH: case TACKLE:
    case COUNTER_THRUST: case COUNTER_WEAK: case POWER_START: case JUST_HIT:
    case CROSS: case SHIELD_STOP: case SHIELD_THRUST: case SHIELD_BASH:
    case SPIRAL: case SPIRAL_SECOND: case SPIRAL_FINISH: case SKY_LAND:
        break;
    /* 2.0.193: Skyward's airborne phases cannot be cancelled into a Hunter
 * Art either; 2.0.196 opens the landing cancel at F68.  The four
     * thrust bridge clips keep their end node and 30-frame pre-input. */
    case SKY_START: case SKY_UP: case SKY_DOWN:
        return false;
    case MID_FROM_LEAP: case HIGH_FROM_LEAP:
    case MID_FROM_SWEEP: case HIGH_FROM_SWEEP:
        start = motion->end;
        prior = 30;
        break;
    default: return false;
    }
    return frame >= (float)start - (buffering ? prior : 0);
}

static unsigned pressed_art(Word actor)
{
    if (!arts_ready) return 2;
    Call key = (Call)(uintptr_t)FIELD(Word, FIELD(Word, actor, 0), 0x2e8);
    if (key(actor, 64, 0, 0)) return 0;
    return key(actor, 65, 0, 0) ? 1 : 2;
}

static bool leap_target_alive(Word actor, Word target)
{
    Word enemies = FIELD(Word, base, ENEMY_MANAGER);
    if (!enemies || !target) return false;
    for (unsigned slot = 0; slot < 10; ++slot)
        if (FIELD(Word, enemies, 0x1c + 4 * slot) == target)
            return FIELD(uint8_t, actor, 0x1054) == FIELD(uint8_t, target, 0x1054) &&
                FIELD(int32_t, target, 0x17b0) > 0 && !call(0x7e11c, target, 0, 0, 0);
    return false;
}

static Word lance_sharpness(Word actor)
{
    /* Only the melee damage query uses the snapshot. Gauge updates still see the live grade. */
    if (actor == leap_replay_actor &&
        (Word)(uintptr_t)__builtin_return_address(0) == base + SHARPNESS_DAMAGE_RETURN)
        return leap_contact.sharpness;
    return native_lance_sharpness(actor);
}

// GU's enemy collision loop advances the descriptor by 44 bytes per 32-byte world shape.
static bool part_pose(Word manager, Word info, Word list, Word part, struct PartPose *pose)
{
    if (!info || part < list || (part - list) % 44 || (part - list) / 44 > 255) return false;
    Word first = FIELD(Word, info, 1280);
    unsigned index = (part - list) / 44;
    if (first > 255 - index) return false;
    Word shape = manager + (first + index) * 32;
    pose->kind = FIELD(uint8_t, shape, 28);
    if (pose->kind < 1 || pose->kind > 3) return false;
    float length = 0.f;
    for (unsigned i = 0; i < 3; ++i) {
        float start = FIELD(float, shape, 36 + 4*i);
        float end = pose->kind == 1 ? start : FIELD(float, shape, 48 + 4*i);
        pose->center[i] = .5f * (start + end);
        pose->axis[i] = end - start;
        length += pose->axis[i] * pose->axis[i];
    }
    float scale = length > .0001f ? 1.f / __builtin_sqrtf(length) : 0.f;
    for (unsigned i = 0; i < 3; ++i) pose->axis[i] *= scale;
    return true;
}

static Word capture_leap_contact(Word manager, Word work, Word target, const float *contact,
                                 const float *attack_point, const float *body_point,
                                 Word hurtbox, Word attack_shape)
{
    Word hit_actor = work == bound_actor + ATTACK_WORK ? bound_actor : 0;
    int hit_hp_before = 0;
    Word hit_target_before = 0;
    if (hit_actor) {
        unsigned hit_group = FIELD(uint16_t, hit_actor, ACTION_GROUP);
        unsigned hit_action = FIELD(uint16_t, hit_actor, ACTION_NO);
        unsigned hit_motion = FIELD(uint16_t, hit_actor, MOTION);
        if (hit_group == 16 && hit_action == 86 &&
            (hit_motion == 0x596 || hit_motion == 0x595)) {
            FIELD(uint16_t, hit_actor, HIT_MV) = AERIAL_FINISHER_MV;
            FIELD(uint16_t, hit_actor, HIT_ART) = AERIAL_FINISHER_MV;
        }
        static unsigned hit_apply_logged;
        if (hit_apply_logged < 120) {
            ++hit_apply_logged;
            hit_hp_before = target ? FIELD(int32_t, target, 0x17b0) : 0;
            hit_target_before = FIELD(Word, hit_actor, HIT_TARGET);
            forge_log(1, "[rise-lance] hit apply: group=%u action=%u motion=0x%x mv=%u enable=%u hit_id=%u target=0x%x hp=%d hit_target=0x%x",
                hit_group, hit_action, hit_motion,
                (unsigned)FIELD(uint16_t, hit_actor, HIT_MV),
                (unsigned)FIELD(uint8_t, hit_actor, HIT_ENABLE),
                (unsigned)FIELD(uint16_t, hit_actor, HIT_ID),
                (unsigned)target, hit_hp_before, (unsigned)hit_target_before);
        }
        if (target) {
            hit_probe_target = target;
            hit_probe_hp = FIELD(int32_t, target, 0x17b0);
            hit_probe_ttl = 90;
            hit_probe_frames = 0;
            hit_probe_group = (uint16_t)hit_group;
            hit_probe_action = (uint16_t)hit_action;
            hit_probe_motion = (uint16_t)hit_motion;
            hit_probe_mv = FIELD(uint16_t, hit_actor, HIT_MV);
            hit_probe_hit_id = FIELD(uint16_t, hit_actor, HIT_ID);
        }
    }
    Word actor = ground.actor;
    bool first = actor && ground.move == LEAP && ground.hit_index == 1 &&
        ground.hit_live && !leap_contact.target && work == actor + ATTACK_WORK &&
        FIELD(uint16_t, actor, HIT_ID) == ground.hit_id;
    Word sharpness = first ? native_lance_sharpness(actor) : 0;
    Word result = native_enemy_hit(manager, work, target, contact, attack_point, body_point, hurtbox, attack_shape);
    if (hit_actor && target) {
        /* 2.0.278: hit apply is only a collision attempt.  The target HP
         * delta proves whether the native handler actually applied damage
         * and lets us compare aerial hits with ground hits in the same run. */
        static unsigned hit_result_logged;
        if (hit_result_logged < 120) {
            ++hit_result_logged;
            int hp_after = FIELD(int32_t, target, 0x17b0);
            forge_log(1, "[rise-lance] hit result: group=%u action=%u motion=0x%x mv=%u art=%u kind=%u enable=%u hit_id=%u target=0x%x result=%u hp_before=%d hp_after=%d delta=%d hit_target_after=0x%x",
                (unsigned)FIELD(uint16_t, hit_actor, ACTION_GROUP),
                (unsigned)FIELD(uint16_t, hit_actor, ACTION_NO),
                (unsigned)FIELD(uint16_t, hit_actor, MOTION),
                (unsigned)FIELD(uint16_t, hit_actor, HIT_MV),
                (unsigned)FIELD(uint16_t, hit_actor, HIT_ART),
                (unsigned)FIELD(uint8_t, work, 0x6d),
                (unsigned)FIELD(uint8_t, hit_actor, HIT_ENABLE),
                (unsigned)FIELD(uint16_t, hit_actor, HIT_ID),
                (unsigned)target, (unsigned)result,
                hit_hp_before, hp_after, hp_after - hit_hp_before,
                (unsigned)FIELD(Word, hit_actor, HIT_TARGET));
        }
    }
    if (!first || ground.actor != actor || ground.move != LEAP || !hurtbox || !attack_shape ||
        FIELD(Word, actor, HIT_TARGET) != target || FIELD(Word, work, 172) != hurtbox ||
        !leap_target_alive(actor, target)) return result;

    Word hurtboxes = call(0x710b0, target, 0, 0, 0);
    if (!hurtboxes) return result;
    leap_contact.target_info = FIELD(Word, target, 0x1428);
    if (!part_pose(manager, leap_contact.target_info, hurtboxes, hurtbox, &leap_contact.pose)) return result;
    leap_contact.hurtboxes = hurtboxes;
    leap_contact.hurtbox = hurtbox;
    leap_contact.attack_resource = FIELD(Word, work, 132);
    leap_contact.attack_shape = attack_shape;
    leap_contact.sharpness = sharpness;
    const float *points[] = {contact, attack_point, body_point};
    // Recompute both follow-ups from the first contact, avoiding cumulative drift.
    for (unsigned p = 0; p < 3; ++p)
        for (unsigned i = 0; i < 4; ++i)
            leap_contact.points[p][i] = points[p][i];
    leap_contact.target = target;
    return result;
}

/* 2.0.280: 0x170968 registers the hit; the target's HP changes a few frames
 * later.  Poll once per game update so the log shows actual landed damage
 * even when no further hit application follows (for example the finisher). */
static void hit_damage_probe_update(void)
{
    if (!hit_probe_target || !hit_probe_ttl) return;
    ++hit_probe_frames;
    int hp = FIELD(int32_t, hit_probe_target, 0x17b0);
    if (hp != hit_probe_hp) {
        if (hit_damage_logged < 120) {
            ++hit_damage_logged;
            forge_log(1, "[rise-lance] hit damage: group=%u action=%u motion=0x%x mv=%u hit_id=%u target=0x%x hp_before=%d hp_after=%d delta=%d frames=%u",
                (unsigned)hit_probe_group, (unsigned)hit_probe_action,
                (unsigned)hit_probe_motion, (unsigned)hit_probe_mv,
                (unsigned)hit_probe_hit_id, (unsigned)hit_probe_target,
                hit_probe_hp, hp, hp - hit_probe_hp, (unsigned)hit_probe_frames);
        }
        hit_probe_hp = hp;
    }
    if (--hit_probe_ttl == 0) {
        hit_probe_target = 0;
        hit_probe_hp = 0;
        hit_probe_frames = 0;
    }
}

/* 2.0.277: the native aerial-thrust action initializes HDP row 9 (MV 30)
 * through 0x2b7240 after our per-frame steering.  Intercept that init so the
 * finisher's actual hit data carries the ground finisher's MV 50. */
static Word lance_hit_init(Word actor, Word mode, Word row, Word extra)
{
    Word result = native_hit_init(actor, mode, row, extra);
    if (preview_actor(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 3 && row == 7 && extra == 5) {
        static unsigned ground_rearm_logged;
        if (ground_rearm_logged < 12) {
            ++ground_rearm_logged;
            forge_log(1, "[rise-lance] ground cart hit reset: row=%u extra=%u motion=0x%x frame=%.1f",
                (unsigned)row, (unsigned)extra,
                (unsigned)FIELD(uint16_t, actor, MOTION),
                FIELD(float, actor, MOTION_FRAME));
        }
    }
    if (preview_actor(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 86 &&
        (FIELD(uint16_t, actor, MOTION) == 0x596 ||
         FIELD(uint16_t, actor, MOTION) == 0x595)) {
        FIELD(uint16_t, actor, HIT_MV) = AERIAL_FINISHER_MV;
        FIELD(uint16_t, actor, HIT_ART) = AERIAL_FINISHER_MV;
        static unsigned hit_init_logged;
        if (hit_init_logged < 8) {
            ++hit_init_logged;
            forge_log(1, "[rise-lance] aerial finisher hit init: row=%u motion=0x%x mv=%u art=%u target_mv=%u",
                (unsigned)row, (unsigned)FIELD(uint16_t, actor, MOTION),
                (unsigned)FIELD(uint16_t, actor, HIT_MV),
                (unsigned)FIELD(uint16_t, actor, HIT_ART),
                (unsigned)AERIAL_FINISHER_MV);
        }
    }
    return result;
}

static void repeat_leap_contact(Word actor)
{
    Word target = leap_contact.target, hurtbox = leap_contact.hurtbox;
    Word work = actor + ATTACK_WORK, manager = FIELD(Word, base, COLLISION_MANAGER);
    if (!manager || !leap_target_alive(actor, target) ||
        FIELD(Word, target, 0x1428) != leap_contact.target_info ||
        call(0x710b0, target, 0, 0, 0) != leap_contact.hurtboxes ||
        FIELD(Word, work, 132) != leap_contact.attack_resource) return;

    Word table = FIELD(Word, target, 0);
    Call part_disabled = (Call)(uintptr_t)FIELD(Word, table, 880);
    uint16_t part_flags = FIELD(uint16_t, hurtbox, 10);
    if (part_disabled(target, FIELD(uint16_t, hurtbox, 12), 0, 0) || (part_flags & 0x152) ||
        ((part_flags & 0x8000) && (!(FIELD(Word, actor, HIT_FLAGS) & 4) || !call(0xc03b8, target, 0, 0, 0))))
        return;

    _Alignas(16) float points[3][4];
    struct PartPose now;
    if (!part_pose(manager, leap_contact.target_info, leap_contact.hurtboxes, hurtbox, &now) ||
        now.kind != leap_contact.pose.kind) return;
    for (unsigned p = 0; p < 3; ++p)
        follow_point(points[p], leap_contact.points[p], &leap_contact.pose, &now);
#ifdef LANCE_TEST
    forge_log(1, "[follow] part %x pos %d %d %d -> %d %d %d", hurtbox,
        (int)leap_contact.points[0][0], (int)leap_contact.points[0][1], (int)leap_contact.points[0][2],
        (int)points[0][0], (int)points[0][1], (int)points[0][2]);
#endif
    FIELD(Word, actor, HIT_FLAGS) |= HIT_NO_SHARPNESS;
    leap_replay_actor = actor;
    native_enemy_hit(manager, work, target, points[0], points[1], points[2], hurtbox, leap_contact.attack_shape);
    leap_replay_actor = 0;
    if (FIELD(Word, actor, HIT_TARGET) != target) return;
    Call attacker_contact = (Call)(uintptr_t)FIELD(Word, FIELD(Word, actor, 0), 148);
    Call target_contact = (Call)(uintptr_t)FIELD(Word, table, 152);
    attacker_contact(actor, work, target, 1);
    target_contact(target, work, actor, FIELD(uint8_t, work, 16));
}

// GU collision 0x16db68 uses work+0x6c only after resolving the hit zone.
// Set the runtime byte after HDP decoding (raw HDP value 1 decodes to zero).
static unsigned lance_hitstop(enum Move move, unsigned segment)
{
    switch (move) {
    case MID: case HIGH: case GUARD_POKE: return 1;
    case SWEEP: return ground.charged ? 3 : 1;
    case TACKLE: case COUNTER_WEAK: case SPIRAL: case SPIRAL_SECOND: return 2;
    case CROSS: return segment ? 3 : 0;
    case LEAP: return segment ? 0 : 3;
    case ANCHOR_THRUST: return 5;
    case COUNTER_THRUST: case SPIRAL_FINISH: return 4;
    case SKY_UP: return 4;
    // Give each renewed dive collider its own hitstop without repeating the camera cue.
    case SKY_DOWN: return segment ? 2 : 4;
    default: return 3;
    }
}

static void update_hits(Word actor, const struct Motion *motion, float frame)
{
    unsigned n = ground.hit_index;
    bool sky_dive = ground.move == SKY_DOWN;
    if (ground.hit_live && !ground.hit_shaken &&
        FIELD(uint16_t, actor, HIT_ID) == ground.hit_id && FIELD(Word, actor, HIT_TARGET)) {
        ground.hit_shaken = true;
        unsigned level = FIELD(uint8_t, actor, HIT_STOP);
        enum Move move = ground.move;
        // Keep Spiral's camera cue independent of its shorter hitstop.
        if (level && (move == LEAP || move == CROSS || (move == SWEEP && ground.charged) ||
                      move == COUNTER_THRUST || move == ANCHOR_THRUST ||
                      move == SPIRAL || move == SPIRAL_SECOND || move == SPIRAL_FINISH ||
                      move == SKY_UP || (sky_dive && n == 1) || move == SKY_LAND)) {
            unsigned preset = move == ANCHOR_THRUST ? LANCE_THRUST_SHAKE :
                              move == SPIRAL_FINISH ? LANCE_MEDIUM_SHAKE : LANCE_LIGHT_SHAKE;
            call(0x2a063c, actor, preset, 0, 0);
#ifdef LANCE_TEST
            forge_log(1, "[impact] move%u part%u stop%u shake%u", ground.move, n, level, preset);
#endif
        }
    }
    if (n && ground.hit_live && frame >= motion->hits[n - 1].end) close_hit(actor);
    if (n >= 3) return;
    const struct Hit *hit = &motion->hits[n];
    if (!hit->end || frame < hit->start) return;
    ++ground.hit_index;
    if (frame >= hit->end) return;
    bool leap_follow = ground.move == LEAP && n != 0;
    if (leap_follow && !leap_contact.target) return;
    if (ground.move == ANCHOR_THRUST || sky_dive || leap_follow || ground.move == RUN_DOUBLE || ground.move == TURN_SWEEP) {
        /* Initialize the native hit data before applying the imported
         * window, even after the donor row's own timing has expired. */
        float native_frame = FIELD(float, actor, HDP_MOTION_FRAME);
        FIELD(float, actor, HDP_MOTION_FRAME) = 0.f;
        call(0x2b7240, actor, 0, hit->row, 0);
        FIELD(float, actor, HDP_MOTION_FRAME) = native_frame;
    } else {
        call(0x2b7240, actor, 0, hit->row, 0);
    }
    unsigned power = hit->power, element = hit->element;
    if ((ground.move == MID || ground.move == HIGH) && ground.count == 3) {
        power = 33;
        element = 140;
    } else if (ground.move == SWEEP && ground.charged) {
        power = 84;
        element = 120;
    }

    /* Apply ceil(MV * 4/5) to every imported hit after selecting the move variant. */
    power = (4 * power + 4) / 5;
    // GU rows 25/26 are art attacks with zero gauge gain. Let native contact
    // apply its normal modifiers once, using the unbuffed move value.
    if (!FIELD(uint16_t, actor, HIT_ART)) FIELD(uint16_t, actor, HIT_ART) = power;
    if (actor == art_buff_actor) {
        if (spiral_buff_left > 0.f) power = (power * 110 + 99) / 100;
    }
    FIELD(uint16_t, actor, HIT_MV) = power;
    /* The stock aerial thrust reaction feeds GU's native mounting accumulator. */
    if (sky_dive) FIELD(uint8_t, actor, HIT_REACTION) = AERIAL_LANCE_REACTION;
    if (ground.move == LEAP && (FIELD(Word, actor, HIT_ATTRIBUTES) & WEAPON_STATUS_MASK))
        element = n ? 70 : 100;
    if (!element)
        FIELD(Word, actor, HIT_ATTRIBUTES) &= ~(WEAPON_ELEMENT_MASK | WEAPON_STATUS_MASK);
    FIELD(uint16_t, actor, HIT_ELEMENT) =
        (FIELD(uint16_t, actor, HIT_ELEMENT) * element + 50) / 100;
    if (ground.move == SHIELD_BASH)
        FIELD(uint8_t, actor, HIT_STUN) = 40;
    else if (ground.move == BASH || ground.move == TACKLE || ground.move == SHIELD_RUN)
        FIELD(uint8_t, actor, HIT_STUN) = 20;
    /* The GU HDP row's startup belongs to its original motion. Late hits can
     * already be expired when initialized on a longer Sunbreak clip. */
    FIELD(uint8_t, actor, HIT_STOP) = lance_hitstop(ground.move, n);
    FIELD(float, actor, HIT_DELAY) = 0.f;
    float speed = ground.move == SWEEP ? sweep_speed(ground.charged) : 1.f;
    FIELD(float, actor, HIT_TIME) = (hit->end - frame) / speed;
    FIELD(uint8_t, actor, HIT_ENABLE) = 1;
    if (ground.move != LEAP) ground.hit_shaken = false;
    ground.hit_id = FIELD(uint16_t, actor, HIT_ID);
    ground.hit_live = true;
    if (leap_follow) {
        repeat_leap_contact(actor);
        close_hit(actor);
    }
}

static enum Input read_input(unsigned held, unsigned pressed, unsigned guard, bool directed)
{
    unsigned face_buttons = HUNTER_X | HUNTER_A;
    if (held & HUNTER_ZL) return WAIT;
    if (pressed & HUNTER_SPECIAL) return INPUT_DASH;
    if ((held & face_buttons) == face_buttons && (pressed & (face_buttons | guard))) {
        if (held & guard) {
            if (input_remap_applied && !book_shield_charge[active_book]) return INPUT_DASH;
            return INPUT_SHIELD_RUN;
        }
        return INPUT_SWEEP;
    }
    if (pressed & HUNTER_B) return INPUT_EVADE;
    if (pressed & HUNTER_Y) return INPUT_SHEATHE;
    if (input_remap_applied) {
        if ((held & guard) && (held & HUNTER_X) &&
            (pressed & (HUNTER_X | guard))) {
            if (book_shield_tackle[active_book] && directed) {
                forge_log(1, "[rise-lance] guard ZR+X: book=%s tackle=1 -> shield tackle",
                    active_book ? "BLUE" : "RED");
                return INPUT_TACKLE;
            }
            forge_log(1, "[rise-lance] guard ZR+X: book=%s tackle=%u directed=%u -> %s",
                active_book ? "BLUE" : "RED",
                (unsigned)book_shield_tackle[active_book],
                directed ? 1u : 0u,
                directed ? "guard dash" : "guard poke");
            return directed ? INPUT_STEP : INPUT_GUARD_POKE;
        }
    } else if (directed && (held & HUNTER_ZR) && (held & HUNTER_X) &&
               (pressed & (HUNTER_X | HUNTER_ZR))) return INPUT_TACKLE;
    if ((held & guard) && (held & HUNTER_X) && (pressed & (HUNTER_X | guard)))
        return directed ? INPUT_STEP : INPUT_GUARD_POKE;
    if ((held & guard) && (pressed & HUNTER_A)) return INPUT_COUNTER;
    if (pressed & guard) return INPUT_GUARD;
    if (pressed & HUNTER_A) return INPUT_HIGH;
    if (pressed & HUNTER_X) return INPUT_MID;
    return WAIT;
}

/* A Guard Dash's face-button routes are independent of whether R remains
 * held. Other attack states still interpret R+X/A as guard routes. */
static enum Input follow_input(enum Move move, unsigned held, unsigned pressed, unsigned guard, bool directed)
{
    enum Input input = read_input(held, pressed, guard, directed);
    if ((move == SHIELD_RUN || move == SHIELD_STOP) && !(held & HUNTER_ZL)) {
        if (pressed & HUNTER_X) return INPUT_MID;
        if (pressed & HUNTER_A) return INPUT_HIGH;
    }
    if (move == SWEEP && input == INPUT_SWEEP) return WAIT;
    if (move == JUST_HIT && input == INPUT_COUNTER) return INPUT_HIGH;
    if (move == CROSS && directed && (held & guard) && (held & HUNTER_X) &&
        !(held & (HUNTER_A | HUNTER_ZL)) && (input == WAIT || input == INPUT_GUARD_POKE))
        return INPUT_STEP;
    if (move == JUST_HIT && input == INPUT_GUARD_POKE) return INPUT_MID;
    if (move >= DASH_F && move <= DASH_B) {
        if (input == INPUT_STEP || input == INPUT_GUARD_POKE) return INPUT_MID;
    }
    return input;
}

static bool native_guard_step_begin(Word actor, uint16_t direction,
                                    unsigned request_action, Word param,
                                    enum Move follow_kind);

static void start_free_guard_dash(Word actor, uint16_t heading)
{
    if (native_guard_step_begin(actor, heading, 22u, 0, DASH_F))
        return;
    face(actor, heading);
    advance_move(actor, DASH_F, 0);
    if (ground_active(actor) && ground.move == DASH_F) face(actor, heading);
}

static bool follow_move(Word actor, enum Input input)
{
    enum Move move = ground.move;
    if (move == TACKLE && input == INPUT_GUARD_POKE) input = INPUT_MID;
    unsigned next = is_hop(move) || move == ANCHOR_THRUST || move == ANCHOR_MISS ? 1 : ground.count + 1;
    uint16_t heading = ground.direction;
    bool directed = ground.directed;
    bool dash = move >= DASH_F && move <= DASH_B;
    if (move == CROSS && directed && (input == INPUT_MID || input == INPUT_HIGH))
        face(actor, limited_direction(FIELD(uint16_t, actor, HEADING), heading, TURN_30_DEGREES));
    /* 2.0.250: when ZR+X was pre-input during a previous action's recovery
     * (draw attack, swap, landing thrust, climb, ...), the follow started the
     * imported DASH_F/TACKLE here and only found a step later, using the old
     * 137/138 handoff.  If the queued guard dash/tackle is actually forward
     * and a real step is already ahead, start the native guard advance now.
     * The free-direction JUST routes call start_free_guard_dash(), which
     * performs the same check itself. */
    if (input == INPUT_STEP || input == INPUT_TACKLE) {
        enum Move guard_step = NONE;
        uint16_t guard_step_heading = FIELD(uint16_t, actor, HEADING);
        bool check_guard_step = true;
        if (input == INPUT_TACKLE) {
            guard_step = TACKLE;
            guard_step_heading = heading;
        } else if (move == JUST) {
            if (just_combo_actor == actor && just_combo_ttl &&
                !just_combo_hop_tail) {
                guard_step_heading = just_combo_heading;
                guard_step = relative_direction(just_combo_heading, heading);
            } else {
                check_guard_step = false;
            }
        } else if (is_hop(move)) {
            guard_step = relative_direction(ground.hop_heading, heading);
            guard_step_heading = ground.hop_heading;
        } else {
            guard_step = dash_direction(actor, heading);
            guard_step_heading = FIELD(uint16_t, actor, HEADING);
        }
        if (check_guard_step &&
            (guard_step == DASH_F || guard_step == TACKLE)) {
            bool step_started = native_guard_step_begin(
                actor, guard_step_heading, 22u, 0, guard_step);
            if (!step_started && guard_step_heading != heading)
                step_started = native_guard_step_begin(actor, heading, 22u, 0,
                                                       guard_step);
            if (step_started) {
                if (move == JUST) clear_just_combo();
                forge_log(1, "[rise-lance] guard step follow handoff: input=%u move=%u step=%u heading=%u",
                    (unsigned)input, (unsigned)move, (unsigned)guard_step,
                    (unsigned)guard_step_heading);
                return true;
            }
        }
    }
    if (move == TACKLE && (input == INPUT_MID || input == INPUT_HIGH ||
        input == INPUT_SWEEP || input == INPUT_COUNTER)) {
        enum Move target = input == INPUT_MID ? MID : input == INPUT_HIGH ? HIGH :
            input == INPUT_SWEEP ? CHARGE : COUNTER;
        return begin_move_at(actor, target, target == COUNTER ? 0 : 1, 12, target == HIGH ? 5.f : 10.f);
    }
    if (move == POWER_END && input == INPUT_HIGH) {
        face(actor, heading);
        power_counter_follow = true;
        advance_move(actor, COUNTER_THRUST, 1);
        return true;
    }
    if (move == POWER_END && input == INPUT_MID) {
        face(actor, heading);
        forge_log(1, "[rise-lance] power guard release X -> leaping thrust");
        power_leap_follow = true;
        advance_move(actor, LEAP, 1);
        return true;
    }
    /* 2.0.196: log129 showed repeated normal attacks after Spiral's finisher
     * being restarted at frame 0 through the MID_FROM_LEAP bridge.  The
     * authored bridge already ends inside the following thrust; use the same
     * continuation start frame as the automatic morph instead of replaying
     * the windup when the player presses that bridge's matching attack. */
    if (move >= MID_FROM_LEAP && move <= HIGH_FROM_SWEEP) {
        bool mid_bridge = move == MID_FROM_LEAP || move == MID_FROM_SWEEP;
        if ((mid_bridge && input == INPUT_MID) ||
            (!mid_bridge && input == INPUT_HIGH)) {
            static const uint8_t continuation[] = {19, 14, 16, 12};
            return begin_move_at(actor, mid_bridge ? MID : HIGH, ground.count, 12,
                                 continuation[move - MID_FROM_LEAP]);
        }
    }
    if (move == SPIRAL_SECOND && input == INPUT_MID) {
        uint16_t current_heading = FIELD(uint16_t, actor, HEADING);
        uint16_t finish_heading = heading;
        if (directed)
            finish_heading = limited_direction(current_heading, heading,
                                               TURN_20_DEGREES);
        if (!begin_move_at(actor, SPIRAL_FINISH, 1, 12, 14.f)) return false;
        if (directed) {
            face(actor, finish_heading);
            if (finish_heading != heading)
                forge_log(1, "[rise-lance] spiral finish entry turn limited: heading=%u target=%u applied=%d limit=%d",
                    (unsigned)current_heading, (unsigned)heading,
                    (int16_t)(finish_heading - current_heading),
                    (int)TURN_20_DEGREES);
        }
    } else if (input == INPUT_REVERSE) {
        if (!begin_move(actor, TURN_SWEEP, 0, 0)) return false;
        face(actor, FIELD(uint16_t, actor, HEADING) + 0x8000u);
    } else if (dash && (input == INPUT_MID || input == INPUT_HIGH)) {
        advance_move(actor, input == INPUT_HIGH ? LEAP : BASH, input == INPUT_HIGH);
        if (ground.move == LEAP) {
            ground.aim_attack = true;
            ground.leap_start = FIELD(uint16_t, actor, HEADING);
            ground.turn_target = heading;
        }
    } else if ((move == SHIELD_RUN || move == SHIELD_STOP) && (input == INPUT_MID || input == INPUT_HIGH)) {
        if (directed) {
            /* 2.0.217: the Shield Charge -> finisher thrust (A) entry turns
             * at the same tight entry limit as Shield Bash.  2.0.249: both now use
             * TURN_20_DEGREES (20 degrees); do not change the continuous
             * charge steering speed. */
            int limit = TURN_20_DEGREES;
            face(actor, limited_direction(FIELD(uint16_t, actor, HEADING), heading, limit));
        }
        advance_move(actor, input == INPUT_HIGH ? SHIELD_THRUST : SHIELD_BASH, input == INPUT_HIGH);
    } else if (move == JUST_HIT && (input == INPUT_MID || input == INPUT_HIGH || input == INPUT_SWEEP)) {
        face(actor, heading);
        advance_move(actor, CROSS, 0);
    } else if (input == INPUT_STEP) {
        if (move == JUST) {
            if (just_combo_actor == actor && just_combo_ttl) {
                uint16_t combo_heading = just_combo_heading;
                if (just_combo_hop_tail) {
                    /* 2.0.213: only when ZR was pressed during the hop's
                     * visually settled tail is the late X a free-state
                     * guard dash.  ZR pressed earlier stays on the normal
                     * hop-recovery combo-relative route below. */
                    start_free_guard_dash(actor, heading);
                    forge_log(1, "[rise-lance] hop tail->JUST guard dash -> free direction: heading=%u stick=%u move=%u",
                        (unsigned)combo_heading, (unsigned)heading, (unsigned)ground.move);
                } else {
                    /* JUST started while cancelling an attack or an earlier
                     * part of a hop.  A late X is still that move's
                     * guard-dash follow-up, so keep the original facing and
                     * combo-relative direction. */
                    face(actor, combo_heading);
                    advance_move(actor, relative_direction(combo_heading, heading), 0);
                    forge_log(1, "[rise-lance] JUST combo follow guard dash: heading=%u stick=%u move=%u",
                        (unsigned)combo_heading, (unsigned)heading, (unsigned)ground.move);
                    if (ground_active(actor) && ground.move >= DASH_F &&
                        ground.move <= DASH_B)
                        face(actor, combo_heading);
                }
                clear_just_combo();
            } else {
                /* From free state (precise guard entry), ZR+X with the stick
                 * is a forward guard dash toward the stick direction, not the
                 * combo state's relative side/back step. */
                start_free_guard_dash(actor, heading);
            }
        } else if (is_hop(move)) {
            /* 2.0.132/213: before the hop's visually settled tail, a guard
             * dash is still the hop-recovery combo follow-up and keeps the
             * hop's original facing for its relative direction.  The
             * separate tail handler above switches only the visually free
             * tail to the free-state forward dash. */
            face(actor, ground.hop_heading);
            advance_move(actor, relative_direction(ground.hop_heading, heading), 0);
            if (ground_active(actor) && ground.move >= DASH_F &&
                ground.move <= DASH_B)
                face(actor, ground.hop_heading);
        } else {
            enum Move step = dash_direction(actor, heading);
            if (move == CROSS && step == DASH_F)
                face(actor, limited_direction(FIELD(uint16_t, actor, HEADING), heading, TURN_30_DEGREES));
            advance_move(actor, step, 0);
        }
    } else if (input == INPUT_TACKLE) {
        face(actor, heading);
        advance_move(actor, TACKLE, 0);
    } else if (input == INPUT_GUARD_POKE) {
        advance_move(actor, GUARD_POKE, 0);
    } else if (input == INPUT_COUNTER) {
        advance_move(actor, COUNTER, 0);
    } else if (input == INPUT_GUARD) {
        begin_guard_combo(actor);
    } else if (input == INPUT_DASH) {
        finish_move(actor, 16, LANCE_DASH_ACTION);
    } else if (input == INPUT_SHIELD_RUN) {
        uint16_t current = FIELD(uint16_t, actor, HEADING);
        uint16_t intended = limited_direction(current, heading, SHIELD_CHARGE_ENTRY_TURN);
        int wanted = (int16_t)(heading - current);
        int applied = (int16_t)(intended - current);
        if (wanted != applied)
            forge_log(1, "[rise-lance] shield charge entry turn limited: heading=%u stick=%u applied=%d limit=%d",
                (unsigned)current, (unsigned)heading, applied, (int)SHIELD_CHARGE_ENTRY_TURN);
        face(actor, intended);
        advance_move(actor, SHIELD_RUN, 0);
    } else if (input == INPUT_EVADE) {
        if (is_hop(move) && ground.count >= 3) return false;
        if (FIELD(float, actor, STAMINA) <= 0.f) return false;
        bool big_backstep = !is_hop(move) || (ground.count < 3 && move != HOP_LONG);
        advance_move(actor, hop_direction(actor, directed, heading, big_backstep),
                     is_hop(move) ? ground.count + 1 : 1);
    } else if (input == INPUT_SHEATHE) {
        finish_move(actor, 1, directed ? 3 : 2);
    } else if (next <= 3 && input == INPUT_SWEEP) {
        advance_move(actor, CHARGE, next);
    } else if (next <= 3 && (input == INPUT_MID || input == INPUT_HIGH)) {
        bool high = input == INPUT_HIGH;
        if (move == LEAP || move == SPIRAL_FINISH || move == SHIELD_THRUST)
            advance_move(actor, high ? HIGH_FROM_LEAP : MID_FROM_LEAP, next);
        else if (move == SWEEP)
            advance_move(actor, high ? HIGH_FROM_SWEEP : MID_FROM_SWEEP, next);
        else {
            advance_move(actor, high ? HIGH : MID, next);
            /* 2.0.174: a normal thrust after a hop may steer toward the
             * captured stick direction.  2.0.175 reduced hop -> thrust to
             * +/-15 degrees.  2.0.176: the user wants the normal thrust ->
             * thrust chain to share the same tight limit.  2.0.249 raises
             * that shared limit from +/-15 to +/-20 degrees
             * (TURN_20_DEGREES).  Previously aim_attack
             * stayed false after hops, so the attack kept the hop facing
             * and could not turn at all. */
            if ((move == ANCHOR_THRUST || move == ANCHOR_MISS || move == MID || move == HIGH ||
                 is_hop(move)) && directed &&
                ground.move == (high ? HIGH : MID)) {
                ground.aim_attack = true;
                if (move == MID || move == HIGH || is_hop(move)) {
                    int turn_limit = TURN_20_DEGREES;
                    ground.turn_target = limited_direction(
                        FIELD(uint16_t, actor, HEADING), heading, turn_limit);
                } else {
                    ground.turn_target = heading;
                }
            }
        }
    } else {
        return false;
    }
    return true;
}

/* 2.0.211/213: the hop's ordinary follow node is where the animation has
 * visually settled into its tail.  A guard dash pressed from that point on
 * is the free-state ZR+X (face the stick and go forward), not a combo
 * follow-up using the hop's saved heading and relative direction.  Earlier
 * presses keep the combo route. */
static bool follow_hop_tail_guard_dash(Word actor, enum Move move,
    enum Input input, float frame)
{
    if (!is_hop(move) || input != INPUT_STEP) return false;
    const struct Motion *motion = &ground_motions[move];
    if (frame < (float)motion->follow) return false;
    uint16_t heading = input_direction(actor);
    forge_log(1, "[rise-lance] hop tail guard dash -> free direction: move=%u frame=%.1f follow=%u heading=%u -> %u",
        (unsigned)move, (double)frame, (unsigned)motion->follow,
        (unsigned)FIELD(uint16_t, actor, HEADING), (unsigned)heading);
    start_free_guard_dash(actor, heading);
    return true;
}

/* A late A (or late X after ZR+A) completes the human-cart chord while a
 * guard poke / guard dash / counter / tackle has already started.  Cancel
 * that action on the current frame instead of waiting for its follow frame
 * or dropping the second face. */
static bool try_human_cart_chord(Word actor, enum Input input, const char *source, float frame)
{
    if (input != INPUT_SHIELD_RUN && input != INPUT_DASH) return false;
    forge_log(1, "[rise-lance] human cart chord -> immediate cancel (%s): frame=%.1f input=%u",
        source, frame, (unsigned)input);
    guard_return_actor = 0;
    guard_return_ttl = 0;
    ground.direction = input_direction(actor);
    ground.directed = stick(actor);
    return follow_move(actor, input);
}

static unsigned guard_cancel_frame(enum Move move)
{
    switch (move) {
    // Lance FSM 252-257, 287-295, 304/310/325 -> switch C (137).
    /* 2.0.129: no early guard-cancel for the forward hop; its follow node is
     * the clip end, so ZR also waits until the forward hop has finished. */
    case HOP_B: case HOP_L: case HOP_R: return 38;
    case HOP_LONG: return 45;
    case MID: case HIGH: case COUNTER_WEAK: return 70;
    case SWEEP: return 100;
    case LEAP: return 109;
    case COUNTER_THRUST: return 110;
    case TACKLE: return 52;
    case SPIRAL: return 140;
    case SPIRAL_SECOND: return 120;
    case ANCHOR_MISS: return 50;
    case ANCHOR_THRUST: return 130;
    default: return 0;
    }
}

/* Stick-only recovery is separate from the earlier attack and evade windows.
 * Shield ends without a stick condition use a provisional recovery after impact. */
static unsigned walk_cancel_frame(enum Move move)
{
    switch (move) {
    case MID: case HIGH: case COUNTER_WEAK: case COUNTER_THRUST: case SWEEP: case LEAP:
        return guard_cancel_frame(move);
    case ANCHOR_MISS: case ANCHOR_THRUST: case SPIRAL: case SPIRAL_SECOND: case TACKLE:
        return guard_cancel_frame(move);
    case TURN_END: case LAND_END: return 90;
    case BASH: return 60;
    case SHIELD_BASH: return 90;
    /* Shield Charge's finishing thrust: the hit ends at frame 30; cancel
     * at 44 (14 frames after impact) and allow stick-move cancel at 64. */
    case SHIELD_THRUST: return 64;
    case CROSS: return 110;
    default: return 0;
    }
}

static bool follow_window(enum Move move, enum Input input, float frame, bool buffering)
{
    if (input == WAIT) return false;
    /* 2.0.193: Skyward's first attack (SKY_START/SKY_UP) and the airborne
     * portion of the second attack (SKY_DOWN) cannot be cancelled.  Keep
     * buffering the input across those phases, but never release it before
 * the landing cancel node (2.0.196: SKY_LAND F68).  Returning buffering here
     * bypasses the generic precise-guard early window as well. */
    if (move >= SKY_START && move <= SKY_DOWN) return buffering;
/* 2.0.184: the follow-up precise guard after a successful precise guard
 * (JUST_HIT, 106 frames) may cancel the recovery.  2.0.195 opened at
 * end-12 (F94); 2.0.198 opened at end-18 (F88); 2.0.201 asks for it a bit
 * earlier, so open at end-24 (F82).  The normal 15-frame pre-input buffers
 * from F67 but cannot skip any
 * earlier frame.  All other follow actions keep their existing F30/B15
 * JUST_HIT window. */
    if (move == JUST_HIT && input == INPUT_GUARD) {
        const struct Motion *just_hit = &ground_motions[JUST_HIT];
        unsigned open = just_hit->end > JUST_HIT_REGUARD_EARLY ?
            just_hit->end - JUST_HIT_REGUARD_EARLY : 0;
        if (buffering && just_hit->buffer < open) open -= just_hit->buffer;
        return frame >= (float)open;
    }
    if (input == INPUT_GUARD) {
        unsigned guard_start = guard_cancel_frame(move);
        /* With the precise-guard switch skill selected, guard cancels use
         * the move's ordinary follow window (e.g. MID/HIGH F36, pre-input
         * 15 frames) instead of the late native guard-cancel frame (F70).
         * This is what lets a normal thrust chain into precise guard like
         * any other combo follow-up.  Normal guard keeps the original
         * guard-cancel timing. */
        if ((book_precise_guard[active_book] || is_hop(move)) &&
            !(move >= DASH_F && move <= DASH_B) && move != TACKLE) {
            unsigned start = ground_motions[move].follow;
            unsigned prior = ground_motions[move].buffer;
            if (start) return frame >= (float)start - (buffering ? prior : 0);
        }
        if (guard_start) return frame >= guard_start;
    }
    const struct Motion *motion = &ground_motions[move];
    unsigned start = motion->follow, prior = motion->buffer;
    /* 2.0.143: HOP_F's ordinary follow-ups use F34 (see POSE above), while
     * its ZR+X guard-dash follow stays at the 2.0.141 F38 the user liked.
     * Pre-input uses this hop's configured opening frame. */
    if (move == HOP_F && input == INPUT_STEP) {
        start = 38;
        prior = 38 - hop_preinput_frame(move);
    }
    /* 2.0.143/2.0.197: normal attacks after a hop are separately earlier
     * than that hop's other follow-ups.  Start at 4 frames, then 2.0.197 asks
     * for another 4 (total HOP_ATTACK_CANCEL_EARLY=8).  Pre-input still opens
     * at the hop's configured opening frame because prior is recomputed. */
    if (is_hop(move) && (input == INPUT_MID || input == INPUT_HIGH)) {
        if (start > (unsigned)HOP_ATTACK_CANCEL_EARLY)
            start -= (unsigned)HOP_ATTACK_CANCEL_EARLY;
        prior = start - hop_preinput_frame(move);
    }
    /* 2.0.196: hop -> hop specifically cancels four frames earlier.  Keep the
     * pre-input opening at its old frame by reducing prior by the same amount
     * (e.g. HOP_F execution F34->F30 while pre-input still opens at F8). */
    /* 2.0.275: backsteps (HOP_B/HOP_LONG) keep their normal cancel frame
     * (F36/F38) and pre-input; only forward/side hop-to-hop keeps the
     * 4-frame early cancel. */
    if (is_hop(move) && !is_backstep_hop(move) && input == INPUT_EVADE) {
        if (start > (unsigned)HOP_CHAIN_CANCEL_EARLY) {
            start -= (unsigned)HOP_CHAIN_CANCEL_EARLY;
            prior = prior > (unsigned)HOP_CHAIN_CANCEL_EARLY ?
                prior - (unsigned)HOP_CHAIN_CANCEL_EARLY : 0;
        }
    }
    switch (move) {
    case CROSS:
        /* 2.0.179: CROSS and the other followable attacks below no longer
         * whitelist individual inputs.  Their own FSM follow/pre-input node
         * stays the timing gate; every recognised action routes through the
         * common follow_move dispatcher. */
        break;
    case DASH_F: case DASH_L: case DASH_R: case DASH_B:
        /* 2.0.119 timing retained; 2.0.179 allows every action at the same
         * GUARD_DASH_PREINPUT_FRAME / follow node (no input whitelist). */
        break;
    case SWEEP:
        if (input == INPUT_MID) start = 48;
        if (ground.count < 3 && input == INPUT_STEP) start = 46;
        break;
    case GUARD_POKE:
        // FSM 4030: only movement cancels before the guard loop.
        if (input == INPUT_EVADE) {
            /* 2.0.128: guard poke -> hop is later (was start=20/prior=2);
             * keep the pre-input opening at F18 but execute at F28. */
            start = 28;
            prior = 10;
        } else if (input == INPUT_GUARD_POKE) {
            /* 2.0.136: the full 32-frame guard poke plays.  Open the next
             * poke's pre-input later, at F18 (was F8); buffer only, carry it
             * into POKE_HOLD and execute there at F0 (no extra pause).  Do
             * not execute a second poke during GUARD_POKE itself. */
            start = 18;
            prior = 0;
            if (!buffering) return false;
        }
        /* 2.0.179: every other action (guard, sheathe, sweep, reverse,
         * counter, ...) now uses GUARD_POKE's existing F18/F10 node. */
        break;
    case POKE_HOLD:
        if (input == INPUT_GUARD_POKE) {
            /* 2.0.135: no extra hold.  The carried next poke executes at
             * POKE_HOLD F0, immediately after the full 32-frame GUARD_POKE;
             * a fresh press also executes right away.  Cycle = 32 frames. */
            start = 0;
            prior = 0;
        }
        else if (input == INPUT_GUARD || input == INPUT_MID ||
                 input == INPUT_HIGH || input == INPUT_SWEEP) return false;
        break;
    case JUST_HIT:
        if (input == INPUT_EVADE) {
            start = 26;
            prior = 10;
        }
        break;
    case SPIRAL: case SPIRAL_SECOND:
        /* 2.0.179: ALL follow actions open at each move's own follow node.
         * 2.0.195: the 2.0.186 hit-end nodes were too fast; SPIRAL is F113,
         * SPIRAL_SECOND F86 and the finisher F52, with 30-frame pre-input. */
        break;
    case RUN_DOUBLE:
        if (input == INPUT_COUNTER || input == INPUT_TACKLE) prior = 40;
        break;
    case TURN_END: case LAND_END: case LAND_THRUST:
        if (input == INPUT_STEP && move == LAND_THRUST) prior = 10;
        /* 2.0.64 custom extension (MHGU does not allow this): the aerial
         * finisher lands into LAND_THRUST and then LAND_END, and the dash
         * reverse sweep (TURN_SWEEP) recovers in TURN_END.  Let the current
         * book's human cart (original Dash / Shield Charge) cancel these
         * recoveries at the same follow window as the other attacks. */
        break;
    case SHIELD_RUN:
        if (input == INPUT_REVERSE) prior = 10;
        else if (input != INPUT_HIGH && input != INPUT_MID) return false;
        break;
    case SHIELD_STOP:
        if (input == INPUT_EVADE) {
            start = 50;
            prior = 10;
        } else if (input == INPUT_MID || input == INPUT_HIGH || input == INPUT_REVERSE) {
            start = 0;
        } else return false;
        break;
    case ANCHOR_MISS: case ANCHOR_THRUST:
        if (input != INPUT_MID && input != INPUT_HIGH && input != INPUT_EVADE &&
            input != INPUT_DASH && input != INPUT_SHIELD_RUN && input != INPUT_GUARD) return false;
        break;
    case SKY_LAND:
        /* 2.0.179: the landing accepts every action.  2.0.195: all actions
         * (including evade) use the landing F68/B30 node. */
        break;
    /* 2.0.193: Skyward phases are handled at the top of follow_window: they
     * only buffer input and cannot cancel in the air.  The landing opens all
     * actions at F68.  The four leap/sweep bridge clips keep their
     * end node and 30-frame pre-input. */
    case SKY_START: case SKY_UP: case SKY_DOWN:
        return false;
    case MID_FROM_LEAP: case HIGH_FROM_LEAP:
    case MID_FROM_SWEEP: case HIGH_FROM_SWEEP:
        start = motion->end;
        prior = 30;
        break;
    case POWER_END:
        /* Power Guard's release stance keeps the Counter Thrust follow-up
         * available from its first frame; A is buffered until the window. */
        if (input == INPUT_HIGH || input == INPUT_MID) prior = start;
        break;
    default: break;
    }
    return frame >= (float)start - (buffering ? prior : 0);
}

static void remember_input(Word actor, enum Input input)
{
    if (input == WAIT) return;
    ground.buffered = input;
    ground.direction = input_direction(actor);
    ground.directed = stick(actor);
}

/* 2.0.179: the generic follow loop lives at the bottom of update_ground.
 * Self-timed pieces (Skyward rise/dive and the leap/sweep thrust bridges)
 * return early to run their own phase transition, so they never reached it.
 * Give those states the same pre-input buffer + execution check while they
 * still advance automatically when no follow is queued. */
static bool try_buffered_follow(Word actor, enum Move move, float frame,
    unsigned held, unsigned pressed, unsigned guard, bool menu)
{
    enum Input input = follow_input(move, menu ? 0 : held,
        menu ? 0 : pressed, guard, stick(actor));
    if (input != WAIT && follow_window(move, input, frame, true))
        remember_input(actor, input);
    if (follow_window(move, ground.buffered, frame, false)) {
        enum Input follow = ground.buffered;
        if (follow_move(actor, follow)) {
            forge_log(1, "[rise-lance] all-action follow: move=%u input=%u frame=%.1f",
                (unsigned)move, (unsigned)follow, frame);
            return true;
        }
    }
    return false;
}

/* Keep a queued chord briefly while the hunter finishes a draw, landing or
 * recovery. The old immediate drop made early presses in a quest feel as if
 * the chord had been missed. */
static void age_book_switch_request(void)
{
    if (!book_switch_pending) return;
    if (book_switch_age < BOOK_SWITCH_BUFFER_FRAMES) {
        ++book_switch_age;
        return;
    }
    book_switch_pending = false;
    book_switch_age = 0;
    Word actor = bound_actor;
    forge_log(2, "[rise-lance] swap chord dropped after %u frames: "
        "state=%u action=%u motion=0x%x frame=%u ground=%u landed=%u air=%u menu=%u",
        (unsigned)BOOK_SWITCH_BUFFER_FRAMES,
        actor ? (unsigned)FIELD(uint16_t, actor, ACTION_GROUP) : 0u,
        actor ? (unsigned)FIELD(uint16_t, actor, ACTION_NO) : 0u,
        actor ? (unsigned)FIELD(uint16_t, actor, MOTION) : 0u,
        actor ? (unsigned)FIELD(float, actor, MOTION_FRAME) : 0u,
        ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
        actor ? (unsigned)landed(actor) : 0u,
        actor ? (unsigned)(FIELD(Word, actor, AIR_STATE) & 0x400u) : 0u,
        (unsigned)swap_menu_owns_input());
}

/* 2.0.198: read the authored length of the actor's current motion.
 * 2.0.245: physical motion IDs encode the bank in the high byte and the slot
 * in the low byte: motion >> 8 selects [actor+0xf04+4*bank], low 8 bits is the
 * slot.  Absolute Evasion 0x60c is bank 6 slot 0x0c (co_6), not slot 0x10c of
 * the lance/preview banks (both bank 5), which is why every earlier lookup
 * returned 0 (logs: total=0).  Read the LMT header from the selected bank. */
static unsigned native_motion_total(Word actor)
{
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    unsigned bank_index = motion >> 8;
    unsigned slot = motion & 0xff;
    if (bank_index >= 16) return 0;
    Word object = FIELD(Word, actor, 0xf04 + 4 * bank_index);
    if (!object || FIELD(Word, object, 0) != base + LMT_VTABLE) return 0;
    Word bank = FIELD(Word, object, MOTION_DATA);
    if (!bank || FIELD(Word, bank, 0) != 0x00544d4c) return 0;
    if (FIELD(uint16_t, bank, 6) <= slot) return 0;
    Word header = FIELD(Word, bank, 8 + 4 * slot);
    if (!header) return 0;
    return FIELD(Word, header, 8);
}

static uint16_t absolute_art_aim(Word actor, uint16_t stored)
{
    return stick(actor) ? input_direction(actor) : stored;
}

/* 2.0.235 changed the Absolute Evasion follow-up from the first third to the
 * final third.  2.0.243 fixed the motion-total lookup and used a 52-frame
 * fallback, but the real 2.0.243 log still showed total=0 and the user judged
 * 52 frames (about two-thirds of the clip) too late.  2.0.244 opens at half
 * the reported total (rounded up); when the total is still unavailable, use
 * 40 frames.  This remains well after the old buggy 26-frame opening. */
static unsigned absolute_art_cancel_open(unsigned total)
{
    return total > 2 ? (total + 1) / 2 : 40;
}

/* 2.0.200: forge_onUpdate runs every frame, unlike the action/weapon hooks
 * which only see an absolute art when it is ending.  Trigger the draw attack
 * here once the buffered X reaches the follow-up window. */
static void update_absolute_art_draw(Word actor)
{
    if (!actor || !preview_actor(actor) || absolute_draw_actor != actor ||
        menu_owns_input()) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    if (group != 0x4000 || !absolute_art(action)) return;
    unsigned total = native_motion_total(actor);
    unsigned open = absolute_art_cancel_open(total);
    float frame = FIELD(float, actor, MOTION_FRAME);
    if (frame < (float)open) return;
    uint16_t aim = absolute_art_aim(actor, absolute_draw_heading);
    if (aim) face(actor, aim);
    forge_log(1, "[rise-lance] absolute art -> draw attack: action=%u motion=0x%x frame=%.1f total=%u open=%u",
        action, (unsigned)FIELD(uint16_t, actor, MOTION),
        frame, total, open);
    forge_log(1, "[rise-lance] absolute art draw aim: dir=%u stick=%u",
        (unsigned)aim, stick(actor) ? 1u : 0u);
    absolute_draw_actor = 0;
    absolute_guard_actor = 0;
    clear_ground(actor);
    FIELD(uint8_t, actor, DRAWN) |= 1;
    native_action(actor, 16, 11, 0);
}

/* 2.0.204: ZR pressed during Absolute Evasion cancels the art at the same
 * cancel window as the draw attack and enters the native 32:7 draw-guard
 * entry facing the stick direction.  sheathed_guard_actor makes the existing
 * guard hook choose normal guard or precise guard from the active book. */
static void update_absolute_art_guard(Word actor)
{
    if (!actor || !preview_actor(actor) || absolute_guard_actor != actor ||
        menu_owns_input() || !landed(actor)) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    if (group != 0x4000 || !absolute_art(action)) return;
    unsigned total = native_motion_total(actor);
    unsigned open = absolute_art_cancel_open(total);
    float frame = FIELD(float, actor, MOTION_FRAME);
    if (frame < (float)open) return;
    uint16_t aim = absolute_art_aim(actor, absolute_guard_heading);
    if (aim) face(actor, aim);
    forge_log(1, "[rise-lance] absolute art -> draw guard: action=%u motion=0x%x frame=%.1f total=%u open=%u dir=%u precise=%u",
        action, (unsigned)FIELD(uint16_t, actor, MOTION), frame, total, open,
        (unsigned)aim, book_precise_guard[active_book] ? 1u : 0u);
    absolute_guard_actor = 0;
    absolute_draw_actor = 0;
    clear_ground(actor);
    guard_busy_actor = 0;
    guard_busy_age = 0;
    guard_return_actor = 0;
    guard_return_ttl = 0;
    sheathed_guard_actor = actor;
    sheathed_guard_ttl = 120;
    native_action(actor, 32, 7, 0);
}

/* 2.0.205: the draw attack (16:11) needed the native down-step airborne
 * chain (action38).  The old check in lance_weapon only ran when physics had
 * already left the floor, and its 130-unit floor probe missed high cliffs.
 * 2.0.236 adds the same per-frame path for ordinary MID/HIGH thrusts and
 * probes a short distance ahead while the attack is still lunging: the
 * hunter can be supported under the feet right up to the last frame at the
 * cliff, so waiting for probe_floor_near() to fail is too late. */
static bool is_cliff_normal_attack_move(enum Move move)
{
    switch (move) {
    case MID: case HIGH:
    case MID_FROM_LEAP: case HIGH_FROM_LEAP:
    case MID_FROM_SWEEP: case HIGH_FROM_SWEEP:
        return true;
    default:
        return false;
    }
}

static void reset_cliff_jump_guard(void)
{
    cliff_jump_guard_actor = 0;
    cliff_jump_guard_seen = 0;
    cliff_jump_guard_grace = 0;
    cliff_jump_guard_fresh_attack = 0;
    cliff_jump_guard_age = 0;
    cliff_jump_guard_landing_ttl = 0;
}

static void arm_cliff_jump_guard(Word actor, const char *reason)
{
    if (!actor || !preview_actor(actor)) return;
    /* The engine can issue action38 more than once while the same jump is
     * already active.  Do not wipe a fresh air-attack press in that case. */
    if (cliff_jump_guard_actor == actor && cliff_jump_guard_seen &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 38) return;
    reset_cliff_jump_guard();
    cliff_jump_guard_actor = actor;
    cliff_jump_guard_grace = 1;
    forge_log(1, "[rise-lance] cliff jump guard armed: why=%s group=%u action=%u motion=0x%x physics=%u landed=%u",
        reason ? reason : "unknown",
        (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION),
        (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
        landed(actor) ? 1u : 0u);
}

static void cliff_jump_aerial_attack(Word actor)
{
    if (cliff_jump_guard_actor != actor) return;
    unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
    unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
    mask_zr_synthetic_faces(&held, &pressed);
    bool fresh = cliff_jump_guard_fresh_attack ||
        (pressed & (HUNTER_X | HUNTER_A));
    if (!fresh) return;
    forge_log(1, "[rise-lance] cliff jump aerial attack: action=%u motion=0x%x physics=%u landed=%u",
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION),
        (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
        landed(actor) ? 1u : 0u);
    reset_cliff_jump_guard();
}

static void update_cliff_jump_guard(Word actor)
{
    if (!actor || !preview_actor(actor)) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (group == 16 && action == 38 && cliff_jump_guard_actor != actor)
        arm_cliff_jump_guard(actor, "seen action38");
    if (cliff_jump_guard_actor != actor) return;
    if (group == 16 && action == 38) {
        cliff_jump_guard_seen = 1;
        cliff_jump_guard_age = 0;
    }
    /* The press that started the cliff attack is still on the button edge
     * when the helper arms this guard.  Ignore that one frame and count only
     * an X/A press made after the jump actually began. */
    if (cliff_jump_guard_grace) {
        cliff_jump_guard_grace = 0;
    } else if (!menu_owns_input()) {
        unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
        unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
        mask_zr_synthetic_faces(&held, &pressed);
        if (pressed & (HUNTER_X | HUNTER_A)) {
            if (!cliff_jump_guard_fresh_attack) {
                forge_log(1, "[rise-lance] cliff jump fresh attack input: action=%u motion=0x%x physics=%u landed=%u",
                    action, motion,
                    (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
                    landed(actor) ? 1u : 0u);
            }
            cliff_jump_guard_fresh_attack = 1;
        }
    }
    if (group == 16 && (action == LANCE_JUMP_THRUST || motion == 0x596)) {
        cliff_jump_aerial_attack(actor);
        if (cliff_jump_guard_actor != actor) return;
    }
    if (!cliff_jump_guard_seen) {
        if (++cliff_jump_guard_age > 8) {
            forge_log(1, "[rise-lance] cliff jump guard dropped, action38 not accepted: action=%u motion=0x%x physics=%u",
                action, motion,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE));
            reset_cliff_jump_guard();
        }
        return;
    }
    if (!landed(actor) || (group == 16 && action == 38)) {
        cliff_jump_guard_landing_ttl = 0;
        return;
    }
    if (!cliff_jump_guard_landing_ttl) {
        cliff_jump_guard_landing_ttl = 45;
        forge_log(1, "[rise-lance] cliff jump landed without aerial attack: action=%u motion=0x%x physics=%u fresh=%u",
            action, motion,
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            (unsigned)cliff_jump_guard_fresh_attack);
    } else if (--cliff_jump_guard_landing_ttl == 0) {
        forge_log(1, "[rise-lance] cliff landing guard expired: action=%u motion=0x%x",
            action, motion);
        reset_cliff_jump_guard();
    }
}

/* A native attack request with no fresh X/A press is normally ignored by
 * ReadInput, but the action hook's attack_request path still calls
 * begin_move().  After an unarmed cliff jump this is exactly what replayed
 * the earlier attack press as an automatic ground MID/HIGH on touchdown. */
static bool cliff_jump_blocks_stale_attack(Word actor, Word group, Word action,
                                           enum Move move, unsigned pressed)
{
    if (cliff_jump_guard_actor != actor || !cliff_jump_guard_seen) return false;
    if (group != 16 || (move != MID && move != HIGH) || !landed(actor)) return false;
    if (cliff_jump_guard_fresh_attack || (pressed & (HUNTER_X | HUNTER_A)))
        return false;
    forge_log(1, "[rise-lance] cliff landing stale ground attack suppressed: request=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x landing_ttl=%u",
        (unsigned)group, (unsigned)action,
        (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION),
        (unsigned)FIELD(uint16_t, actor, BUTTONS_HELD),
        pressed, (unsigned)cliff_jump_guard_landing_ttl);
    return true;
}

/* Normal thrusts can turn toward the stick by only 20 degrees while their
 * lunge is running, and the free-state request may keep the old facing too.
 * Probe the stick direction captured when the move started (step_direction),
 * not just the limited facing, so the high cliff the player is aiming at is
 * what action38 sees.  Draw attacks already aim with the stick at the start. */
static uint16_t attack_cliff_probe_direction(Word actor, bool draw)
{
    if (draw) return FIELD(uint16_t, actor, HEADING);
    if (ground_active(actor) && in_carrier(actor) &&
        is_cliff_normal_attack_move(ground.move))
        return ground.step_direction;
    if (stick(actor)) return input_direction(actor);
    return FIELD(uint16_t, actor, HEADING);
}

static void attack_cliff_jump(Word actor, bool draw, enum Move move,
                              unsigned action, unsigned motion,
                              float y, float floor, float drop, float distance,
                              bool lookahead)
{
    uint16_t heading = FIELD(uint16_t, actor, HEADING);
    if (draw) {
        if (lookahead)
            forge_log(1, "[rise-lance] draw attack cliff ahead -> action38: action=%u motion=0x%x drop=%.1f dist=%.1f y=%.1f heading=%u",
                action, motion, (double)drop, (double)distance, (double)y, (unsigned)heading);
        else
            forge_log(1, "[rise-lance] draw attack downstep jump request: action=%u motion=0x%x y=%.1f floor=%.1f drop=%.1f",
                action, motion, (double)y, (double)floor, (double)(y - floor));
        draw_attack_queue_actor = 0;
        draw_attack_queue_input = WAIT;
    } else if (lookahead) {
        forge_log(1, "[rise-lance] normal attack cliff ahead -> action38: move=%u action=%u motion=0x%x drop=%.1f dist=%.1f y=%.1f heading=%u",
            (unsigned)move, action, motion, (double)drop, (double)distance,
            (double)y, (unsigned)heading);
    } else {
        forge_log(1, "[rise-lance] normal attack downstep jump request: move=%u action=%u motion=0x%x y=%.1f floor=%.1f drop=%.1f",
            (unsigned)move, action, motion, (double)y, (double)floor,
            (double)(y - floor));
    }
    ground.buffered = WAIT;
    ground.direction = 0;
    ground.directed = false;
    clear_ground(actor);
    FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
    arm_cliff_jump_guard(actor, draw ? "draw attack cliff" : "normal attack cliff");
    native_action(actor, 16, 38, 0);
}

static void update_attack_cliff_jump(Word actor)
{
    update_cliff_jump_guard(actor);
    if (!actor || !preview_actor(actor) || menu_owns_input()) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    bool draw = false;
    enum Move move = NONE;
    if (group == 16 && action == 11 &&
        (motion == 0x582 || motion == 0x569 || motion == 0x501)) {
        draw = true;
    } else if (group == 16 && action == LANCE_GROUND_ACTION) {
        if (ground_active(actor) && in_carrier(actor) &&
            is_cliff_normal_attack_move(ground.move)) {
            move = ground.move;
        } else if (motion == 0x5d9) {
            move = MID;
        } else if (motion == 0x5da) {
            move = HIGH;
        } else {
            return;
        }
    } else {
        return;
    }
    float y = FIELD(float, actor, POSITION_Y);
    float target = 0.f, diff = 0.f;
    bool surface = probe_step_floor(actor, &target, &diff);
    bool drops = surface && y - target > 30.f;
    if (!drops && probe_floor_near(actor)) {
        /* Only probe ahead during the active thrust.  Once the attack is in
         * recovery, facing a cliff is no longer a reason to jump. */
        float frame = FIELD(float, actor, MOTION_FRAME);
        bool lunge_window = draw ? motion == 0x582 : frame <= 48.f;
        if (!lunge_window) return;
        float ahead_drop = 0.f, ahead_distance = 0.f;
        uint16_t probe_direction = attack_cliff_probe_direction(actor, draw);
        bool ahead = probe_cliff_ahead(actor, probe_direction,
                                      &ahead_drop, &ahead_distance);
        /* A high cliff uses the same 160-unit reach as the forward hop's
         * high cliff check (log 2.0.236: drop=1808 at dist=160).  A lower
         * 30..120 step stays near-range, so ordinary attacks do not jump at
         * every staircase in front of them. */
        bool accepted = ahead &&
            (ahead_drop > 120.f || ahead_distance <= 32.f);
        if (frame < 1.f) {
            forge_log(1, "[rise-lance] attack cliff probe: kind=%u move=%u action=%u motion=0x%x heading=%u probe=%u stick=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f accepted=%u",
                draw ? 1u : 2u, (unsigned)move, action, motion,
                (unsigned)FIELD(uint16_t, actor, HEADING),
                (unsigned)probe_direction, stick(actor) ? 1u : 0u,
                (double)ahead_drop, (double)ahead_distance,
                (double)frame, (double)y, accepted ? 1u : 0u);
        }
        if (!accepted) return;
        uint16_t old_heading = FIELD(uint16_t, actor, HEADING);
        if (old_heading != probe_direction) {
            face(actor, probe_direction);
            forge_log(1, "[rise-lance] attack cliff aim: kind=%u heading %u -> %u probe=%u",
                draw ? 1u : 2u, (unsigned)old_heading,
                (unsigned)probe_direction, (unsigned)probe_direction);
        }
        attack_cliff_jump(actor, draw, move, action, motion, y,
                          y - ahead_drop, ahead_drop, ahead_distance, true);
        return;
    }
    float floor = drops ? target : FIELD(float, actor, FLOOR_Y);
    attack_cliff_jump(actor, draw, move, action, motion, y,
                      floor, y - floor, 0.f, false);
}

/* 2.0.238: keep a ZR+X+A request only while native input can still turn it
 * into the current book's human cart.  After landing in an unrelated action
 * allow a short grace for the native action to start; then drop it so a later
 * charge windup cannot inherit an old button chord.  The runtime is also
 * reset when the book profile is applied after a cart/respawn. */
static void update_charge_human_cart(Word actor)
{
    if (!charge_human_cart_chord_actor) return;
    if (!actor || actor != charge_human_cart_chord_actor) {
        charge_human_cart_chord_actor = 0;
        charge_human_cart_chord_ttl = 0;
        charge_human_cart_chord_landed = 0;
        forge_log(1, "[rise-lance] charge landing human cart chord cleared: actor changed");
        return;
    }
    if (!book_shield_charge[active_book]) {
        charge_human_cart_chord_actor = 0;
        charge_human_cart_chord_ttl = 0;
        charge_human_cart_chord_landed = 0;
        forge_log(1, "[rise-lance] charge landing human cart chord cleared: current book uses Dash");
        return;
    }
    /* The normal ground chord handler already started the requested Shield
     * Charge.  Do not let its temporary buffer survive into a later jump or
     * another native charge state. */
    if (landed(actor) && ground_active(actor) && ground.move == SHIELD_RUN) {
        charge_human_cart_chord_actor = 0;
        charge_human_cart_chord_ttl = 0;
        charge_human_cart_chord_landed = 0;
        forge_log(1, "[rise-lance] charge landing human cart chord cleared: shield charge already active");
        return;
    }
    bool landed_noncharge = false;
    if (preview_actor(actor) && landed(actor)) {
        unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned action = FIELD(uint16_t, actor, ACTION_NO);
        bool charge_state = group == 16 &&
            (action == LANCE_DASH_ACTION || action == 41 ||
             action == 47 || action == 62);
        if (!charge_state) {
            landed_noncharge = true;
            if (++charge_human_cart_chord_landed >= 10) {
                charge_human_cart_chord_actor = 0;
                charge_human_cart_chord_ttl = 0;
                charge_human_cart_chord_landed = 0;
                forge_log(1, "[rise-lance] charge landing human cart chord cleared after landing: action=%u motion=0x%x",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION));
                return;
            }
        }
    }
    if (!landed_noncharge) charge_human_cart_chord_landed = 0;
    if (!charge_human_cart_chord_ttl || --charge_human_cart_chord_ttl == 0) {
        charge_human_cart_chord_actor = 0;
        charge_human_cart_chord_ttl = 0;
        charge_human_cart_chord_landed = 0;
        forge_log(1, "[rise-lance] charge landing human cart chord expired: action=%u motion=0x%x",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION));
    }
}

/* 2.0.218: a backstep that hands off to the natural fall exactly as its
 * center crosses a step edge can still look like it is dropping from on top
 * of the step.  Add a small displacement along the backstep's own travel
 * direction so the hunter clears the edge first.  The offset is deliberately
 * small (one probe step plus a margin), not a teleport. */
static const float BACKSTEP_EDGE_NUDGE_FIXED = 24.f;
static const float BACKSTEP_EDGE_NUDGE_LIMIT = 32.f;
static const float BACKSTEP_EDGE_NUDGE_MARGIN = 8.f;

static void backstep_edge_nudge(Word actor, enum Move move, float frame, float offset)
{
    if (!actor || offset <= 0.f) return;
    float x = FIELD(float, actor, POSITION_X) +
        lance_sine(ground.step_direction) * offset;
    float z = FIELD(float, actor, POSITION_Z) +
        lance_sine((uint16_t)(ground.step_direction + 0x4000u)) * offset;
    FIELD(float, actor, POSITION_X) = x;
    FIELD(float, actor, POSITION_Z) = z;
    forge_log(1, "[rise-lance] backstep edge nudge: move=%u frame=%.1f offset=%.1f x=%.1f z=%.1f",
        (unsigned)move, (double)frame, (double)offset, (double)x, (double)z);
}

/* 2.0.201 (log134): the backstep floor checks inside the action/weapon hooks
 * still did not run during the hovered frames, so HOP_B/HOP_LONG kept
 * standing in mid-air until the clip ended.  forge_onUpdate runs every
 * frame: as soon as the near floor probe finds no support, hand the hunter
 * to the natural terrain drop.  Only backsteps use this per-frame path. */
static void update_backstep_air(Word actor)
{
    if (!actor || !preview_actor(actor) || !ground_active(actor)) return;
    if (!is_backstep_hop(ground.move) || menu_owns_input()) return;
    float current_drop = 0.f;
    bool near = probe_floor_drop_near(actor, &current_drop);
    /* On a down-slope the near-floor test can still report support while the
     * hunter is visibly above the floor.  Only the hovering case (10..50
     * above the current floor) upgrades to a fall; a grounded hop uses the
     * normal step snapping. */
    float slope_drop = 0.f, slope_distance = 0.f;
    bool downslope = near && current_drop > 10.f &&
        probe_downslope_ahead(actor, ground.step_direction,
                              &slope_drop, &slope_distance) &&
        slope_drop > 30.f && slope_distance <= 96.f;
    if (near) {
        if (!downslope) return;
        float frame = FIELD(float, actor, MOTION_FRAME);
        float nudge = 0.f;
        if (slope_distance <= BACKSTEP_EDGE_NUDGE_LIMIT)
            nudge = slope_distance + BACKSTEP_EDGE_NUDGE_MARGIN;
        forge_log(1, "[rise-lance] backstep downslope ahead -> natural fall: move=%u frame=%.1f y=%.1f drop=%.1f dist=%.1f",
            (unsigned)ground.move, frame,
            (double)FIELD(float, actor, POSITION_Y), (double)slope_drop,
            (double)slope_distance);
        backstep_edge_nudge(actor, ground.move, frame, nudge);
        clear_ground(actor);
        FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
        native_action(actor, 4, 1, 0);
        return;
    }
    float floor = FIELD(float, actor, FLOOR_Y);
    float fall = FIELD(float, actor, POSITION_Y) - floor;
    forge_log(1, "[rise-lance] backstep per-frame no floor -> natural fall: move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f",
        (unsigned)ground.move, FIELD(float, actor, MOTION_FRAME),
        (double)FIELD(float, actor, POSITION_Y), (double)floor, (double)fall);
    backstep_edge_nudge(actor, ground.move, FIELD(float, actor, MOTION_FRAME),
                        BACKSTEP_EDGE_NUDGE_FIXED);
    clear_ground(actor);
    FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
    native_action(actor, 4, 1, 0);
}

/* The native draw attack (16:11) is a two-motion chain inside one action:
 * slot 130 (0x582, 51 frames) is the attacking part.  Its last GU hit event
 * is frame 49, so follow-ups open on the clip's final frame 50, after the
 * damage has landed, not at the start of the lunge.  Inputs are accepted
 * and buffered from the first frame by the draw attack queue below. Slot 105
 * (0x569, Rise 101, 107 frames) is a recovery-only motion with no attack;
 * any press during it should follow immediately. */
static bool draw_attack_recovery(Word actor, unsigned state, unsigned action, float frame)
{
    if (!actor || state != 16 || action != 11 ||
        !(FIELD(uint8_t, actor, DRAWN) & 1)) return false;
    Word bank = FIELD(Word, preview, MOTION_DATA);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (!bank || motion < 0x500) return false;
    unsigned slot = motion - 0x500;
    if (FIELD(uint16_t, bank, 6) <= slot) return false;
    Word header = FIELD(Word, bank, 8 + 4 * slot);
    if (!header) return false;
    if (slot == 105) return true;
    unsigned total = FIELD(Word, header, 8);
    if (!total) return false;
    unsigned open = total > 4 ? total - 4 : 1;
    if (slot == 130) open = DRAW_ATTACK_OPEN_FRAME;
    return frame >= (float)open;
}

/* Rise FSM "入替技C" (CmdType 8/31) opens a scroll swap only after the
 * CkFrame listed in 派生条件.csv. Attacks without such a row cannot be
 * interrupted by a swap in Rise, so wait until their authored clip ends.
 * Stances, guard loops, hops and guard dashes keep their old timing. */
static unsigned ground_swap_open(enum Move move)
{
    if (move >= sizeof ground_motions / sizeof *ground_motions) return 0;
    const struct Motion *motion = &ground_motions[move];
    /* 2.0.193: Skyward phases cannot be cancelled in the air; return a value
     * beyond the current clip end so no scroll swap opens before the
     * auto-transition.  The landing opens at its hit end F10.  The thrust
     * bridges still use their phase end. */
    if (move >= SKY_START && move <= SKY_DOWN)
        return (unsigned)motion->end + 1u;
    if (move == SKY_LAND)
        return motion->follow;
    if (move >= MID_FROM_LEAP && move <= HIGH_FROM_SWEEP)
        return motion->end;
    /* 2.0.119: each step's swap follows the same cancel node as its ordinary
     * follow-ups (the source move's own follow frame), not the old frame-0
     * rule for non-attacks.  A guard dash -> hop transition still uses the
     * guard dash's node, never the hop's. */
    if ((move >= DASH_F && move <= DASH_B) || is_hop(move))
        return motion->follow;
    unsigned hit_end = 0;
    bool attack = move == LAND_THRUST;
    for (unsigned i = 0; i < 3; ++i) {
        if (motion->hits[i].end > hit_end) hit_end = motion->hits[i].end;
        if (motion->hits[i].end) attack = true;
    }
    unsigned rise = 0;
    switch (move) {
    case MID: case HIGH: case COUNTER_WEAK: rise = 64; break;
    case COUNTER_THRUST: rise = 104; break;
    case LEAP: rise = 103; break;
    case SWEEP: rise = 94; break;
    case POWER_END: rise = 57; break;
    case ANCHOR_MISS: rise = 44; break;
    case ANCHOR_THRUST: rise = 124; break;
    case SPIRAL: case SPIRAL_SECOND: rise = 94; break;
    case SPIRAL_FINISH: rise = 42; break;
    case SKY_LAND: rise = 110; break;
    default: break;
    }
    unsigned open = 0;
    if (attack) {
        /* Use the move's own recovery/follow window when it opens earlier
         * than the shifted Rise row; otherwise keep the Rise row. */
        unsigned recovery = motion->follow ? motion->follow : motion->end;
        open = rise && rise < recovery ? rise : recovery;
    } else if (rise) {
        open = motion->follow && motion->follow < rise ? motion->follow : rise;
    }
    /* Never allow the swap to cut an active hitbox. A held/looping move
     * whose hit table reaches past the clip (Shield Charge) keeps its
     * recovery window instead of being pushed past the end. */
    if (hit_end && hit_end <= motion->end && open && open <= hit_end)
        open = hit_end + 1;
    return open;
}

/* Consume the ZL+X+A chord when the local lance can start a swap. Busy
 * states are retried until the short buffer above expires. */
static bool charge_finish_main(Word actor);
static bool charge_finish_recovery(Word actor);

static bool try_begin_scroll_swap(Word actor)
{
    if (!book_switch_pending) return false;
    if (!swap_assets_ready()) {
        static bool logged;
        if (!logged) {
            logged = true;
            forge_log(3, "[rise-lance] swap motions missing; replace rise_lance_preview.arc");
        }
        return false;
    }
    if (!preview_actor(actor) || !landed(actor) || swap_menu_owns_input() ||
        (FIELD(Word, actor, AIR_STATE) & 0x400u))
        return false;
    if (ground_active(actor) && is_swap_move(ground.move))
        return false;
    unsigned state = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    bool drawn = (FIELD(uint8_t, actor, DRAWN) & 1) != 0;
    bool idle = ((state == 1 || state == 2) && action <= 5) ||
        (drawn && state == 16 && action == 0);
    bool guard_stance = state == 32;
    float finisher_frame = FIELD(float, actor, MOTION_FRAME);
    /* 2.0.63: the finisher's follow-up window is shared by every follow-up,
     * including the scroll swap.  The ZL+X+A request is buffered for 96
     * frames, so without this exception a press during the finisher waited
     * for idle (after the 0x501 recovery) and felt later than the attack /
     * human-cart follow-ups.  Allow the swap at the same F72 cancel point,
     * and immediately in the finisher's recovery segment. */
    bool finisher_follow = false;
    if (charge_finish_main(actor)) {
        if (finisher_frame < (float)CHARGE_FINISH_FOLLOW_FRAME) return false;
        finisher_follow = true;
    } else if (charge_finish_recovery(actor)) {
        finisher_follow = true;
    }
    if (!finisher_follow) {
        if (ground_active(actor) &&
            finisher_frame < (float)ground_swap_open(ground.move))
            return false;
        if (!guard_stance && !idle && !ground_active(actor) &&
            !draw_attack_recovery(actor, state, action, finisher_frame))
            return false;
    }
    if (finisher_follow)
        forge_log(1, "[rise-lance] charge finish swap follow: state=%u action=%u motion=0x%x frame=%.1f",
            state, action, (unsigned)FIELD(uint16_t, actor, MOTION), finisher_frame);
    forge_log(1, "[rise-lance] swap start state=%u action=%u motion=0x%x frame=%u drawn=%u ground=%u move=%u",
        state, action, (unsigned)FIELD(uint16_t, actor, MOTION),
        (unsigned)finisher_frame, drawn ? 1u : 0u,
        ground_active(actor) ? 1u : 0u,
        ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE);
    enum Move start = drawn ? SWAP_DRAWN :
        state == 2 && action == 2 ? SWAP_SPRINT : SWAP_SHEATHED;
    if (!begin_move(actor, start, 0, 6)) {
        book_switch_pending = false;
        book_switch_age = 0;
        forge_log(3, "[rise-lance] Swap motion bind rejected state=%u action=%u ground=%u move=%u",
            state, action, ground_active(actor) ? 1u : 0u, (unsigned)ground.move);
        return false;
    }
    active_book = book_switch_target & 1u;
    book_switch_pending = false;
    book_switch_age = 0;
    book_switch_to = active_book;
    book_switch_seen = true;
    options_dirty = true;
    sync_book_profile(actor, "scroll switch", false);
    forge_log(1, "[rise-lance] scroll art sync: book=%s slot0=%u slot1=%u points0=%u points1=%u required0=%u required1=%u cap=%u stored0=%u stored1=%u",
        active_book ? "BLUE" : "RED", equipped_art(0), equipped_art(1),
        (unsigned)FIELD(uint16_t, actor, ART_POINTS),
        (unsigned)FIELD(uint16_t, actor, ART_POINTS + 2),
        (unsigned)FIELD(uint16_t, actor, ART_REQUIRED),
        (unsigned)FIELD(uint16_t, actor, ART_REQUIRED + 2),
        art_charge_cap(), (unsigned)art_charge_stored[0],
        (unsigned)art_charge_stored[1]);
    /* The engine maps an art button to an action from the slots that were
     * loaded when the quest/book was active.  After switching books that
     * mapping is stale, so drop any pending selected slot as well; a fresh
     * request for the new book will be handled by lane_action. */
    FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
    swap_audio_reset();
    swap_extra_begin(actor);
    swap_veil_reset();
    return true;
}

static bool begin_swap_evade(Word actor)
{
    if (FIELD(float, actor, STAMINA) < 150.f) return false;
    enum Move start = SWAP_EVADE_F;
    enum Move direction = dash_direction(actor, ground.direction);
    uint16_t heading = FIELD(uint16_t, actor, HEADING);
    if (direction == DASH_L) start = SWAP_EVADE_L;
    else if (direction == DASH_R) start = SWAP_EVADE_R;
    else if (direction == DASH_B) start = SWAP_EVADE_B;
    if (!begin_move_at(actor, start, 0, 12, 0.f)) return false;
    ground.swap_evade_heading = heading;
    ground.swap_evade_hist_x[0] = FIELD(float, actor, POSITION_X);
    ground.swap_evade_hist_z[0] = FIELD(float, actor, POSITION_Z);
    ground.swap_evade_hist_next = 1;
    ground.swap_evade_hist_count = 1;
    ground.swap_evade_dir_x = 0.f;
    ground.swap_evade_dir_z = 0.f;
    ground.swap_evade_dir_live = false;
    stamina(actor, -150.f);
    return true;
}

static void update_swap(Word actor, enum Move move, float frame)
{
    const struct Motion *motion = &ground_motions[move];
    if (swap_menu_owns_input()) {
        finish_move(actor, 1, 0);
        return;
    }
    swap_audio_tick(actor, move, frame);
    swap_veil_tick(actor, move, frame);
    unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
    unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
    unsigned guard = guard_button();
    bool directed = stick(actor);
    enum Input input = read_input(held, pressed, guard, directed);
    /* 2.0.217: Hunter Arts must not disappear just because ZL+X/A was pressed
     * during the scroll-swap or swap-evade animation.  The input hook may
     * replay the
     * single-face press while update_swap is still busy; keep it here and
     * release it at this move's normal cancel node instead of letting the
     * one-frame edge expire. */
    if (!swap_menu_owns_input() || (held & HUNTER_ZL)) {
        unsigned art_slot = pressed_art(actor);
        if (art_slot < 2 && art_window(art_slot, frame, true)) {
            if (ground.art_slot >= 2)
                forge_log(1, "[rise-lance] swap art buffered: move=%u frame=%.1f slot=%u",
                    (unsigned)move, frame, art_slot);
            ground.art_slot = art_slot;
            ground.art_direction = input_direction(actor);
        }
        if (ground.art_slot < 2 && art_window(ground.art_slot, frame, false)) {
            art_slot = ground.art_slot;
            ground.art_slot = 2;
            uint16_t art_direction = ground.art_direction;
            /* 2.0.239/241: Spiral and Skyward use the direction recorded
             * when the art press was accepted, not a later stick position. */
            if (!art_uses_recorded_direction(equipped_art(art_slot)) && stick(actor))
                art_direction = input_direction(actor);
            if (begin_lance_art(actor, art_slot, art_direction)) {
                forge_log(1, "[rise-lance] swap art start: move=%u frame=%.1f slot=%u",
                    (unsigned)move, frame, art_slot);
                return;
            }
        }
    }

    if (move == SWAP_SPRINT) {
        if (motion_ended(actor, frame, motion->end) &&
            !begin_move_at(actor, SWAP_SHEATHED, 0, 8, 0.f))
            finish_move(actor, 1, 0);
        return;
    }
    if (move == SWAP_UPPER || move == SWAP_SPIRIT) {
        if (motion_ended(actor, frame, motion->end)) finish_move(actor, 1, 0);
        return;
    }
    if (is_swap_evade(move)) {
        /* The four Swap Evade clips share the ordinary dodge cancel timing.
         * A direction can take over after F66; later cancels are deliberately
         * left to the normal Lance state machine. */
        if (input == INPUT_SHIELD_RUN || input == INPUT_DASH) {
            remember_input(actor, input);
            forge_log(1, "[rise-lance] swap evade buffered human cart frame=%u input=%u",
                (unsigned)frame, (unsigned)input);
        }
        if ((ground.buffered == INPUT_SHIELD_RUN || ground.buffered == INPUT_DASH) &&
            frame >= 66.f) {
            enum Input queued = ground.buffered;
            uint16_t final_heading = swap_evade_final_heading(move, ground.swap_evade_heading);
            forge_log(1, "[rise-lance] swap evade follow human cart frame=%u input=%u",
                (unsigned)frame, (unsigned)queued);
            forge_log(1, "[rise-lance] swap evade facing move=%u start=%u now=%u final=%u",
                (unsigned)move, (unsigned)ground.swap_evade_heading,
                (unsigned)FIELD(uint16_t, actor, HEADING), (unsigned)final_heading);
            ground.buffered = WAIT;
            ground.direction = final_heading;
            ground.directed = true;
            face(actor, final_heading);
            if (follow_move(actor, queued)) return;
        }
        if (frame >= 66.f && directed) finish_move(actor, 2, 0);
        else if (motion_ended(actor, frame, motion->end)) {
            uint16_t final_heading = swap_evade_final_heading(move, ground.swap_evade_heading);
            uint16_t current_heading = FIELD(uint16_t, actor, HEADING);
            forge_log(1, "[rise-lance] swap evade facing move=%u start=%u now=%u final=%u",
                (unsigned)move, (unsigned)ground.swap_evade_heading,
                (unsigned)current_heading, (unsigned)final_heading);
            face(actor, final_heading);
            finish_move(actor, 1, 0);
            /* 2.0.217: the imported evade's last pose already contains the
             * quarter-turn, while finish_move can keep that clip around for
             * the engine's cross-fade.  With HEADING now corrected, blending
             * the old clip's local rotation into idle would briefly show the
             * turn twice (the reported post-swap-evade twitch).  Switch to
             * the idle clip in the same frame with no cross-fade when the
             * program facing actually changed; front/back evades keep the
             * ordinary blend. */
            if ((FIELD(uint8_t, actor, DRAWN) & 1) &&
                FIELD(uint16_t, actor, ACTION_GROUP) == 1 &&
                FIELD(uint16_t, actor, ACTION_NO) == 0) {
                unsigned idle_blend = final_heading != current_heading ?
                    0u : LANCE_TRANSITION_BLEND;
                if (play_lance_motion(actor, 1, 0.f, 1.f, idle_blend))
                    forge_log(1, "[rise-lance] swap evade idle motion: move=%u heading=%u blend=%u",
                        (unsigned)move, (unsigned)final_heading, idle_blend);
            }
        }
        return;
    }
    if (move == SWAP_SHEATHED) {
        /* The imported sheathed clip is 129 frames. B or X can take over at
         * F70; the shared movement cancel opens at the same frame. */
        if (input == INPUT_EVADE && frame >= 70.f - 20.f) {
            ground.buffered = INPUT_EVADE;
            ground.direction = input_direction(actor);
            ground.directed = directed;
        } else if (input == INPUT_MID && frame >= 70.f - 20.f) {
            ground.buffered = INPUT_MID;
            ground.direction = input_direction(actor);
            ground.directed = directed;
        }
        if (frame >= 70.f) {
            if (ground.buffered == INPUT_EVADE && begin_swap_evade(actor)) {
                ground.buffered = WAIT;
                return;
            }
            if (ground.buffered == INPUT_MID) {
                ground.buffered = WAIT;
                finish_move(actor, 1, 0);
                return;
            }
            if (directed) {
                finish_move(actor, 2, 0);
                return;
            }
        }
        if (motion_ended(actor, frame, motion->end)) finish_move(actor, 1, 0);
        return;
    }

    /* Drawn swap: the Sunbreak tables open Swap Evade at F55, ordinary
     * follow-up attacks at F60, sheathe at F70 and free movement at F76. */
    if (input == INPUT_EVADE && frame >= 55.f - 20.f) {
        ground.buffered = INPUT_EVADE;
        ground.direction = input_direction(actor);
        ground.directed = directed;
    } else if (input == INPUT_SHEATHE && frame >= 70.f - 20.f) {
        ground.buffered = INPUT_SHEATHE;
    } else if ((input == INPUT_MID || input == INPUT_HIGH || input == INPUT_SWEEP ||
                input == INPUT_TACKLE || input == INPUT_STEP || input == INPUT_COUNTER ||
                input == INPUT_SHIELD_RUN || input == INPUT_DASH) &&
               frame >= 60.f - 20.f) {
        remember_input(actor, input);
        if (input == INPUT_SHIELD_RUN)
            forge_log(1, "[rise-lance] swap buffered shield run frame=%u", (unsigned)frame);
        if (input == INPUT_DASH)
            forge_log(1, "[rise-lance] swap buffered dash frame=%u", (unsigned)frame);
    }
    if (ground.buffered == INPUT_EVADE && frame >= 55.f) {
        if (begin_swap_evade(actor)) {
            ground.buffered = WAIT;
            return;
        }
    }
    if (ground.buffered == INPUT_SHEATHE && frame >= 70.f) {
        finish_move(actor, 1, ground.directed ? 3 : 2);
        return;
    }
    if (frame >= 60.f && (ground.buffered == INPUT_MID || ground.buffered == INPUT_HIGH ||
                          ground.buffered == INPUT_SWEEP || ground.buffered == INPUT_TACKLE ||
                          ground.buffered == INPUT_STEP || ground.buffered == INPUT_COUNTER ||
                          ground.buffered == INPUT_SHIELD_RUN ||
                          ground.buffered == INPUT_DASH)) {
        if (ground.buffered == INPUT_SHIELD_RUN)
            forge_log(1, "[rise-lance] swap follow shield run frame=%u", (unsigned)frame);
        if (ground.buffered == INPUT_DASH)
            forge_log(1, "[rise-lance] swap follow dash frame=%u", (unsigned)frame);
        if (follow_move(actor, ground.buffered)) return;
    }
    if (frame >= 76.f && directed) {
        finish_move(actor, 2, 0);
        return;
    }
    if (motion_ended(actor, frame, motion->end)) finish_move(actor, directed ? 2 : 1, 0);
}

static void swap_extra_update(float dt)
{
    if (!swap_extra.active) return;
    Word actor = swap_extra.actor;
    if (!actor || actor != bound_actor || FIELD(int16_t, actor, 0x13d6) <= 0 ||
        FIELD(uint8_t, actor, 0x1054) != swap_extra.area ||
        !(ground_active(actor) && is_swap_move(ground.move))) {
        swap_extra.active = false;
        swap_extra.pending_end = false;
        return;
    }
    if (!swap_extra.pending_end) {
        swap_extra.active = false;
        return;
    }
    if (!(dt > 0.f) || dt > 0.25f) dt = 1.f / 60.f;
    swap_extra.elapsed += dt * 60.f;
    if (swap_extra.elapsed >= 39.f) {
        swap_extra.pending_end = false;
        swap_extra_play(actor, SWAP_SE_EXTRA_END);
        swap_extra.active = false;
    }
}

/* 2.0.230: three charge beats for the sweeping charge (one third, two thirds,
 * full).  Each beat gives a visible flash and an audible cue so the player can
 * count to full charge and release on the beat. */
static void sweep_charge_cue(Word actor, unsigned stage, float frame, bool menu)
{
    pending_flash_actor = actor;
    pending_flash_mode = FX_CHARGE;
    if (menu) return;
    if (stage == 3) {
        /* Full charge cue: reuse the counter-guard sound (the same
         * equipment + FX layers as ZR+A guard counter).  The Rise
         * charge clip has no native sound trigger in the preview
         * bank, so play the layered cue on the full-charge frame. */
        lance_play_rise_fx_cue(actor, 9, 1, "sweep charge full FX");
        forge_log(1, "[rise-lance] sweep charge full: frame=%.1f", frame);
        if (!lance_play_rise_cue(actor, 5, 2, "sweep charge full"))
            lance_play_guard_sound(actor);
    } else if (stage == 2) {
        lance_play_rise_fx_cue(actor, 9, 1, "sweep charge two thirds FX");
        forge_log(1, "[rise-lance] sweep charge two thirds: frame=%.1f", frame);
        if (!lance_play_rise_cue(actor, 5, 2, "sweep charge two thirds"))
            lance_play_guard_sound(actor);
    } else {
        lance_play_rise_fx_cue(actor, 9, 1, "sweep charge one third FX");
        forge_log(1, "[rise-lance] sweep charge one third: frame=%.1f", frame);
        if (!lance_play_rise_cue(actor, 5, 2, "sweep charge one third"))
            lance_play_guard_sound(actor);
    }
}

static void update_ground(Word actor)
{
    enum Move move = ground.move;
    if (ground.stamina_hold_live) hold_move_stamina(actor);
    if (ground.dash_recovery_live) halve_dash_recovery(actor);
    if (is_swap_evade(move)) update_swap_evade_direction(actor);
    if (move != SHIELD_RUN) shield_charge_steer_logged = false;
    const struct Motion *motion = &ground_motions[move];
    float frame = FIELD(float, actor, MOTION_FRAME);
    unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
    bool menu = menu_owns_input();
    unsigned pressed = menu ? 0 : FIELD(uint16_t, actor, BUTTONS_PRESSED);
    unsigned guard = guard_button();
    /* 2.0.134: the guard-chord grace hides a lone ZR+X face while waiting for
     * A (to recognize the ZR+X+A human-cart chord).  During a hop, that hid
     * the X press until after the hop ended; the replayed X then entered JUST
     * and the guard dash used JUST's free-state stick-facing rule (log 72,
     * HOP_R -> guard chord grace hop pending -> JUST -> DASH_F).  Feed the
     * pending X to this hop's own follow buffer now, at or after the hop's
     * pre-input node.  The physical X stays held for a later A chord, and the
     * native pad still does not receive the X edge before A arrives. */
    if (!menu && is_hop(move) && (held & guard) &&
        guard_chord_pending == HUNTER_X &&
        frame >= (float)motion->follow - (float)motion->buffer) {
        held |= HUNTER_X;
        pressed |= HUNTER_X;
        guard_chord_pending = 0;
        guard_chord_grace = 0;
        forge_log(1, "[rise-lance] hop guard chord fed: move=%u frame=%.1f",
            (unsigned)move, frame);
    }
    /* 2.0.144: follow small step height changes while one of the movement
     * actions is active, not only while already grounded.  Log 83 showed
     * HOP_F switching to action25/motion0x56b before any floor-hook log;
     * snapping both up and down here kept the custom motion on the stairs.
     * 2.0.149: keep only small drops (<=30u); larger downward steps are
     * left to GU's native ledge jump + aerial thrust, the behaviour log90
     * showed after shield tackle dropped off the platform. */
    if (in_carrier(actor) && is_step_move(move)) {
        float probe_target = 0.f, probe_diff = 0.f;
        float before = FIELD(float, actor, POSITION_Y);
        if (probe_step_floor(actor, &probe_target, &probe_diff)) {
            bool native_drop = probe_target < before - 30.f;
            if (!native_drop) {
                FIELD(float, actor, POSITION_Y) = probe_target;
                FIELD(float, actor, VELOCITY + 4) = 0.f;
                FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
                forge_log(1, "[rise-lance] floor probe %s %.1f units: move=%u frame=%.1f",
                    probe_target < before ? "stepped down" : "stepped up",
                    (double)probe_diff, (unsigned)move, frame);
            } else if (is_backstep_hop(move)) {
                /* 2.0.179: a backstep must not hover at physics0 while its
                 * clip plays out.  As soon as the floor probe finds the next
                 * surface more than 30u below the feet (empty air), hand the
                 * hunter to GU's ordinary terrain-drop/fall chain instead of
                 * the forward/side-hop action38 jump-thrust path. */
                forge_log(1, "[rise-lance] backstep no floor -> natural fall: move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f",
                    (unsigned)move, frame, (double)before,
                    (double)probe_target, (double)(before - probe_target));
                backstep_edge_nudge(actor, move, frame, BACKSTEP_EDGE_NUDGE_FIXED);
                clear_ground(actor);
                FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
                native_action(actor, 4, 1, 0);
                return;
            }
        } else if (is_backstep_hop(move) && !probe_floor_near(actor)) {
            /* 2.0.195: log128 showed HOP_B/HOP_LONG off a high ledge still
             * hovering through the whole clip before the engine's terrain
             * drop because the 130-unit downward probe could not find the
             * far-below floor.  No floor inside the probe window for a
             * backstep at physics0 means empty air: start the natural fall
             * immediately instead of waiting for the animation to end. */
            float floor = FIELD(float, actor, FLOOR_Y);
            float fall = FIELD(float, actor, POSITION_Y) - floor;
            forge_log(1, "[rise-lance] backstep no floor -> natural fall (empty air): move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f",
                (unsigned)move, frame, (double)FIELD(float, actor, POSITION_Y),
                (double)floor, (double)fall);
            backstep_edge_nudge(actor, move, frame, BACKSTEP_EDGE_NUDGE_FIXED);
            clear_ground(actor);
            FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
            native_action(actor, 4, 1, 0);
            return;
        } else {
            float floor = FIELD(float, actor, FLOOR_Y);
            float lift = floor - FIELD(float, actor, POSITION_Y);
            if (lift > 0.5f && lift <= 120.f) {
                FIELD(float, actor, POSITION_Y) = floor;
                FIELD(float, actor, VELOCITY + 4) = 0.f;
                FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
                forge_log(1, "[rise-lance] move stepped up %.1f units: move=%u frame=%.1f",
                    (double)lift, (unsigned)move, frame);
            } else {
                float drop = FIELD(float, actor, POSITION_Y) - floor;
                if (drop > 0.5f && drop <= 30.f) {
                    FIELD(float, actor, POSITION_Y) = floor;
                    FIELD(float, actor, VELOCITY + 4) = 0.f;
                    FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
                    forge_log(1, "[rise-lance] move stepped down %.1f units: move=%u frame=%.1f",
                        (double)drop, (unsigned)move, frame);
                }
            }
        }
    }

    /* 2.0.200: a forward hop aimed at a very high cliff did not get slowed
     * by a step and therefore never reached the step-slow cliff probe above.
     * Probe the hop's facing directly and launch the same native action38
     * down-step jump for real cliffs (drop > 120).  Backsteps keep their
     * natural-fall handling instead of the aerial jump. */
    if (ground.move == HOP_F && FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == action_for(HOP_F)) {
        float cliff_drop = 0.f, cliff_distance = 0.f;
        if (probe_cliff_ahead(actor, ground.step_direction, &cliff_drop,
                              &cliff_distance) && cliff_drop > 120.f) {
            face(actor, ground.step_direction);
            forge_log(1, "[rise-lance] high cliff ahead -> action38: move=%u dir=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f",
                (unsigned)ground.move, (unsigned)ground.step_direction,
                (double)cliff_drop, (double)cliff_distance,
                (double)frame, (double)FIELD(float, actor, POSITION_Y));
            ground.step_skip = true;
            clear_ground(actor);
            FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
            native_action(actor, 16, 38, 0);
            return;
        }
    }

    /* 2.0.229: the same high-cliff handoff for scroll-swap evades.  Their
     * clip moves along swap_evade_move_heading, not the pre-evade facing;
     * the user's log showed SWAP_EVADE_R running only the small-step probe
     * and staying on the upper ledge while the following HOP_F correctly
     * took action38.  2.0.233: the lateral clips are diagonal and curve, so
     * prefer the actual recent displacement direction over the fixed +/-90
     * degree nominal fallback. */
    if (is_swap_evade(ground.move) && FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == action_for(ground.move)) {
        float cliff_drop = 0.f, cliff_distance = 0.f;
        uint16_t nominal_direction = swap_evade_move_heading(
            ground.move, ground.swap_evade_heading);
        uint16_t cliff_direction = nominal_direction;
        if (ground.swap_evade_dir_live)
            cliff_direction = heading_from_vector(
                ground.swap_evade_dir_x, ground.swap_evade_dir_z);
        if (probe_cliff_ahead(actor, cliff_direction, &cliff_drop,
                              &cliff_distance) && cliff_drop > 120.f) {
            face(actor, cliff_direction);
            forge_log(1, "[rise-lance] swap evade cliff aim: move=%u start=%u nominal=%u actual=%u live=%u dx=%.1f dz=%.1f",
                (unsigned)ground.move, (unsigned)ground.swap_evade_heading,
                (unsigned)nominal_direction, (unsigned)cliff_direction,
                ground.swap_evade_dir_live ? 1u : 0u,
                (double)ground.swap_evade_dir_x, (double)ground.swap_evade_dir_z);
            forge_log(1, "[rise-lance] high cliff ahead -> action38: move=%u dir=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f",
                (unsigned)ground.move, (unsigned)cliff_direction,
                (double)cliff_drop, (double)cliff_distance,
                (double)frame, (double)FIELD(float, actor, POSITION_Y));
            ground.step_skip = true;
            clear_ground(actor);
            FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
            native_action(actor, 16, 38, 0);
            return;
        }
    }

    if (move == ANCHOR_THRUST && frame < ANCHOR_STRIKE_START) {
        if (!menu && stick(actor)) ground.turn_target = input_direction(actor);
        turn_toward(actor, ground.turn_target, ANCHOR_TURN_SPEED);
    }
    if ((move == MID || move == HIGH) && ground.aim_attack && frame < 16.f)
        turn_toward(actor, ground.turn_target, ANCHOR_CHAIN_TURN_SPEED);

    bool guarding = motion->guard_end == 255 || frame < motion->guard_end;
    /* 2.0.188: a mistimed precise guard (JUST) must still be a normal guard
     * for the whole guard clip.  Previously F21+ cleared GUARD_FLAG when ZR
     * was released, so a mistimed attempt had no defensive effect at all. */
    if (move == JUST) guarding = true;
    if (guarding) FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
    else FIELD(Word, actor, ACTION_FLAGS) &= ~GUARD_FLAG;
    if (move == SKY_START) {
        /* 2.0.241: the direction recorded when the Skyward art command was
         * accepted is authoritative for the whole startup.  Keep facing it
         * every frame so the native motion cannot pull the hunter back to the
         * pre-art facing, but do not re-read the stick and keep steering. */
        face(actor, ground.sky_to);
        if (!menu && stick(actor) && !ground.sky_lock_logged) {
            uint16_t target = input_direction(actor);
            if (target != ground.sky_to) {
                ground.sky_lock_logged = true;
                forge_log(1, "[rise-lance] skyward steering ignored: locked=%u stick=%u frame=%.1f",
                    (unsigned)ground.sky_to, (unsigned)target, (double)frame);
            }
        }
    }
    if (is_swap_move(move)) {
        update_swap(actor, move, frame);
        return;
    }
#ifdef LANCE_TEST
    if (move == JUST) forge_log(1, "[guard] f%u held%u active%u", (unsigned)frame,
        !!(held & guard), !!(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG));
#endif
    if (move == SKY_UP || move == SKY_DOWN) {
        const int16_t *height = move == SKY_UP ? sky_up_height : sky_down_height;
        float sample = frame < motion->end ? frame : motion->end;
        unsigned index = (unsigned)sample;
        float y = height[index];
        if (index < motion->end) y += (height[index + 1] - y) * (sample - index);
        if (move == SKY_DOWN) y += sky_up_height[F_SKY_UP];
        FIELD(float, actor, 0x44) = ground.sky_origin + y;
    }
    update_hits(actor, motion, frame);
    update_lance_attack_sound(actor, frame);
    if (move == COUNTER && !ground.blocked && (held & guard) && !menu && !(held & HUNTER_ZL)) {
        // FSM 4033 -> 4040: F20 with 20 frames of input buffering.
        if (pressed & HUNTER_B) ground.buffered = INPUT_POWER;
        if (ground.buffered == INPUT_POWER && frame >= 20.f) {
            advance_move(actor, POWER_START, 0);
            return;
        }
    }
    if (!menu || (held & HUNTER_ZL)) {
        unsigned slot = pressed_art(actor);
        if (slot < 2 && art_window(slot, frame, true)) {
            ground.art_slot = slot;
            ground.art_direction = input_direction(actor);
        }
        if (ground.art_slot < 2 && art_window(ground.art_slot, frame, false)) {
            slot = ground.art_slot;
            ground.art_slot = 2;
            uint16_t direction = ground.art_direction;
            /* 2.0.239/241: keep the Spiral/Skyward aim captured on the press. */
            if (!art_uses_recorded_direction(equipped_art(slot)) && stick(actor))
                direction = input_direction(actor);
            if (begin_lance_art(actor, slot, direction)) return;
        }
    }
    if (move == ANCHOR || move == ANCHOR_HOLD) {
        unsigned end = move == ANCHOR_HOLD ? ANCHOR_HOLD_EXIT : motion->end;
        if (frame >= end) {
            enum Move next = move == ANCHOR ? ANCHOR_HOLD : ANCHOR_MISS;
            advance_move(actor, next, 0);
        }
        return;
    }
    if (move >= SKY_START && move <= SKY_DOWN) {
        /* 2.0.193: these phases only buffer follow input (follow_window
        * returns false for execution until SKY_LAND F68).  Carry that
         * buffered input across the automatic phase transition so an early
         * press during the airborne attacks still releases on landing. */
        if (try_buffered_follow(actor, move, frame, held, pressed, guard, menu))
            return;
        if (frame >= motion->end) {
            if (move == SKY_START) ground.sky_origin = FIELD(float, actor, 0x44);
            enum Move next = move + 1;
            enum Input keep = ground.buffered;
            uint16_t keep_direction = ground.direction;
            bool keep_directed = ground.directed;
            advance_move(actor, next, next == SKY_LAND ? 1 : 0);
            if (keep != WAIT && ground_active(actor) && ground.move == next) {
                ground.buffered = keep;
                ground.direction = keep_direction;
                ground.directed = keep_directed;
            }
        }
        return;
    }
    if (move == SPIRAL) {
        /* 2.0.239: the direction recorded when the art command was accepted
         * is authoritative for the first thrust.  Do not re-read the stick
         * every frame below frame 46.  The early/late directional pulls below
         * remain separate follow-up commands and capture their own direction
         * once when they start. */
        face(actor, ground.spiral_to);
        if (!menu && stick(actor) && !ground.spiral_lock_logged) {
            uint16_t stick_direction = input_direction(actor);
            if (stick_direction != ground.spiral_to) {
                ground.spiral_lock_logged = true;
                forge_log(1, "[rise-lance] spiral steering ignored: locked=%u stick=%u frame=%.1f",
                    (unsigned)ground.spiral_to, (unsigned)stick_direction,
                    (double)frame);
            }
        }
        // FSM 4181 -> 4185 or 4190. Early and late pulls have distinct end poses.
        bool early = frame >= 80.f && frame <= 86.f;
        bool late = frame >= 100.f && frame <= 124.f;
        /* 2.0.272: holding ZL after the art command must not block the
         * follow-up direction.  menu_owns_input() also treats raw PAD_ZL as
         * menu ownership, so only a genuinely open menu stops this branch. */
        if ((early || late) && !forge_graphics_isMenuOpen() && stick(actor)) {
            uint16_t to = input_direction(actor);
            enum Move dir = dash_direction(actor, to);
            /* 2.0.271: do not accept a forward follow-up in the early window.
             * Keep holding forward and it will be accepted in the late window
             * below, so no stick release is needed and the first thrust keeps
             * its recovery.  Early left/right/back pulls stay unchanged. */
            if (!(early && dir == DASH_F)) {
                enum Move pull = late ? (dir == DASH_B ? PULL_LATE_BACK : PULL_LATE) :
                    dir == DASH_B ? PULL_BACK : dir == DASH_L ? PULL_LEFT : PULL_RIGHT;
                advance_move(actor, pull, 1);
                ground.spiral_to = to;
                ground.turn_target = FIELD(uint16_t, actor, HEADING);
                // MOT 175 starts facing backwards, 177 rotates in the opposite reference frame.
                if (pull == PULL_BACK) face(actor, to);
                return;
            }
        }
    }
    if (move >= PULL_LEFT && move <= PULL_LATE_BACK) {
        // The pelvis already carries the cardinal turn. Ease only the remaining stick angle.
        if (move != PULL_BACK) {
            int authored = move == PULL_LEFT ? 16384 : move == PULL_RIGHT ? -16384 :
                move == PULL_LATE_BACK ? 32768 : 0;
            int correction = (int16_t)(ground.spiral_to - ground.turn_target - authored);
            float t = frame < motion->end ? frame / motion->end : 1.f;
            face(actor, ground.turn_target + (int)(correction * t * t * (3.f - 2.f * t)));
        }
        if ((pressed & HUNTER_B) && frame >= motion->follow - motion->buffer) remember_input(actor, INPUT_EVADE);
        if (ground.buffered == INPUT_EVADE && frame >= motion->follow && follow_move(actor, INPUT_EVADE)) return;
        if (motion_ended(actor, frame, motion->end)) {
            uint16_t to = ground.spiral_to;
            /* 2.0.265: play only the real second lunge (raw frames 28..170),
             * not the no-hit 0..26 intro that looked like another second
             * thrust.  2.0.287: the second thrust has no startup guard. */
            if (begin_move_at(actor, SPIRAL_SECOND, 1, 12, 28.f)) face(actor, to);
            else finish_move(actor, 1, 0);
        }
        return;
    }
    if (move == JUST) {
        enum Input input = read_input(held, pressed, guard, stick(actor));
        /* 2.0.201: a whiffed precise guard (JUST, no attack blocked) may chain
         * to another whiff only in the last fifth of its clip, not from frame
         * 1.  The successful JUST_HIT window is separate.  ZR+X/A still goes
         * to guard-follow attacks. */
        unsigned whiff_end = ground_motions[JUST].end;
        unsigned whiff_open = whiff_end - whiff_end / JUST_WHIFF_REGUARD_DIVISOR;
        if (book_precise_guard[active_book] && (pressed & guard) &&
            !(held & (HUNTER_X | HUNTER_A)) && frame >= (float)whiff_open) {
            forge_log(1, "[rise-lance] whiff precise guard re-press -> JUST: frame=%.1f open=%.1f",
                frame, (float)whiff_open);
            whiff_reguard_actor = 0;
            whiff_reguard_ttl = 0.f;
            begin_guard(actor, 0);
            return;
        }
        /* 2.0.219: the old whiff window opened at F48, but the ZR-held handoff
         * to guard walk already happens at F41 (and native action 6 treats a
         * later ZR press as guard busy).  Accept an intentional fresh ZR tap
         * from the handoff frame onward; continuous ZR with no new edge still
         * takes the normal guard-walk handoff below. */
        if (book_precise_guard[active_book] && (held & guard) &&
            (pressed & guard) && !(held & (HUNTER_X | HUNTER_A)) &&
            frame >= (float)GUARD_HOLD_FRAME && frame < (float)whiff_open) {
            forge_log(1, "[rise-lance] whiff guard handoff re-press -> JUST: frame=%.1f",
                frame);
            whiff_reguard_actor = 0;
            whiff_reguard_ttl = 0.f;
            begin_guard(actor, 0);
            return;
        }
        if (input == INPUT_COUNTER) {
            advance_move(actor, COUNTER, 0);
            return;
        }
        if (frame < GUARD_EARLY_CANCEL_FRAME) {
            if (input == INPUT_STEP || input == INPUT_TACKLE || input == INPUT_DASH || input == INPUT_SHIELD_RUN) {
                remember_input(actor, input);
                follow_move(actor, input);
                return;
            }
        }
        /* 2.0.179: precise guard (JUST) accepts every recognised follow-up,
         * not only the attack/evade whitelist.  Execution still waits for
         * JUST's own follow node (F30) or the explicit early dash/tackle/
         * counter routes above; holding ZR remains guard-walk handoff at F41. */
        if (input != WAIT && input != INPUT_GUARD) {
            remember_input(actor, input);
        }
        if (ground.buffered != WAIT && frame >= (float)motion->follow) {
            enum Input next = ground.buffered;
            ground.buffered = WAIT;
            if (follow_move(actor, next)) return;
        }
        /* Guard-walk handoff waits for the precise-guard hold handoff frame
         * (GUARD_HOLD_FRAME=41).  The 30-frame JUST follow window remains for
         * attacks/evades only; no-stick handoff is also at 41. */
        if ((held & guard) && stick(actor) && frame >= (float)GUARD_HOLD_FRAME) {
            whiff_reguard_actor = actor;
            whiff_reguard_ttl = WHIFF_REGUARD_GRACE_FRAMES;
            forge_log(1, "[rise-lance] whiff precise guard -> guard walk early: frame=%.1f", frame);
            finish_move(actor, 32, 1);
            FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
            return;
        }
        if ((held & guard) && frame >= GUARD_HOLD_FRAME) {
            whiff_reguard_actor = actor;
            whiff_reguard_ttl = WHIFF_REGUARD_GRACE_FRAMES;
            finish_move(actor, 32, 1);
            // The native guard handler takes over on its next update.
            if (FIELD(uint16_t, actor, ACTION_GROUP) == 32 && FIELD(uint16_t, actor, ACTION_NO) == 1)
                FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
#ifdef LANCE_TEST
            forge_log(1, "[guard] handoff group%u action%u active%u",
                FIELD(uint16_t, actor, ACTION_GROUP), FIELD(uint16_t, actor, ACTION_NO),
                !!(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG));
#endif
        }
        else if (frame >= motion->end - 1.f) finish_move(actor, 1, 0);
        return;
    }
    if (move == CHARGE) {
        if (!(held & HUNTER_X)) ground.sweep_released = true;
        if (!ground.sweep_released && frame >= SWEEP_CHARGE_START)
            ground.sweep_charge += FIELD(float, actor, 28);
        unsigned sweep_stage = 0;
        if (ground.sweep_charge >= (float)SWEEP_TWO_THIRDS_CHARGE)
            sweep_stage = 2;
        if (ground.sweep_charge >= (float)SWEEP_FULL_CHARGE)
            sweep_stage = 3;
        if (ground.sweep_charge >= (float)SWEEP_THIRD_CHARGE && !sweep_stage)
            sweep_stage = 1;
        while (ground.sweep_charge_stage < sweep_stage) {
            ++ground.sweep_charge_stage;
            if (ground.sweep_charge_stage == 3)
                ground.charged = true;
            sweep_charge_cue(actor, ground.sweep_charge_stage, frame, menu);
        }
        if (ground.sweep_released && frame >= SWEEP_RELEASE_FRAME) {
            if (!begin_move(actor, SWEEP, ground.count, 20 + 2)) finish_move(actor, 1, 0);
        } else if (ground.sweep_charge >= SWEEP_AUTO_RELEASE) {
            advance_move(actor, SWEEP, ground.count);
        }
        return;
    }
    if (move == LEAP && ground.aim_attack && frame < LEAP_TURN_END) {
        if (!menu && stick(actor)) ground.turn_target = input_direction(actor);
        /* 2.0.198: guard dash -> Leaping Thrust may only turn 15 degrees;
         * 2.0.249 raises the shared attack lock to 20 degrees. */
        uint16_t aim = limited_direction(ground.leap_start, ground.turn_target, TURN_20_DEGREES);
        turn_toward(actor, aim, LEAP_TURN_SPEED);
    }
    if (move == COUNTER) {
        /* 4033: a successful guard counters immediately.  Releasing ZR now
         * throws the cancel thrust on that same frame, exactly like Rise's
         * "release = cancel thrust"; only a successful block or holding the
         * counter to its end releases the full counter thrust. */
        if (!menu) {
            enum Input counter_input = read_input(held, pressed, guard, stick(actor));
            if ((counter_input == INPUT_SHIELD_RUN || counter_input == INPUT_DASH) &&
                try_human_cart_chord(actor, counter_input, "counter", frame))
                return;
        }
        if (ground.blocked) {
            if (!begin_move_at(actor, COUNTER_THRUST, 1, 12, 16.f)) finish_move(actor, 1, 0);
            return;
        }
        bool released = !menu && !(held & guard);
        if (released || frame >= motion->end - 1.f) {
            bool cancel = released;
            enum Move thrust = cancel ? COUNTER_WEAK : COUNTER_THRUST;
            forge_log(1, "[rise-lance] counter release -> %s: frame=%.1f",
                cancel ? "weak/cancel" : "thrust", frame);
            if (thrust == COUNTER_THRUST) {
                if (!begin_move_at(actor, thrust, 1, 12, 16.f)) finish_move(actor, 1, 0);
            } else {
                advance_move(actor, thrust, 1);
            }
        }
        return;
    }
    bool pivot = move == POWER_LEFT || move == POWER_RIGHT;
    if (move == POWER_START || move == POWER_LOOP || pivot) {
        if (power_guard_drain_actor != actor) {
            power_guard_drain_actor = actor;
            power_guard_drain_cap = FIELD(float, actor, STAMINA);
            power_guard_drain_bucket = (unsigned)(power_guard_drain_cap / 100.f);
        }
        /* 2.0.200: the previous native SpendStamina call was being offset by
         * the guard loop's natural stamina recovery, so power guard showed no
         * continuous drain.  Enforce a decreasing cap directly; regen can
         * never lift stamina above it until power guard ends. */
        float power_step = FIELD(float, actor, 28);
        float power_stamina = FIELD(float, actor, STAMINA);
        float power_cap = power_guard_drain_cap;
        if (power_stamina < power_cap) power_cap = power_stamina;
        /* 2.0.223/2.0.225: 0.35/frame was effectively free; 1.0/frame made
         * the full 600 field last about 10 seconds.  The user confirmed that
         * was sane and 2.0.226 asks for three times this drain: 3.0 per
         * 60Hz frame, so the full field lasts about 3.3 seconds. */
        power_cap -= 3.f * power_step;
        if (power_cap < 0.f) power_cap = 0.f;
        power_guard_drain_cap = power_cap;
        FIELD(float, actor, STAMINA) = power_cap;
        unsigned power_bucket = (unsigned)(power_cap / 100.f);
        if (power_bucket != power_guard_drain_bucket) {
            power_guard_drain_bucket = power_bucket;
            forge_log(1, "[rise-lance] power guard stamina drain: frame=%.1f stamina=%.1f",
                frame, (double)power_cap);
        }
        enum Input power_input = menu ? WAIT :
            read_input(held, pressed, guard, stick(actor));
        bool power_cart = power_input == INPUT_SHIELD_RUN || power_input == INPUT_DASH;
        if (power_cart) {
            /* Power Guard can chain straight into the current book's human
             * cart: the same ZR+X+A chord as guard, read before the ordinary
             * X/A power-guard follow-ups can consume it. */
            uint16_t aim = !menu && stick(actor) ? input_direction(actor) : ground.direction;
            face(actor, aim);
            ground.direction = aim;
            ground.directed = stick(actor);
            forge_log(1, "[rise-lance] power guard human cart: move=%u frame=%.1f input=%u",
                (unsigned)move, frame, (unsigned)power_input);
            if (follow_move(actor, power_input)) return;
        }
        // 4040 opens F45 with a 19-frame pre-window. 4042 accepts immediately.
        if (!power_cart && (move != POWER_START || frame >= 26.f) &&
            (pressed & (HUNTER_X | HUNTER_A))) {
            /* Power Guard's own follow-ups are plain X/A, independent of
             * the book: pressing X throws the leaping thrust, A the counter
             * thrust.  ZR is not part of this follow-up input (it only
             * enters/maintains the stance); Shield Tackle is not a Power
             * Guard follow-up. */
            enum Input buffered = pressed & HUNTER_X ? INPUT_MID : INPUT_HIGH;
            remember_input(actor, buffered);
            forge_log(1, "[rise-lance] power guard input: book=%s tackle=%u -> buffered=%u",
                active_book ? "BLUE" : "RED",
                (unsigned)book_shield_tackle[active_book], (unsigned)buffered);
        }
        if (move == POWER_START && frame < 26.f && !power_cart &&
            (pressed & (HUNTER_X | HUNTER_A))) {
            forge_log(1, "[rise-lance] power guard input before F26 ignored: button=0x%x",
                pressed & (HUNTER_X | HUNTER_A));
        }
        if (ground.buffered != WAIT && (move != POWER_START || frame >= 45.f)) {
            enum Move next = ground.buffered == INPUT_MID ? LEAP : COUNTER_THRUST;
            forge_log(1, "[rise-lance] power guard follow: book=%s tackle=%u buffered=%u -> move=%u",
                active_book ? "BLUE" : "RED",
                (unsigned)book_shield_tackle[active_book],
                (unsigned)ground.buffered, (unsigned)next);
            face(actor, !menu && stick(actor) ? input_direction(actor) : ground.direction);
            advance_move(actor, next, 1);
        } else if (!(held & guard) || FIELD(float, actor, STAMINA) <= 0.f) {
            bool released = !(held & guard);
            if (!released)
                forge_log(1, "[rise-lance] power guard stamina exhausted -> POWER_END: stamina=%.1f",
                    (double)FIELD(float, actor, STAMINA));
            advance_move(actor, POWER_END, 0);
            if (released && ground_active(actor) && ground.move == POWER_END)
                power_end_entered = true;
        } else if (pivot) {
            /* 2.0.217: the imported POWER_LEFT/RIGHT clip exposes the
             * engine's early-ended status bit from its first frame.  Using
             * motion_ended here made the move bounce LOOP->pivot->LOOP every
             * frame and snap the facing by 45 degrees each time (the visible
             * Power Guard turn twitch).  Let the pivot clip actually run for
             * its authored length, then rotate and return to the loop. */
            if (power_pivot_actor != actor) {
                power_pivot_actor = actor;
                power_pivot_elapsed = 0.f;
            }
            power_pivot_elapsed += FIELD(float, actor, 28);
            if (frame >= (float)motion->end ||
                power_pivot_elapsed >= (float)motion->end) {
                power_pivot_actor = 0;
                power_pivot_elapsed = 0.f;
                face(actor, FIELD(uint16_t, actor, HEADING) + (move == POWER_LEFT ? 8192 : -8192));
                /* 2.0.224: Rise POWER_LEFT/RIGHT ends with Root rotated +45
                 * degrees; every other rotation matches POWER_LOOP frame 0
                 * within 0.07 degrees and all positions are identical.  We
                 * already applied the +45 degree facing, so a normal
                 * 12-frame crossfade would re-apply the old Root +45 on top
                 * of the new heading and visibly unwind it.  Switch with no
                 * blend, exactly like the swap-evade turn fix. */
                if (!begin_move_at(actor, POWER_LOOP, 0, 0, 0.f)) {
                    if (ground_active(actor)) clear_ground(actor);
                    native_action(actor, 1, 0, 0);
                }
            }
        } else if (move == POWER_LOOP && !menu && stick(actor)) {
            int delta = (int16_t)(input_direction(actor) - FIELD(uint16_t, actor, HEADING));
            if (delta > 4096 || delta < -4096) {
                power_pivot_actor = actor;
                power_pivot_elapsed = 0.f;
                advance_move(actor, delta > 0 ? POWER_LEFT : POWER_RIGHT, 0);
            }
        } else if (move == POWER_START && frame >= motion->end - 1.f) {
            enum Input queued = ground.buffered;
            uint16_t direction = ground.direction;
            bool directed = ground.directed;
            advance_move(actor, POWER_LOOP, 0);
            ground.buffered = queued;
            ground.direction = direction;
            ground.directed = directed;
        }
        return;
    }
    if (move >= MID_FROM_LEAP && move <= HIGH_FROM_SWEEP) {
        /* 2.0.179: these four thrust-bridge clips previously returned here
         * before any follow-window handling.  Let every action buffer near
         * the bridge end (pre-input 10) and cancel the automatic morph into
         * MID/HIGH instead of being ignored until then. */
        if (try_buffered_follow(actor, move, frame, held, pressed, guard, menu))
            return;
        if (frame >= motion->end) {
            /* The authored bridge ends inside the next thrust. Starting the
             * thrust at F0 repeats its windup and moves the weapon backward. */
            static const uint8_t continuation[] = {19, 14, 16, 12};
            enum Move thrust = move == MID_FROM_LEAP || move == MID_FROM_SWEEP ? MID : HIGH;
            if (!begin_move_at(actor, thrust, ground.count, 12, continuation[move - MID_FROM_LEAP]))
                finish_move(actor, 1, 0);
        }
        return;
    }
    if (move == TURN_SWEEP || move == RUN_GUARD) {
        if (motion_ended(actor, frame, motion->end)) {
            if (move == TURN_SWEEP) {
                if (!begin_move_at(actor, TURN_END, 0, 0, 60.f)) finish_move(actor, 1, 0);
            } else if (held & guard) finish_move(actor, 32, 1);
            else advance_move(actor, POKE_LOWER, 0);
        }
        return;
    }
    if (move == SHIELD_RUN) {
        if ((pressed & guard) && frame > 0.f) {
            advance_move(actor, RUN_GUARD, 0);
            return;
        }
        if (!ground.shield_run_stamina_live) {
            ground.shield_run_stamina_cap = FIELD(float, actor, STAMINA);
            ground.shield_run_stamina_bucket =
                (unsigned)(ground.shield_run_stamina_cap / 100.f);
            ground.shield_run_stamina_live = true;
        }
           /* 2.0.232: continuous Shield Charge drain, with a decreasing cap so
            * the guard loop's natural recovery cannot erase it.  Two internal
            * points per 60 Hz frame match the user's native Dash Attack/human
            * cart measurement; an external lower stamina value still wins. */
        float shield_stamina = FIELD(float, actor, STAMINA);
        float shield_cap = ground.shield_run_stamina_cap;
        if (shield_stamina < shield_cap) shield_cap = shield_stamina;
        shield_cap -= (float)SHIELD_RUN_STAMINA_PER_FRAME *
            FIELD(float, actor, 28);
        if (shield_cap < 0.f) shield_cap = 0.f;
        ground.shield_run_stamina_cap = shield_cap;
        FIELD(float, actor, STAMINA) = shield_cap;
        unsigned shield_bucket = (unsigned)(shield_cap / 100.f);
        if (shield_bucket != ground.shield_run_stamina_bucket) {
            ground.shield_run_stamina_bucket = shield_bucket;
            forge_log(1, "[rise-lance] shield charge stamina drain: frame=%.1f stamina=%.1f",
                frame, (double)shield_cap);
        }
        if (shield_cap <= 0.f) {
            forge_log(1, "[rise-lance] shield charge stamina exhausted -> SHIELD_STOP: frame=%.1f",
                frame);
            advance_move(actor, SHIELD_STOP, 0);
            return;
        }
        /* Unlike the original Dash Attack, Shield Charge can be steered
         * continuously with the left stick.  Turn at a limited rate so the
         * hunter can curve all the way around without snapping. */
        if (!menu && stick(actor)) {
            uint16_t before = FIELD(uint16_t, actor, HEADING);
            turn_toward(actor, input_direction(actor), SHIELD_CHARGE_TURN_SPEED);
            if (!shield_charge_steer_logged && FIELD(uint16_t, actor, HEADING) != before) {
                shield_charge_steer_logged = true;
                forge_log(1, "[rise-lance] shield charge steering: heading %u -> %u",
                    (unsigned)before, (unsigned)FIELD(uint16_t, actor, HEADING));
            }
        }
    }
    enum Input input = follow_input(move, menu ? 0 : held, pressed, guard, stick(actor));
    /* Shield Tackle itself cannot chain into another Shield Tackle: its
     * ZR+X follow-up is the normal X thrust.  Once that normal attack is
     * running, ZR+X can cancel into Shield Tackle again. */
    if (move == TACKLE && input == INPUT_TACKLE) input = INPUT_MID;
    if ((move == SHIELD_RUN || move == SHIELD_STOP || move == SPIRAL_SECOND) &&
        (input == INPUT_MID || input == INPUT_HIGH) && stick(actor) &&
        dash_direction(actor, input_direction(actor)) == DASH_B) input = INPUT_REVERSE;
    /* 2.0.210: X-first normally starts MID/HIGH before A arrives.  If the
     * second face completes the chord before the move's pre-input opens, do
     * not lose it: cancel straight into CHARGE like a late human-cart chord.
     * Once the pre-input is open the ordinary buffered SWEEP path applies. */
    if (!menu && input == INPUT_SWEEP && (move == MID || move == HIGH) &&
        motion->follow > motion->buffer &&
        frame < (float)(motion->follow - motion->buffer)) {
        forge_log(1, "[rise-lance] early sweep chord -> immediate CHARGE: move=%u frame=%.1f open=%u",
            (unsigned)move, (double)frame,
            (unsigned)(motion->follow - motion->buffer));
        if (follow_move(actor, INPUT_SWEEP)) return;
    }
    /* Same recovery without holding a lone ZR+face: if the second face turns
     * an already-started MID/HIGH into ZR+X+A before its pre-input opens,
     * switch to the current book's human cart immediately. */
    if (!menu && (input == INPUT_SHIELD_RUN || input == INPUT_DASH) &&
        (move == MID || move == HIGH) && (held & guard) &&
        (held & (HUNTER_X | HUNTER_A)) == (HUNTER_X | HUNTER_A) &&
        motion->follow > motion->buffer &&
        frame < (float)(motion->follow - motion->buffer)) {
        forge_log(1, "[rise-lance] early human cart chord -> immediate: move=%u frame=%.1f open=%u",
            (unsigned)move, (double)frame,
            (unsigned)(motion->follow - motion->buffer));
        if (try_human_cart_chord(actor, input, "early attack", frame)) return;
    }
    /* 2.0.212: a guard dash can already have accepted a single-face
     * follow-up (X -> Shield Bash, A -> Leaping Thrust) before the second
     * face of the human-cart chord arrives.  Once the chord is complete,
     * cancel that wrong follow-up immediately before its own pre-input
     * opens; from the pre-input onward the generic follow buffer handles
     * the chord at the follow-up's normal cancel node.  This is the same
     * late-chord policy used for MID/HIGH. */
    if (!menu && (move == BASH || move == LEAP) &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH) &&
        motion->follow > motion->buffer &&
        frame < (float)(motion->follow - motion->buffer)) {
        forge_log(1, "[rise-lance] guard dash follow-up human cart chord -> immediate: move=%u frame=%.1f open=%u input=%u",
            (unsigned)move, (double)frame,
            (unsigned)(motion->follow - motion->buffer), (unsigned)input);
        if (try_human_cart_chord(actor, input, "guard dash follow-up", frame)) return;
    }
    /* 2.0.211/213: only in the hop's visually settled tail does ZR+X become
     * the free-state forward guard dash.  Earlier hop-cancel presses still
     * run the combo follow-up in follow_move. */
    if (!menu && follow_hop_tail_guard_dash(actor, move, input, frame)) return;
#ifdef LANCE_TEST
    if (input != WAIT) forge_log(1, "[route] move%u f%u input%u accept%u",
        move, (unsigned)frame, input, follow_window(move, input, frame, true));
#endif
    /* A hop's human-cart chord uses that hop's own unified pre-input node
     * (HOP_PREINPUT_FRAME) and its own follow cancel node.  This is not the
     * guard dash -> hop transition node; that one comes from the guard dash. */
    bool hop_charge = is_hop(move) &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH);
    /* 2.0.202/203/212: when ZR+X+A is not pressed simultaneously, a late
     * face completes the chord while the preceding guard dash / guard poke /
     * shield tackle is already running.  Guard dash keeps its immediate
     * GUARD_DASH_CART_EARLY_FRAMES window; from the ordinary pre-input node
     * onward the chord is now buffered like every other follow-up and
     * released at the guard dash's own follow node. */
    bool guard_dash_charge = (move >= DASH_F && move <= DASH_B) &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH);
    bool guard_poke_cart = (move == GUARD_POKE || move == TACKLE) &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH);
    /* 2.0.136: ZR+X+A pressed early in LEAP used to be dropped before the
     * move's F40 pre-input; the held ZR then entered guard (JUST) at the end
     * instead of human cart (log 74: LEAP F26/F39 chords -> JUST).  Accept
     * the human-cart chord from F14 and release it at LEAP's own follow
     * node, without moving that follow node earlier. */
    bool leap_charge = move == LEAP &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH);
    /* 2.0.137 (log 75): guard dash (ZR+X) could be queued and used to cancel
     * LEAP, while B hop had to wait for the normal F46 pre-input and was
     * dropped when pressed earlier.  Buffer both from the same F14 node as
     * the human-cart chord; execution stays at LEAP's own follow F56. */
    bool leap_early = move == LEAP &&
        (input == INPUT_STEP || input == INPUT_EVADE);
    if (hop_charge) {
        if (follow_window(move, input, frame, true)) {
            forge_log(1, "[rise-lance] hop charge buffered: move=%u frame=%.1f input=%u follow=%u",
                (unsigned)move, frame, (unsigned)input, (unsigned)motion->follow);
            remember_input(actor, input);
        }
    } else if (leap_charge) {
        if (frame >= (float)LEAP_CHARGE_PREINPUT_FRAME) {
            forge_log(1, "[rise-lance] leap charge buffered: move=%u frame=%.1f input=%u follow=%u",
                (unsigned)move, frame, (unsigned)input, (unsigned)motion->follow);
            remember_input(actor, input);
        }
    } else if (leap_early) {
        if (frame >= (float)LEAP_CHARGE_PREINPUT_FRAME) {
            forge_log(1, "[rise-lance] leap follow buffered: move=%u frame=%.1f input=%u follow=%u",
                (unsigned)move, frame, (unsigned)input, (unsigned)motion->follow);
            remember_input(actor, input);
        }
    } else if (guard_dash_charge || guard_poke_cart) {
        if (guard_dash_charge) {
            if (frame < (float)GUARD_DASH_CART_EARLY_FRAMES) {
                if (try_human_cart_chord(actor, input, "guard dash", frame)) return;
                /* Only a failed immediate start falls back to the follow
                 * node; the normal path above always cancels now. */
                forge_log(1, "[rise-lance] guard dash charge buffered: move=%u frame=%.1f input=%u follow=%u",
                    (unsigned)move, frame, (unsigned)input, (unsigned)motion->follow);
                remember_input(actor, input);
            } else if (follow_window(move, input, frame, true)) {
                /* 2.0.212: from the guard dash's normal pre-input onward
                 * (the same F14 node used by X/A -> BASH/LEAP), accept the
                 * human-cart chord too.  It is buffered and released at the
                 * guard dash's own follow node instead of being discarded
                 * while the dash is still running. */
                forge_log(1, "[rise-lance] guard dash human cart pre-input buffered: move=%u frame=%.1f input=%u follow=%u",
                    (unsigned)move, frame, (unsigned)input, (unsigned)motion->follow);
                remember_input(actor, input);
            } else {
                forge_log(1, "[rise-lance] guard dash human cart ignored after early window: frame=%.1f limit=%u",
                    frame, (unsigned)GUARD_DASH_CART_EARLY_FRAMES);
            }
        } else {
            const char *source = move == TACKLE ? "shield tackle" : "guard poke";
            if (try_human_cart_chord(actor, input, source, frame)) return;
            remember_input(actor, input);
        }
    } else if (input == INPUT_GUARD && guard_cancel_frame(move)) {
        /* Pre-input ZR during a normal attack: hold it until this move's
         * guard-cancel frame, then enter guard (or precise guard).  Hops
         * use their own unified pre-input node, so do not remember a ZR
         * press before that node. */
        if (!is_hop(move) || follow_window(move, input, frame, true))
            remember_input(actor, input);
    } else if (follow_window(move, input, frame, true)) {
        if ((move >= DASH_F && move <= DASH_B) && input == INPUT_EVADE)
            forge_log(1, "[rise-lance] guard dash hop queued: move=%u frame=%.1f",
                (unsigned)move, frame);
        if (move == TACKLE)
            forge_log(1, "[rise-lance] tackle follow buffered: input=%u frame=%.1f",
                (unsigned)input, frame);
        if (is_hop(move) && input == INPUT_EVADE &&
            hop_follow_buffer_logged < 24) {
            ++hop_follow_buffer_logged;
            forge_log(1, "[rise-lance] hop follow buffered: move=%u frame=%.1f input=%u open=%u follow=%u",
                (unsigned)move, frame, (unsigned)input,
                (unsigned)motion->follow - (unsigned)motion->buffer,
                (unsigned)motion->follow);
        }
        remember_input(actor, input);
    } else if (is_hop(move) && input == INPUT_EVADE &&
               hop_follow_early_logged < 24) {
        ++hop_follow_early_logged;
        forge_log(1, "[rise-lance] hop follow ignored (early): move=%u frame=%.1f input=%u open=%u follow=%u",
            (unsigned)move, frame, (unsigned)input,
            (unsigned)motion->follow - (unsigned)motion->buffer,
            (unsigned)motion->follow);
    }
    /* 2.0.174: keep the same stick capture for a hop -> normal attack
     * follow-up as for a normal thrust -> thrust chain.  2.0.176: both hop
     * -> thrust and normal thrust -> thrust are limited in follow_move to
     * TURN_20_DEGREES from the current facing. */
    if ((move == ANCHOR_THRUST || move == MID || move == HIGH || is_hop(move)) &&
        !menu && stick(actor) &&
        (ground.buffered == INPUT_MID || ground.buffered == INPUT_HIGH)) {
        ground.direction = input_direction(actor);
        ground.directed = true;
    }
    if (follow_window(move, ground.buffered, frame, false)) {
        enum Input follow = ground.buffered;
        if (move == TACKLE)
            forge_log(1, "[rise-lance] tackle follow: input=%u frame=%.1f",
                (unsigned)follow, frame);
        if (follow_move(actor, follow)) {
            if (is_hop(move) && follow == INPUT_EVADE &&
                hop_follow_execute_logged < 24) {
                ++hop_follow_execute_logged;
                forge_log(1, "[rise-lance] hop follow execute: move=%u input=%u frame=%.1f next=%u",
                    (unsigned)move, (unsigned)follow, frame, (unsigned)ground.move);
            }
            if ((move >= DASH_F && move <= DASH_B) && follow == INPUT_EVADE)
                forge_log(1, "[rise-lance] guard dash hop follow: move=%u frame=%.1f",
                    (unsigned)move, frame);
            if (follow == INPUT_DASH || follow == INPUT_SHIELD_RUN) {
                if (move == LAND_THRUST || move == LAND_END)
                    forge_log(1, "[rise-lance] aerial finisher human cart follow: move=%u frame=%.1f input=%u",
                        (unsigned)move, frame, (unsigned)follow);
                else if (move == TURN_END)
                    forge_log(1, "[rise-lance] turn sweep human cart follow: move=%u frame=%.1f input=%u",
                        (unsigned)move, frame, (unsigned)follow);
            }
            return;
        }
    }
    if (move == LAND_THRUST && motion_ended(actor, frame, motion->end)) {
        if (!begin_move_at(actor, LAND_END, 1, 12, 54.f)) finish_move(actor, 1, 0);
        return;
    }
    // 4030 -> 4031 -> 4032. Never restart the guard raise after a poke.
    if (move == GUARD_POKE && motion_ended(actor, frame, motion->end)) {
        /* 2.0.134: a guard poke pressed during the poke is buffered from F8
         * but not executed until the guard-hold loop; carry it across the
         * GUARD_POKE -> POKE_HOLD transition instead of dropping it. */
        enum Input keep = ground.buffered;
        advance_move(actor, POKE_HOLD, 0);
        if (ground_active(actor) && ground.move == POKE_HOLD &&
            keep == INPUT_GUARD_POKE) {
            ground.buffered = keep;
            forge_log(1, "[rise-lance] guard poke chain carried: frame=%.1f", frame);
        }
        return;
    }
    if (move == POKE_HOLD) {
        if (ground.buffered == INPUT_GUARD_POKE) return;
        if (!menu) {
            enum Input poke_input = read_input(held, pressed, guard, stick(actor));
            if ((poke_input == INPUT_SHIELD_RUN || poke_input == INPUT_DASH) &&
                try_human_cart_chord(actor, poke_input, "guard poke hold", frame))
                return;
        }
        if (!(held & guard) && frame >= 26.f)
            begin_move(actor, POKE_LOWER, 0, 0);
        else if ((held & guard) && !menu && stick(actor) && frame >= 16.f)
            finish_move(actor, 32, 1);
        return;
    }
    unsigned guard_frame = guard_cancel_frame(move);
    unsigned walk_frame = walk_cancel_frame(move);
    if (guard_frame && frame >= guard_frame && !menu && (held & guard)) {
        if (move == TACKLE) {
            /* Holding ZR through Shield Tackle cancels to guard at F52.
             * Go straight into the native guard-hold loop: this is the same
             * state as holding ZR continuously, not a fresh guard raise. */
            guard_return_actor = 0;
            guard_return_ttl = 0;
            forge_log(1, "[rise-lance] guard cancel -> native guard hold: move=%u frame=%.1f",
                (unsigned)move, frame);
            finish_move(actor, 32, 1);
            FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
        } else {
            begin_guard_combo(actor);
        }
    } else if (walk_frame && frame >= walk_frame && !menu && !(held & guard) && stick(actor)) {
        finish_move(actor, 2, 0);
    } else if (motion_ended(actor, frame, motion->end)) {
        /* 2.0.130: a follow-up queued during a hop is released as that hop's
         * own combo follow-up at its natural end, before finishing to free
         * state.  This keeps HOP_F -> guard dash/tackle/attack in combo state
         * (relative direction) instead of letting the guard/action hook treat
         * it as a free-state stick-facing dash.  The hop is not cancelled
         * early: this runs only once the clip has ended. */
        if (is_hop(move) && ground.buffered != WAIT) {
            enum Input next = ground.buffered;
            ground.buffered = WAIT;
            forge_log(1, "[rise-lance] hop end follow: move=%u input=%u frame=%.1f",
                (unsigned)move, (unsigned)next, frame);
            if (follow_move(actor, next)) return;
        }
        if (move == SHIELD_RUN) advance_move(actor, SHIELD_STOP, 0);
        else if (((move >= DASH_F && move <= DASH_B) || move == TACKLE) && (held & guard)) {
            forge_log(1, "[rise-lance] guard dash end -> native guard hold: move=%u frame=%.1f",
                (unsigned)move, frame);
            /* Keep the return marker alive while ZR stays held so a later
             * guard request cannot turn this into a precise-guard combo. */
            guard_return_actor = actor;
            guard_return_ttl = 250;
            finish_move(actor, 32, 1);
            FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
        }
        else finish_move(actor, held & guard ? 32 : !menu && stick(actor) ? 2 : 1, 0);
    }
}

static enum Move native_request_move(unsigned action)
{
    switch (action) {
    case 0: case 1: case 0x18: case 0x1a: case 0x5f: return MID;
    case 7: case 8: case 0x13: case 0x14: case 0x1b: return HIGH;
    case 0x10: return GUARD_POKE;
    case 0x16: case 0x27: return DASH_F;
    case 0x19: case 0x1c: case 0x1d: case 0x1e: return CHARGE;
    case 2: case 0x11: case 0x15: case 0x7a: case 0x7b: case 0x7c: return COUNTER;
    default: return NONE;
    }
}

static bool sky_skips_monster_push(Word actor)
{
    if (!ground_active(actor) || !preview_actor(actor) || !in_carrier(actor))
        return false;
    enum Move move = ground.move;
    return (move == SKY_UP || move == SKY_DOWN) &&
        FIELD(uint16_t, actor, MOTION) == 0x500 + ground_motions[move].slot;
}

/* 2.0.165: record monster-body pushes seen during a forward hop.  Initially
 * this skipped the whole hop, but 2.0.167 log106 showed that this blocked
 * real steps while a monster was nearby.  Keep it as a diagnostic signal
 * only; the high-step probe decides whether the hop is a climb candidate. */
static void mark_step_monster_push(Word actor, Word monster)
{
    if (!preview_actor(actor) || !ground_active(actor) || !in_carrier(actor) ||
        !is_climb_step_move(ground.move)) return;
    if (ground.step_monster_push) return;
    ground.step_monster_push = true;
    forge_log(1, "[rise-lance] step monster push seen: move=%u monster=0x%x frame=%.1f",
        (unsigned)ground.move, (unsigned)monster,
        (double)FIELD(float, actor, MOTION_FRAME));
}

static Word lance_monster_push(Word system, Word actor, Word monster, Word unused)
{
    mark_step_monster_push(actor, monster);
    if (sky_skips_monster_push(actor)) return 0;
    return native_monster_push(system, actor, monster, unused);
}

static Word lance_monster_air_push(Word system, Word actor, Word monster, Word unused)
{
    mark_step_monster_push(actor, monster);
    if (sky_skips_monster_push(actor)) return 0;
    return native_monster_air_push(system, actor, monster, unused);
}

static Word lance_art_request(Word actor)
{
    Word requested = native_art_request(actor);
    if (requested && arts_ready && preview_actor(actor) && !(FIELD(uint8_t, actor, DRAWN) & 1) &&
        !absolute_art(equipped_art(FIELD(Word, actor, ART_SELECTION)))) {
        /* The command scanner retries a selected slot even after the button edge. */
        FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
        return 0;
    }
    return requested;
}

static bool guard_dash_active(Word actor)
{
    return ground_active(actor) && in_carrier(actor) && preview_actor(actor) &&
        ground.move >= DASH_F && ground.move <= DASH_B;
}

/* Left-stick aim for the GU charge jump chain (forward+B from the charge
 * loop).  The 2.0.44 trace shows 16:3/0x566 -> 16:42/16:62/16:48 with GU
 * slots 152/150/149 (Rise MOT 128/130/131 = MOTION 0x598/0x596/0x595), then
 * landing into the mod's LAND_THRUST.  Steer the whole chain so the automatic
 * aerial attack follows the stick.  The older 16:0x56 airborne path stays as
 * a fallback. */
static void charge_air_hit_close(Word actor)
{
    if (charge_air_hit_live && charge_air_hit_actor == actor) {
        forge_log(1, "[rise-lance] charge jump aerial dash hit end: action=%u motion=0x%x frame=%.1f landed=%u hit_id=%u target=0x%x enable=%u",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            FIELD(float, actor, MOTION_FRAME), landed(actor) ? 1u : 0u,
            (unsigned)FIELD(uint16_t, actor, HIT_ID),
            (unsigned)FIELD(Word, actor, HIT_TARGET),
            (unsigned)FIELD(uint8_t, actor, HIT_ENABLE));
        if (FIELD(uint16_t, actor, HIT_ID) == charge_air_hit_id)
            FIELD(uint8_t, actor, HIT_ENABLE) = 0;
    }
    charge_air_hit_live = false;
    charge_air_hit_actor = 0;
    charge_air_hit_id = 0;
    charge_air_rearm_timer = 0.f;
    charge_air_rearm_live = false;
}

/* 2.0.279: the native ground cart renews its row-7 hit from a timer in
 * action 3 (actor+0x2528): subtract PLAYER_MOTION_RATE(0.6)*dt and, when it
 * reaches zero, call 0x2b7240(row 7, r3=5) again and reload the timer from
 * the weapon query at 0x282870(actor, 0).  Reusing the native hit id without
 * this renewal leaves HIT_TARGET set, so a long airborne pass only lands one
 * hit.  Mirror the same cadence while action 62 is in motion 0x598. */
static float charge_air_rearm_value(Word actor)
{
    FloatQuery2 query = (FloatQuery2)(uintptr_t)(base + 0x282870);
    float value = query(actor, 0);
    if (!(value > 0.f)) value = 0.18f;
    return value;
}

static void charge_air_hit_begin(Word actor)
{
    /* 2.0.277: use the same HDP row and attack flags as GU's native ground
     * cart (action 3 calls 0x2b7240(row 7, r3=5)).  Row 8 / flags 0 was the
     * finisher's setup and did not produce a continuous active hit here. */
    call(0x2b7240, actor, 0, 7, 5);
    unsigned power = AERIAL_DASH_MV;
    FIELD(uint16_t, actor, HIT_ART) = power;
    FIELD(uint16_t, actor, HIT_MV) = power;
    FIELD(uint8_t, actor, HIT_STOP) = AERIAL_DASH_HIT_STOP;
    FIELD(float, actor, HIT_DELAY) = 0.f;
    FIELD(float, actor, HIT_TIME) = 120.f;
    FIELD(uint8_t, actor, HIT_ENABLE) = 1;
    charge_air_hit_actor = actor;
    charge_air_hit_id = FIELD(uint16_t, actor, HIT_ID);
    charge_air_hit_live = true;
    charge_air_rearm_timer = charge_air_rearm_value(actor);
    charge_air_rearm_live = true;
    if (charge_air_rearm_logged < 8) {
        ++charge_air_rearm_logged;
        forge_log(1, "[rise-lance] charge jump aerial dash rearm start: timer=%.3f rate=0.600 hit_id=%u",
            (double)charge_air_rearm_timer, (unsigned)charge_air_hit_id);
    }
    forge_log(1, "[rise-lance] charge jump aerial dash hit start: action=%u motion=0x%x frame=%.1f power=%u hit_id=%u",
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION),
        FIELD(float, actor, MOTION_FRAME), power, (unsigned)charge_air_hit_id);
}

static void charge_air_hit_refresh(Word actor)
{
    /* The native air action continues to advance its own attack work.  Keep
     * the continuous rank-4 hit enabled for as long as 0x598 is airborne;
     * 0x596 starts the stock aerial thrust and closes this hit first. */
    if (charge_air_rearm_live) {
        float dt = FIELD(float, actor, 0x1c);
        charge_air_rearm_timer -= 0.6f * dt;
        if (charge_air_rearm_timer <= 0.f) {
            call(0x2b7240, actor, 0, 7, 5);
            charge_air_rearm_timer = charge_air_rearm_value(actor);
            charge_air_hit_id = FIELD(uint16_t, actor, HIT_ID);
            if (charge_air_rearm_logged < 16) {
                ++charge_air_rearm_logged;
                forge_log(1, "[rise-lance] charge jump aerial dash rearm: frame=%.1f timer=%.3f rate=0.600 hit_id=%u",
                    FIELD(float, actor, MOTION_FRAME), (double)charge_air_rearm_timer,
                    (unsigned)charge_air_hit_id);
            }
        }
    }
    FIELD(uint16_t, actor, HIT_MV) = AERIAL_DASH_MV;
    FIELD(uint8_t, actor, HIT_STOP) = AERIAL_DASH_HIT_STOP;
    FIELD(float, actor, HIT_DELAY) = 0.f;
    FIELD(float, actor, HIT_TIME) = 120.f;
    FIELD(uint8_t, actor, HIT_ENABLE) = 1;
}

static void steer_charge_jump(Word actor)
{
    bool chain = preview_actor(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        (FIELD(uint16_t, actor, MOTION) == 0x598 ||
         FIELD(uint16_t, actor, MOTION) == 0x596 ||
         FIELD(uint16_t, actor, MOTION) == 0x595);
    if (chain) {
        unsigned motion = FIELD(uint16_t, actor, MOTION);
        if (motion == 0x596 || motion == 0x595) {
            static bool aerial_finisher_mv_logged;
            /* 2.0.276/277: native 0x596 carries HDP row 9 (MV 30).  The
             * aerial finisher must deal the same damage as the ground
             * finisher (0x570 / HDP row 8, MV 50).  Re-apply the target every
             * frame after the native action has initialized its own hit data,
             * and also after the native hit-init hook below. */
            FIELD(uint16_t, actor, HIT_MV) = AERIAL_FINISHER_MV;
            FIELD(uint16_t, actor, HIT_ART) = AERIAL_FINISHER_MV;
            if (!aerial_finisher_mv_logged) {
                aerial_finisher_mv_logged = true;
                forge_log(1, "[rise-lance] aerial finisher MV override: action=86 motion=0x%x mv=%u art=%u ground_finisher=%u",
                    (unsigned)motion,
                    (unsigned)FIELD(uint16_t, actor, HIT_MV),
                    (unsigned)FIELD(uint16_t, actor, HIT_ART),
                    (unsigned)GROUND_FINISHER_MV);
            }
        }
        Word frame_bits = FIELD(Word, actor, MOTION_FRAME);
        if (!charge_jump_chain) {
            charge_jump_chain = true;
            charge_jump_chain_heading = FIELD(uint16_t, actor, HEADING);
            charge_jump_aimed = false;
            charge_jump_attacked = false;
            charge_jump_attack_wait = 0;
            charge_jump_landing_done = false;
            charge_jump_follow = WAIT;
            charge_jump_follow_direction = 0;
            charge_jump_follow_directed = false;
            charge_attack_frame_actor = 0;
            /* 2.0.226: the first B jump from the native charge loop is
             * performed by the engine, not by charge_step's post-jump
             * branch, so that branch's marker never armed the 2.0.223 air
             * hit.  Watching the 0x598 chain itself covers both native and
             * mod-issued jumps; action38's 0x597 chain never enters here. */
            if (motion == 0x598) {
                charge_air_actor = actor;
                charge_air_ttl = 180;
            }
            forge_log(1, "[rise-lance] charge jump chain start: state=16 action=%u motion=0x%x frame=%.1f landed=%u physics=%u air=0x%x",
                (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                (unsigned)FIELD(uint16_t, actor, MOTION),
                FIELD(float, actor, MOTION_FRAME),
                landed(actor) ? 1u : 0u,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
                (unsigned)FIELD(Word, actor, AIR_STATE));
        }
        bool air_dash = motion == 0x598 &&
            FIELD(uint8_t, actor, PHYSICS_MODE) == 2 && !landed(actor) &&
            charge_air_actor == actor && charge_air_ttl;
        if (air_dash) {
            if (!charge_air_hit_live || charge_air_hit_actor != actor)
                charge_air_hit_begin(actor);
            else
                charge_air_hit_refresh(actor);
        } else {
            if (charge_air_hit_live) charge_air_hit_close(actor);
            if (motion != 0x598 && charge_air_actor == actor) {
                charge_air_actor = 0;
                charge_air_ttl = 0;
            }
        }
        unsigned held_buttons = FIELD(uint16_t, actor, BUTTONS_HELD);
        unsigned pressed_buttons = FIELD(uint16_t, actor, BUTTONS_PRESSED);
        unsigned attack = held_buttons | pressed_buttons;
        if (motion == 0x596) {
            /* Native charge_jump_sting phase: the attack is already running. */
            charge_jump_attacked = true;
            charge_jump_attack_wait = 0;
        }
        bool new_frame = !(actor == charge_attack_frame_actor &&
            motion == charge_attack_frame_motion &&
            frame_bits == charge_attack_frame_bits);
        if (new_frame) {
            charge_attack_frame_actor = actor;
            charge_attack_frame_motion = motion;
            charge_attack_frame_bits = frame_bits;
            if ((attack & (HUNTER_X | HUNTER_A)) &&
                motion == 0x598 && FIELD(uint8_t, actor, PHYSICS_MODE) == 2) {
                /* An attack input while airborne makes this an attack jump
                 * for the landing path.  Give the native 0x598->0x596
                 * transition one frame; if the press was too late for it,
                 * force the aerial thrust below. */
                charge_jump_attacked = true;
                if (!charge_jump_attack_wait) {
                    charge_jump_attack_wait = 1;
                    forge_log(1, "[rise-lance] charge jump attack input: action=%u motion=0x%x frame=%.1f physics=%u",
                        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                        motion, FIELD(float, actor, MOTION_FRAME),
                        (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE));
                }
            }
            if (charge_jump_attack_wait) {
                if (motion == 0x596) {
                    charge_jump_attack_wait = 0;
                } else if (--charge_jump_attack_wait == 0) {
                    if (!landed(actor) && FIELD(uint8_t, actor, PHYSICS_MODE) == 2) {
                        charge_jump_attacked = true;
                        forge_log(1, "[rise-lance] charge jump late attack: heading=%u action=%u motion=0x%x frame=%.1f",
                            (unsigned)FIELD(uint16_t, actor, HEADING),
                            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                            motion, FIELD(float, actor, MOTION_FRAME));
                        native_action(actor, 16, LANCE_JUMP_THRUST, 0);
                        return;
                    }
                }
            }
        }
        /* 2.0.115: open follow-up acceptance from frame 14 (same gate as
         * SHIELD_THRUST) of the aerial thrust (0x596) and keep it through
         * the landing clip (0x595).  Hitstop freezes the motion frame at the
         * impact, so waiting for LAND_THRUST's own window loses an early
         * press.  Frame 0-13 are skipped so the X/A press that started this
         * chain is not queued.  2.0.220: every input read_input can return
         * (attacks, hop/evade, guard, shield tackle, levelling step, human
         * cart, sweep, sheathe, ...) is a landing follow; there is no
         * TACKLE/STEP-only whitelist and no early clearing at touchdown. */
        if (motion == 0x595 ||
            (motion == 0x596 && FIELD(float, actor, MOTION_FRAME) >= 14.f)) {
            if (!menu_owns_input() && !(held_buttons & HUNTER_ZL)) {
                unsigned follow_held = held_buttons;
                unsigned follow_pressed = pressed_buttons;
                mask_zr_synthetic_faces(&follow_held, &follow_pressed);
                enum Input follow = read_input(follow_held, follow_pressed,
                                               guard_button(), stick(actor));
                if (follow != WAIT) {
                    if (follow != charge_jump_follow)
                        forge_log(1, "[rise-lance] charge jump follow queued: input=%u motion=0x%x frame=%.1f",
                            (unsigned)follow, motion, FIELD(float, actor, MOTION_FRAME));
                    charge_jump_follow = follow;
                    charge_jump_follow_direction = input_direction(actor);
                    charge_jump_follow_directed = stick(actor);
                }
            }
        }
        if (menu_owns_input() || (held_buttons & HUNTER_ZL)) return;
        /* Do not turn the jump/flight just by moving the stick.  Only an
         * unmodified attack input (X or A held/pressed in the air, without
         * the ZR guard modifier) aims the aerial attack once toward the left
         * stick (log135 showed held/mashed X changing the heading again every
         * frame, including after touchdown).  log144 showed ZR+X recorded as
         * a landing guard-dash follow also satisfying the old X/A aim check
         * and turning the aerial thrust in mid-air; keep guard follows out
         * of the aim decision. */
        if (charge_jump_aimed) return;
        /* 2.0.250: aim only while actually airborne.  0x595 is the landing
         * thrust and 0x570 its follow-up clip; a held/pressed X/A with the
         * stick must not turn the hunter during landing recovery. */
        if (motion == 0x595 || landed(actor)) return;
        if (held_buttons & guard_button()) return;
        if (!(attack & (HUNTER_X | HUNTER_A))) return;
        if (!stick(actor)) return;
        uint16_t previous = FIELD(uint16_t, actor, HEADING);
        uint16_t heading = input_direction(actor);
        face(actor, heading);
        charge_jump_aimed = true;
        charge_jump_chain_heading = heading;
        forge_log(1, "[rise-lance] charge jump air aim: heading %u -> %u state=%u action=%u motion=0x%x frame=%.1f physics=%u air=0x%x",
            (unsigned)previous, (unsigned)heading,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            FIELD(float, actor, MOTION_FRAME),
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            (unsigned)FIELD(Word, actor, AIR_STATE));
        return;
    }
    if (charge_air_hit_live) charge_air_hit_close(actor);
    if (charge_air_actor == actor && landed(actor)) {
        charge_air_actor = 0;
        charge_air_ttl = 0;
    }
    charge_jump_chain = false;
    charge_jump_attack_wait = 0;
    charge_jump_attacked = false;
    charge_jump_landing_done = false;
    charge_jump_follow = WAIT;
    if (charge_jump_actor != actor || !charge_jump_ttl || landed(actor)) return;
    if (FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == LANCE_JUMP_THRUST) {
        charge_jump_actor = 0;
        return;
    }
    if (menu_owns_input() || (FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL)) return;
    if (charge_jump_aimed) return;
    if (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button()) return;
    if (!stick(actor)) return;
    uint16_t previous = FIELD(uint16_t, actor, HEADING);
    uint16_t heading = input_direction(actor);
    face(actor, heading);
    charge_jump_aimed = true;
    forge_log(1, "[rise-lance] charge jump air aim: heading %u -> %u state=%u action=%u motion=0x%x frame=%.1f physics=%u air=0x%x",
        (unsigned)previous, (unsigned)heading,
        (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION),
        FIELD(float, actor, MOTION_FRAME),
        (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
        (unsigned)FIELD(Word, actor, AIR_STATE));
}

/* GU's charge finisher (16:6, MOTION 0x570 = Rise MOT 121 / slot 112) is the
 * jump-and-thrust the player sees.  The log evidence shows it stays grounded
 * in physics (landed() is true), so the airborne 16:0x56 path above never
 * runs for it.  A direct dash finisher inherits the dash's current facing
 * and is not re-aimed with the stick - neither when X/A starts it nor while
 * the clip plays (Rise's direct dash finisher goes straight). */
static void steer_charge_thrust(Word actor)
{
    if (!preview_actor(actor) || FIELD(uint16_t, actor, ACTION_GROUP) != 16 ||
        FIELD(uint16_t, actor, MOTION) != 0x570) {
        charge_thrust_steering = false;
        return;
    }
    if (!charge_thrust_steering) {
        charge_thrust_steering = true;
        forge_log(1, "[rise-lance] charge thrust start: action=%u motion=0x570 frame=%.1f landed=%u physics=%u air=0x%x",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            FIELD(float, actor, MOTION_FRAME),
            landed(actor) ? 1u : 0u,
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            (unsigned)FIELD(Word, actor, AIR_STATE));
    }
}

static bool is_windproof_tremorproof_art(enum Move move);

/* Low-noise action trace for the charge/guard investigation.  It prints only
 * when (state, action, motion) changes while gravity/guard (32) or weapon
 * (16) states are involved, so each real transition is visible exactly once. */
static void trace_lance_state(Word actor)
{
    if (!preview_actor(actor)) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (actor == trace_actor && group == trace_group &&
        action == trace_action && motion == trace_motion) return;
    /* 2.0.266 diagnostics: while an art is active (or immediately after a
     * reaction from it), keep tracing group 0x40 and the following transition
     * so a fire/tail-step interruption shows the exact reaction and outcome. */
    bool interesting = group == 16 || group == 32 || trace_group == 0x40 ||
        trace_group == 16 || trace_group == 32 ||
        (ground_active(actor) && is_windproof_tremorproof_art(ground.move));
    trace_actor = actor;
    trace_group = group;
    trace_action = action;
    trace_motion = motion;
    if (!interesting) return;
    forge_log(1, "[rise-lance] trace: state=%u action=%u motion=0x%x frame=%.1f landed=%u physics=%u air=0x%x held=0x%x pressed=0x%x stick=%u",
        group, action, motion, FIELD(float, actor, MOTION_FRAME),
        landed(actor) ? 1u : 0u,
        (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
        (unsigned)FIELD(Word, actor, AIR_STATE),
        (unsigned)FIELD(uint16_t, actor, BUTTONS_HELD),
        (unsigned)FIELD(uint16_t, actor, BUTTONS_PRESSED),
        stick(actor) ? 1u : 0u);
}

static bool try_dash_air_thrust(Word actor)
{
    if (dash_air_actor != actor || !preview_actor(actor) ||
        FIELD(uint8_t, actor, PHYSICS_MODE) != 2 || !(FIELD(uint8_t, actor, DRAWN) & 1) ||
        !(FIELD(uint16_t, actor, BUTTONS_PRESSED) & (HUNTER_X | HUNTER_A)) ||
        (FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL) || menu_owns_input()) return false;

    dash_air_actor = 0;
    if (ground_active(actor)) clear_ground(actor);
    if (stick(actor))
        face(actor, input_direction(actor));
    forge_log(1, "[rise-lance] guard dash jump thrust aim: heading=%u",
        (unsigned)FIELD(uint16_t, actor, HEADING));
    native_action(actor, 16, LANCE_JUMP_THRUST, 0);
    return true;
}

// GU owns the charge hit events. Take over follow-ups only on the grounded
// finishing thrust (GU 112 / Rise 121), before GU starts its own bridge.
// The finisher continues into action 6 / motion 0x501 and state 1 / action 56
// / motion 0x501 as its recovery; keep the finisher context across those so
// the recovery can be cancelled the same way as the main thrust.
static Word finisher_watch_actor;
static uint8_t finisher_watch_ttl;
/* Every attack follow-up shares one acceptance set.  The finisher and the
 * draw attack differ only in the frame at which their animation has landed
 * enough to release the queued move. */
static bool follow_attack_input(enum Input input)
{
    switch (input) {
    case INPUT_HIGH: case INPUT_MID: case INPUT_COUNTER: case INPUT_STEP:
    case INPUT_TACKLE: case INPUT_GUARD_POKE: case INPUT_EVADE: case INPUT_SWEEP:
    case INPUT_DASH: case INPUT_SHIELD_RUN:
        return true;
    default:
        return false;
    }
}

/* 2.0.267: the native charge finisher (16:6 / motion0x570) and its recovery
 * (action6 or state1 action56 / motion0x501) use this custom input queue.
 * A ZR press there must still enter the active book's guard (JUST for the
 * precise-guard book); INPUT_GUARD was missing from follow_attack_input, so
 * the press was silently dropped until the recovery had fully ended. */
static bool charge_finish_follow_input(enum Input input)
{
    return follow_attack_input(input) || input == INPUT_GUARD;
}

/* 2.0.268: the recovery of the charge finisher also needs to accept Hunter
 * Arts.  Other recovery inputs go through charge_finish_follow_input above,
 * and scroll swap is already handled by try_begin_scroll_swap.  Native art
 * requests may not be emitted during the finisher recovery, so start the
 * currently equipped art directly from a held ZL chord once the follow window
 * is open.  A pending scroll-swap chord keeps priority.  This path is only
 * called from charge_finish_main / charge_finish_recovery. */
static bool charge_finish_art(Word actor, bool recovery)
{
    if (menu_owns_input() || book_switch_pending) return false;
    if (!(FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL)) return false;
    unsigned slot = pressed_art(actor);
    if (slot >= 2) return false;
    unsigned id = equipped_art(slot);
    unsigned state = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    float frame = FIELD(float, actor, MOTION_FRAME);
    if (!begin_lance_art(actor, slot, input_direction(actor))) {
        forge_log(1, "[rise-lance] charge finish art not started: phase=%s state=%u action=%u motion=0x%x frame=%.1f slot=%u id=%u",
            recovery ? "recovery" : "main", state, action, motion, frame,
            slot, id);
        return false;
    }
    forge_log(1, "[rise-lance] charge finish art start: phase=%s state=%u action=%u motion=0x%x frame=%.1f slot=%u id=%u",
        recovery ? "recovery" : "main", state, action, motion, frame, slot, id);
    return true;
}

static bool charge_finish_main(Word actor)
{
    return landed(actor) && FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 6 && FIELD(uint16_t, actor, MOTION) == 0x570;
}

static bool charge_finish_recovery(Word actor)
{
    if (!landed(actor)) return false;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (group == 16 && action == 6 && motion == 0x501) return true;
    return finisher_watch_actor == actor && finisher_watch_ttl &&
        group == 1 && action == 56 && motion == 0x501;
}

static bool charge_finish(Word actor)
{
    return charge_finish_main(actor) || charge_finish_recovery(actor);
}

static bool charge_step(Word actor);

/* 2.0.227: Skyward Thrust and Spiral Thrust are wind-pressure and tremor
 * proof for their whole custom move, including Spiral's directional pulls
 * and Skyward's landing recovery.  Only the full arts get this, not ordinary
 * lance attacks. */
static bool is_windproof_tremorproof_art(enum Move move)
{
    if (move >= SKY_START && move <= SKY_LAND) return true;
    if (move == SPIRAL || move == SPIRAL_SECOND || move == SPIRAL_FINISH)
        return true;
    if (move >= PULL_LEFT && move <= PULL_LATE_BACK) return true;
    return false;
}

/* 2.0.263: Group 0x40 reactions handled only while the two arts are active:
 *   0x02/0x03  wind-pressure hold (0x4ba6ac), confirmed in old logs;
 *   0x10/0x11/0x12 wind-pressure blowback/follow-up (0x4bc638/0x4bc80c);
 *   0x13/0x14  tremor-style reaction (0x4bde24 variants 2/3, motion 0x409,
 *              calls the skill-7 resistance helper 0x4f42d0).
 *   0x15/0x16   the stationary grounded flinch and the more severe sit-down
 *              reaction (handler 0x4bcbac).  The handler clears movement,
 *              sets physics mode 0, plays common motion 0x1a, and holds it
 *              for 80 frames (0x15) or 160 frames (0x16).  It never sets a
 *              launch velocity.  Only these grounded forms are refused.
 *
 * All launch reactions are deliberately left allowed, whether they start
 * on the ground or in the air:
 *   0x04/0x05   handler 0x4ba82c front/back launch (sets physics mode 2;
 *              air branch uses motion 0x10e/0x114, ground recovery uses
 *              0x106/0x109).  2.0.261 log: Rathalos charge requested
 *              0x40:0x04 while Skyward was descending; 2.0.260 log:
 *              an unblocked launch requested 0x40:0x24 and set physics 2.
 *   0x19/0x24   the travelling/rolling launch variants of the same handler.
 *   0x08/0x8b   heavy launch variants: horizontal velocity -20 and vertical
 *              velocity +70 (global float 0x428c0000).
 *   0x06/0x07   the other handler's up/down blow-away family (0x4bb164).
 *   0x51       the large blow-away (handler variant 6, logical motion ID
 *              0x3fb -> physical co_1 slot 0x13, launch speed about 50);
 *   0x21/0x22  launched/falling reactions;
 *   roar, stun and mash-out holds.
 * Thus this is anti-grounded-flinch/anti-sit-down, not blanket
 * invulnerability and never anti-launch. */
static bool is_wind_or_tremor_reaction(unsigned group, unsigned action)
{
    if (group != 0x40u) return false;
    switch (action) {
    case 0x02: case 0x03:
    case 0x10: case 0x11: case 0x12:
    case 0x13: case 0x14:
        return true;
    default:
        return false;
    }
}

static bool is_grounded_flinch_or_sitdown_reaction(unsigned group, unsigned action)
{
    if (group != 0x40u) return false;
    switch (action) {
    case 0x15: case 0x16:
        return true;
    default:
        return false;
    }
}

/* Launch reactions are never refused by the art protection.  They are
 * listed here only so the log clearly distinguishes an allowed launch from
 * any other group-0x40 reaction.  Whether the hit was received on the
 * ground or in the air does not matter: the original handler itself starts
 * the launch physics and trajectory. */
static bool is_launch_reaction(unsigned group, unsigned action)
{
    if (group != 0x40u) return false;
    switch (action) {
    case 0x04: case 0x05:
    case 0x06: case 0x07:
    case 0x08: case 0x8b:
    case 0x19: case 0x24:
    case 0x51:
        return true;
    default:
        return false;
    }
}

/* 2.0.248: Guild-style guard advance already has a native answer for a real
 * step: the game's own group16 action 0x16/0x27 (guard advance) runs from the
 * native w03 motion bank and lets the native terrain/climb chain take the
 * hunter up.  Our imported DASH_F/TACKLE used to replace that request and
 * then hand off to a manually requested group1/137/138 climb.  When a real
 * 50..260 step is already ahead in the dash direction, leave the engine's
 * guard-advance request alone instead.  Keep GUARD_FLAG alive through the
 * native guard advance and any following 0x04:0x11 / group1 137/138 climb so
 * the imported step replacement cannot drop defense while the native action
 * owns the hunter. */
static Word native_guard_step_actor;
static uint16_t native_guard_step_ttl;
static bool native_guard_step_flag_owned;
static uint16_t native_guard_step_logged_group = 0xffff;
static uint16_t native_guard_step_logged_action = 0xffff;
static uint16_t native_guard_step_logged_motion = 0xffff;
/* 2.0.251: keep the step context alive briefly after the native chain leaves
 * the allowed action list.  The engine keeps issuing the pre-step guard-dash
 * request and can queue a HIGH follow-up on the guard-lowering frame; neither
 * should start an attack without a fresh physical press. */
static Word native_guard_step_grace_actor;
static uint8_t native_guard_step_grace;
/* 2.0.254: after a native guard-advance step-up, keep the original move type
 * so its flat-ground follow window can be reproduced:
 *   shield dash  : X -> BASH (native follow already works), A -> LEAP;
 *   shield tackle: X/A -> normal MID/HIGH thrust (no second tackle). */
static Word native_guard_step_follow_actor;
static enum Move native_guard_step_follow_kind;
static uint16_t native_guard_step_follow_ttl;
static enum Input native_guard_step_follow_buffered;
static uint16_t native_guard_step_follow_buffer_ttl;
static uint16_t native_guard_step_follow_direction;
static bool native_guard_step_follow_directed;

static bool native_guard_step_allowed(Word actor)
{
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    return (group == 16 && (action == 22 || action == 39)) ||
        (group == 1 && (action == 134 || action == 137 || action == 138)) ||
        (group == 4 && action == 17);
}

static void native_guard_step_arm(Word actor, unsigned request_action,
                                  uint16_t direction, float height,
                                  float distance, enum Move follow_kind)
{
    if (!actor) return;
    native_guard_step_actor = actor;
    native_guard_step_ttl = 300;
    native_guard_step_grace_actor = 0;
    native_guard_step_grace = 0;
    native_guard_step_follow_actor = actor;
    native_guard_step_follow_kind = follow_kind;
    native_guard_step_follow_ttl = 600;
    native_guard_step_follow_buffered = WAIT;
    native_guard_step_follow_buffer_ttl = 0;
    native_guard_step_follow_direction = 0;
    native_guard_step_follow_directed = false;
    native_guard_step_flag_owned = false;
    native_guard_step_logged_group = 0xffff;
    native_guard_step_logged_action = 0xffff;
    native_guard_step_logged_motion = 0xffff;
    forge_log(1, "[rise-lance] native guard advance step handoff: request=%u dir=%u height=%.1f dist=%.1f",
        request_action, direction, (double)height, (double)distance);
}

static void native_guard_step_prepare(Word actor, uint16_t direction,
                                      float height, float distance,
                                      unsigned request_action,
                                      enum Move follow_kind)
{
    guard_chord_pending = 0;
    guard_chord_grace = 0;
    guard_queue_actor = 0;
    guard_queue_input = WAIT;
    charge_chord_actor = 0;
    charge_chord_ttl = 0;
    guard_return_actor = 0;
    guard_return_ttl = 0;
    face(actor, direction);
    native_guard_step_arm(actor, request_action, direction, height, distance,
                          follow_kind);
}

static void native_guard_step_cancel(void);

/* 2.0.250: shared preflight for a guard dash/tackle that is about to start
 * from a queued follow-up instead of a fresh engine request. */
static bool native_guard_step_begin(Word actor, uint16_t direction,
                                    unsigned request_action, Word param,
                                    enum Move follow_kind)
{
    if (!preview_actor(actor) || menu_owns_input() || !landed(actor))
        return false;
    float height = 0.f, distance = 0.f;
    if (!probe_high_step_ahead_limit(actor, direction, 640.f,
                                     &height, &distance))
        return false;
    if (ground_active(actor)) clear_ground(actor);
    native_guard_step_prepare(actor, direction, height, distance,
                              request_action, follow_kind);
    native_action(actor, 16, request_action, param);
    if (FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == request_action)
        return true;
    native_guard_step_cancel();
    forge_log(1, "[rise-lance] native guard advance step start failed: request=%u state=%u/%u",
        request_action, (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
        (unsigned)FIELD(uint16_t, actor, ACTION_NO));
    return false;
}

static void native_guard_step_follow_clear(void)
{
    native_guard_step_follow_actor = 0;
    native_guard_step_follow_kind = NONE;
    native_guard_step_follow_ttl = 0;
    native_guard_step_follow_buffered = WAIT;
    native_guard_step_follow_buffer_ttl = 0;
    native_guard_step_follow_direction = 0;
    native_guard_step_follow_directed = false;
}

/* 2.0.255: group 2 action 0 is the normal walking handler, not a pure idle
 * state.  Keep the post-step follow window only while the hunter is really
 * stationary; the moment walking input or real horizontal motion resumes,
 * drop it so a later ZR+X shield dash cannot be read as a follow-up attack.
 * group 1 action 0 is also allowed, with the same walking test. */
static bool native_guard_step_ground_idle(Word actor, unsigned group,
                                          unsigned action)
{
    if ((group != 1 && group != 2) || action != 0)
        return false;
    if (stick(actor))
        return false;
    float vx = FIELD(float, actor, VELOCITY);
    float vz = FIELD(float, actor, VELOCITY + 8);
    return vx * vx + vz * vz < 4.f;
}

static void native_guard_step_cancel(void)
{
    if (native_guard_step_flag_owned && native_guard_step_actor) {
        unsigned group = FIELD(uint16_t, native_guard_step_actor, ACTION_GROUP);
        if (group != 32 &&
            (FIELD(Word, native_guard_step_actor, ACTION_FLAGS) & GUARD_FLAG))
            FIELD(Word, native_guard_step_actor, ACTION_FLAGS) &= ~GUARD_FLAG;
    }
    native_guard_step_flag_owned = false;
    native_guard_step_actor = 0;
    native_guard_step_ttl = 0;
    native_guard_step_follow_clear();
}

static void native_guard_step_maintain(Word actor)
{
    if (native_guard_step_grace && --native_guard_step_grace == 0)
        native_guard_step_grace_actor = 0;
    /* 2.0.256: an attack buffered during the step chain must survive the
     * whole 16:22 -> 1:134 -> 16:39 traversal.  Do not age it while the
     * native guard-advance chain still owns this actor; after the chain ends
     * the usual 30-frame grace still applies. */
    bool follow_chain_active = native_guard_step_follow_actor &&
        native_guard_step_actor == native_guard_step_follow_actor &&
        native_guard_step_ttl;
    if (native_guard_step_follow_buffer_ttl &&
        !follow_chain_active &&
        --native_guard_step_follow_buffer_ttl == 0)
        native_guard_step_follow_buffered = WAIT;
    if (native_guard_step_follow_ttl &&
        --native_guard_step_follow_ttl == 0)
        native_guard_step_follow_clear();
    if (native_guard_step_follow_ttl && native_guard_step_follow_actor) {
        Word follow_actor = native_guard_step_follow_actor;
        if (!follow_chain_active) {
            unsigned follow_group =
                FIELD(uint16_t, follow_actor, ACTION_GROUP);
            unsigned follow_action =
                FIELD(uint16_t, follow_actor, ACTION_NO);
            bool expected =
                (follow_group == 16 &&
                 (follow_action == 22 || follow_action == 39)) ||
                (follow_group == 4 && follow_action == 17) ||
                (follow_group == 1 &&
                 (follow_action == 134 || follow_action == 137 ||
                  follow_action == 138)) ||
                native_guard_step_ground_idle(follow_actor, follow_group,
                                              follow_action) ||
                (follow_group == 32 && follow_action <= 2);
            if (!expected)
                native_guard_step_follow_clear();
        }
    }
    if (!native_guard_step_actor) return;
    if (native_guard_step_ttl && --native_guard_step_ttl == 0) {
        Word armed = native_guard_step_actor;
        if (native_guard_step_flag_owned &&
            FIELD(uint16_t, armed, ACTION_GROUP) != 32 &&
            (FIELD(Word, armed, ACTION_FLAGS) & GUARD_FLAG))
            FIELD(Word, armed, ACTION_FLAGS) &= ~GUARD_FLAG;
        native_guard_step_flag_owned = false;
        native_guard_step_actor = 0;
        return;
    }
    if (native_guard_step_actor != actor) return;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (!native_guard_step_allowed(actor)) {
        native_guard_step_grace_actor = actor;
        native_guard_step_grace = 24;
        if (native_guard_step_follow_actor == actor)
            native_guard_step_follow_ttl = 90;
        if (native_guard_step_flag_owned && group != 32 &&
            (FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))
            FIELD(Word, actor, ACTION_FLAGS) &= ~GUARD_FLAG;
        native_guard_step_flag_owned = false;
        native_guard_step_actor = 0;
        native_guard_step_ttl = 0;
        return;
    }
    if (!(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))
        FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
    native_guard_step_flag_owned = true;
    if (native_guard_step_logged_group != group ||
        native_guard_step_logged_action != action ||
        native_guard_step_logged_motion != motion) {
        native_guard_step_logged_group = (uint16_t)group;
        native_guard_step_logged_action = (uint16_t)action;
        native_guard_step_logged_motion = (uint16_t)motion;
        forge_log(1, "[rise-lance] native guard step guard active: state=%u/%u motion=0x%x frame=%.1f flags=0x%x",
            group, action, motion, (double)FIELD(float, actor, MOTION_FRAME),
            (unsigned)FIELD(Word, actor, ACTION_FLAGS));
    }
}

static bool native_guard_step_recent(Word actor)
{
    return actor &&
        (native_guard_step_actor == actor ||
         (native_guard_step_grace_actor == actor && native_guard_step_grace));
}

/* Physical action presses that may legitimately start a follow-up while a
 * step chain is active or in grace.  Synthetic X/A/ZR edges do not count. */
static bool native_guard_step_fresh_follow_press(void)
{
    return (raw_input_pressed & (HUNTER_X | HUNTER_A | HUNTER_B | HUNTER_Y |
                                 HUNTER_R | HUNTER_ZR | HUNTER_WEAPON_R |
                                 HUNTER_SPECIAL)) != 0;
}

static bool native_guard_step_fresh_dash_press(void)
{
    return (raw_input_pressed & (HUNTER_X | HUNTER_A | HUNTER_R | HUNTER_ZR |
                                 HUNTER_WEAPON_R | HUNTER_SPECIAL)) != 0;
}

/* 2.0.254/2.0.256/2.0.257: reproduce the flat shield-dash / shield-tackle follow
 * windows after a native guard-advance step-up.  The native chain is
 * 16:22 -> 1:134 (or 1:137/138/4:17) -> 16:39 -> guard/idle.  Starting with
 * 2.0.256, a fresh physical press is buffered during the ENTIRE chain,
 * including 16:22 and the climb, and survives until 16:39's 0x575 follow
 * node (or the chain ends).  2.0.257 buffers EVERY input the flat move
 * accepts using the physical-pad read_input table and dispatches through
 * the same follow_move() as flat ground: attacks, hops, guard, guard
 * dash/tackle re-entry, counter, human cart, sheathe, and all other
 * book-specific routes stay identical for both DASH_F and TACKLE. */
static bool native_guard_step_follow_update(Word actor)
{
    if (!actor || native_guard_step_follow_actor != actor ||
        !native_guard_step_follow_ttl)
        return false;
    enum Move kind = native_guard_step_follow_kind;
    if (kind != DASH_F && kind != TACKLE)
        return false;
    if (!preview_actor(actor) || menu_owns_input() ||
        !(FIELD(uint8_t, actor, DRAWN) & 1))
        return false;
    unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    float frame = FIELD(float, actor, MOTION_FRAME);
    bool chain_active = native_guard_step_actor == actor &&
        native_guard_step_ttl;
    bool native_final = group == 16 && action == 39;
    bool chain_ended = !chain_active &&
        ((group == 32 && action <= 2) ||
         native_guard_step_ground_idle(actor, group, action));
    /* 2.0.256: accept attack input throughout the original guard-advance
     * chain (16:22, 1:134/137/138, 4:17, 16:39), not only at its stopping
     * animation.  The buffered input is held until 16:39 0x575 or the end of
     * the chain, so the player does not have to wait for 收招. */
    bool chain_step = chain_active && native_guard_step_allowed(actor);
    if (!chain_step && !chain_ended)
        return false;

    /* Physical pad edges only: the engine can synthesize/replay pressed bits
     * during the climb, but never invents a physical edge here.  Feeding the
     * physical held/pressed through read_input yields exactly the flat
     * move's input table (ZR+X book route, X+A chord, B hop, guard, counter,
     * human cart, sheathe, ...). */
    enum Input input = read_input(raw_input_held, raw_input_pressed,
                                  guard_button(), stick(actor));
    if (input != WAIT) {
        native_guard_step_follow_buffered = input;
        native_guard_step_follow_direction =
            stick(actor) ? input_direction(actor) :
            FIELD(uint16_t, actor, HEADING);
        native_guard_step_follow_directed = stick(actor);
        native_guard_step_follow_buffer_ttl = 30;
        forge_log(1, "[rise-lance] native guard step follow queued: kind=%u input=%u current=%u/%u motion=0x%x frame=%.1f raw_pressed=0x%x",
            (unsigned)kind, (unsigned)input, group, action, motion,
            (double)frame, raw_input_pressed);
    }
    /* Capture is allowed during the airborne climb part of 1:134; execution
     * waits until the hunter is grounded again. */
    if (!landed(actor))
        return false;
    if (native_guard_step_follow_buffered == WAIT)
        return false;

    bool ready = chain_ended || (native_final && motion == 0x575);
    if (!ready)
        return false;
    input = native_guard_step_follow_buffered;
    uint16_t direction = native_guard_step_follow_direction;
    bool directed = native_guard_step_follow_directed;
    native_guard_step_follow_clear();
    /* The flat TACKLE route converts ZR+X to MID before follow_move. */
    if (kind == TACKLE && input == INPUT_TACKLE)
        input = INPUT_MID;
    if (kind == DASH_F && input == INPUT_HIGH) {
        forge_log(1, "[rise-lance] native guard step follow: kind=dash input=high move=leap current=%u/%u motion=0x%x frame=%.1f",
            group, action, motion, (double)frame);
    } else if (kind == DASH_F && input == INPUT_MID) {
        forge_log(1, "[rise-lance] native guard step follow: kind=dash input=mid move=bash current=%u/%u motion=0x%x frame=%.1f",
            group, action, motion, (double)frame);
    } else if (kind == TACKLE && (input == INPUT_MID || input == INPUT_HIGH)) {
        enum Move target = input == INPUT_MID ? MID : HIGH;
        forge_log(1, "[rise-lance] native guard step follow: kind=tackle input=%u move=%u current=%u/%u motion=0x%x frame=%.1f",
            (unsigned)input, (unsigned)target, group, action, motion,
            (double)frame);
    } else {
        forge_log(1, "[rise-lance] native guard step follow: kind=%u input=%u move=follow current=%u/%u motion=0x%x frame=%.1f",
            (unsigned)kind, (unsigned)input, group, action, motion,
            (double)frame);
    }
    /* Dispatch through the exact flat-ground follow table.  ground.actor is
     * left 0 so begin_move_at does not treat this as an active imported dash
     * (and therefore does not try to refund a dash stamina cost that was
     * never charged); move/direction/count reconstruct the flat context. */
    ground.actor = 0;
    ground.move = kind;
    ground.count = 0;
    ground.buffered = input;
    ground.direction = direction;
    ground.directed = directed;
    bool handled = follow_move(actor, input);
    /* Native-route follow-ups (guard, sheathe, a fresh guard advance, native
     * Dash) return true without starting a custom ground move.  Do not leave
     * our temporary ground.move behind in that case. */
    if (!ground_active(actor)) {
        ground.actor = 0;
        ground.move = NONE;
        ground.buffered = WAIT;
    }
    return handled;
}

static Word lance_action(Word actor, Word group, Word action, Word param)
{
    steer_charge_thrust(actor);
    steer_charge_jump(actor);
    trace_lance_state(actor);
    if (native_guard_step_follow_update(actor)) return 0;
    static unsigned guard_reaction_probe_count;
    if (preview_actor(actor) && group == 0x40u && guard_reaction_probe_count < 80) {
        ++guard_reaction_probe_count;
        forge_log(1, "[rise-lance] guard reaction probe: req_action=0x%x param=0x%x state=%u action=%u motion=0x%x flags=0x%x n3217=0x%x src20=0x%x src24=0x%x src28=0x%x src2c=0x%x src30=0x%x src34=0x%x src38=0x%x",
            (unsigned)action, (unsigned)param,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            (unsigned)FIELD(Word, actor, ACTION_FLAGS),
            (unsigned)FIELD(uint8_t, actor, 0x3217),
            (unsigned)FIELD(Word, actor, 0x3220),
            (unsigned)FIELD(Word, actor, 0x3224),
            (unsigned)FIELD(Word, actor, 0x3228),
            (unsigned)FIELD(Word, actor, 0x322c),
            (unsigned)FIELD(Word, actor, 0x3230),
            (unsigned)FIELD(Word, actor, 0x3234),
            (unsigned)FIELD(Word, actor, 0x3238));
    }
    if (preview_actor(actor) && group == 16 && action == 38)
        arm_cliff_jump_guard(actor, "native action38 request");
    /* 2.0.234: diagnostic only.  The authoritative fix is in arts.inc:
     * sync_art_slots writes the raw equipment slots (record+4) to the current
     * book, and update_art_charge reconciles them every frame if the game
     * overwrites them (for example after cart/respawn).  The engine should
     * therefore never start an absolute art outside the current book.  Do not
     * redirect or block here: if this line ever appears in a log, the sync
     * itself needs investigation.  (ukemi-c's ZL+B Absolute Evasion can still
     * appear in a book without absolutes; it is a deliberate forced escape.) */
    if (preview_actor(actor) && arts_ready && group == 0x4000u &&
        absolute_art(action)) {
        unsigned wanted0 = equipped_art(0), wanted1 = equipped_art(1);
        if (action != wanted0 && action != wanted1) {
            unsigned selected_slot = FIELD(Word, actor, ART_SELECTION);
            Word record = FIELD(Word, actor, EQUIP_RECORD);
            unsigned raw0 = record ? FIELD(uint16_t, record + 4, 0) : 0;
            unsigned raw1 = record ? FIELD(uint16_t, record + 4, 2) : 0;
            forge_log(1, "[rise-lance] native absolute art outside current book: action=%u param=0x%x book=%s slot0=%u slot1=%u raw0=%u raw1=%u selection=%u",
                (unsigned)action, (unsigned)param, active_book ? "BLUE" : "RED",
                wanted0, wanted1, raw0, raw1, selected_slot);
        }
    }
    if (preview_actor(actor) && ground_active(actor) &&
        is_windproof_tremorproof_art(ground.move)) {
        if (is_wind_or_tremor_reaction(group, action)) {
            forge_log(1, "[rise-lance] art wind/tremor immunity: move=%u blocked group=0x%x action=0x%x",
                (unsigned)ground.move, (unsigned)group, (unsigned)action);
            return 0;
        }
        if (is_grounded_flinch_or_sitdown_reaction(group, action)) {
            unsigned physics = FIELD(uint8_t, actor, PHYSICS_MODE);
            forge_log(1, "[rise-lance] art flinch/down immunity: move=%u blocked group=0x%x action=0x%x physics=%u",
                (unsigned)ground.move, (unsigned)group, (unsigned)action, physics);
            return 0;
        }
        /* 2.0.274: fire is identified by its attack-source signature, not by
         * the reaction action.  The ground fire that hit the human cart and
         * the fire that stopped Spiral both carry n3214=0x50, n3216=0x01;
         * the tail swipe that must still launch carries n3214=0x10,
         * n3216=0x1f.  Keep this exact to avoid swallowing real launches. */
        if (group == 0x40u &&
            FIELD(uint16_t, actor, 0x3214) == 0x50u &&
            FIELD(uint8_t, actor, 0x3216) == 0x1u) {
            forge_log(1, "[rise-lance] art fire-source immunity: move=%u blocked group=0x%x action=0x%x n3214=0x%x n3216=0x%x",
                (unsigned)ground.move, (unsigned)group, (unsigned)action,
                (unsigned)FIELD(uint16_t, actor, 0x3214),
                (unsigned)FIELD(uint8_t, actor, 0x3216));
            return 0;
        }
        /* 2.0.271: group 0x40 act 0x21/0x24 is a generic ground launch
         * reaction.  A monster tail swipe uses the same action as the fire /
         * stomp cases, so this hook must not suppress it by action number.
         * Leave all launch reactions native. */
        if (is_launch_reaction(group, action)) {
            forge_log(1, "[rise-lance] art launch reaction allowed: move=%u action=0x%x physics=%u",
                (unsigned)ground.move, (unsigned)action,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE));
        } else if (group == 0x40u) {
            /* Leave a trace for any other group-0x40 reaction during the
             * art so an unlisted wind/tremor act can be found next time. */
            forge_log(1, "[rise-lance] art other group0x40 reaction allowed: move=%u action=0x%x physics=%u",
                (unsigned)ground.move, (unsigned)action,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE));
        }
    }
    /* 2.0.200: the absolute-art action cannot be cancelled through
     * lance_weapon (the engine only calls the action hook when the art is
     * ending).  Intercept that exit request and turn the buffered X into the
     * native draw attack instead of returning to the sheathed idle state. */
    if (preview_actor(actor) && group == 2 && action == 1 &&
        absolute_draw_actor == actor && !menu_owns_input()) {
        unsigned art_group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned art_action = FIELD(uint16_t, actor, ACTION_NO);
        if (art_group == 0x4000 && absolute_art(art_action)) {
            unsigned art_total = native_motion_total(actor);
            unsigned art_open = absolute_art_cancel_open(art_total);
            float art_frame = FIELD(float, actor, MOTION_FRAME);
            uint16_t art_aim = absolute_art_aim(actor, absolute_draw_heading);
            if (art_aim) face(actor, art_aim);
            forge_log(1, "[rise-lance] absolute art -> draw attack: action=%u motion=0x%x frame=%.1f total=%u open=%u",
                art_action, (unsigned)FIELD(uint16_t, actor, MOTION),
                art_frame, art_total, art_open);
            forge_log(1, "[rise-lance] absolute art draw aim: dir=%u stick=%u",
                (unsigned)art_aim, stick(actor) ? 1u : 0u);
            absolute_draw_actor = 0;
            absolute_guard_actor = 0;
            clear_ground(actor);
            FIELD(uint8_t, actor, DRAWN) |= 1;
            native_action(actor, 16, 11, 0);
            return 0;
        }
    }
    if (preview_actor(actor) && (group == 1 || group == 2 || group == 4) &&
        action != 0) {
        forge_log(1, "[rise-lance] field action request: req=%u/%u param=0x%x current=%u/%u motion=0x%x frame=%.1f physics=%u landed=%u heading=%u pos=%.1f,%.1f,%.1f",
            (unsigned)group, (unsigned)action, (unsigned)param,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            FIELD(float, actor, MOTION_FRAME),
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            landed(actor) ? 1u : 0u,
            (unsigned)FIELD(uint16_t, actor, HEADING),
            (double)FIELD(float, actor, POSITION_X),
            (double)FIELD(float, actor, POSITION_Y),
            (double)FIELD(float, actor, POSITION_Z));
    }
    /* 2.0.173: pressing B during the drawn ledge-climb recovery
     * (16:87 / motion0x569, e.g. its frame 50) makes the engine request
     * group1 action56 / motion0x50e, a long forward lunge the user sees as
     * an extra normal attack after stepping up.  This is not the charge
     * finisher's action56 recovery (that one uses motion0x501).  Cancel
     * the climb-recovery follow-up so pressing/keeping B there cannot
     * launch it; after the recovery a fresh B press still hops normally.
     * 2.0.174: latch that cancellation for this recovery episode.  Log112
     * cancelled six frames while B was held, then the B-release frame let
     * action56 through.  Clear only after the 16:87/motion0x569 state ends. */
    if (drawn_climb_b_block_actor == actor &&
        !(FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
          FIELD(uint16_t, actor, ACTION_NO) == 87 &&
          FIELD(uint16_t, actor, MOTION) == 0x569))
        drawn_climb_b_block_actor = 0;
    if (group == 1 && (action == 55 || action == 56) && preview_actor(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 87 &&
        FIELD(uint16_t, actor, MOTION) == 0x569) {
        bool b_down = ((FIELD(uint16_t, actor, BUTTONS_HELD) |
                        FIELD(uint16_t, actor, BUTTONS_PRESSED)) & HUNTER_B) != 0;
        /* 2.0.183: log122 showed B being swallowed 144 times in the 16:87
         * climb recovery.  Keep the engine's unwanted action55/56 out only
         * when our own hop cannot replace it (no stamina / menu); otherwise
         * let the free-hop conversion block below start HOP_F/HOP_B. */
        bool hop_ready = b_down && FIELD(float, actor, STAMINA) > 0.f &&
            !menu_owns_input();
        if (b_down) drawn_climb_b_block_actor = actor;
        if ((b_down || drawn_climb_b_block_actor == actor) && !hop_ready) {
            forge_log(1, "[rise-lance] drawn climb B attack suppressed: current=%u/%u motion=0x%x req=%u/%u",
                (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                (unsigned)FIELD(uint16_t, actor, MOTION),
                (unsigned)group, (unsigned)action);
            return 0;
        }
    }
    if (group == 4 && action == 17 && preview_actor(actor)) {
        terrain_climb_actor = actor;
        terrain_climb_ttl = 12;
        if (ground_active(actor)) clear_ground(actor);
    }
    if (group == 1 && action == 138 && preview_actor(actor)) {
        terrain_climb_actor = actor;
        terrain_climb_ttl = 12;
        if (ground_active(actor)) clear_ground(actor);
    }
    if (group == 1 && action == 137 && preview_actor(actor)) {
        terrain_climb_actor = actor;
        terrain_climb_ttl = 12;
        if (ground_active(actor)) clear_ground(actor);
    }
    if (group == 16 && action == 38 && preview_actor(actor)) {
        forge_log(1, "[rise-lance] action38 request: current=%u/%u motion=0x%x physics=%u ground=%u move=%u y=%.1f floor=%.1f",
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            ground_active(actor) ? 1u : 0u,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
            (double)FIELD(float, actor, POSITION_Y),
            (double)FIELD(float, actor, FLOOR_Y));
    }
    /* Native charge-jump thrust: aim with the left stick before the action
     * starts.  The guard-dash path is handled by try_dash_air_thrust(). */
    if (group == 16 && action == LANCE_JUMP_THRUST && !(param & 0x40) &&
        dash_air_actor != actor && !menu_owns_input() && stick(actor)) {
        face(actor, input_direction(actor));
        forge_log(1, "[rise-lance] jump thrust aim: heading=%u action=0x56",
            (unsigned)FIELD(uint16_t, actor, HEADING));
    }
    if (group == 16 && action != LANCE_JUMP_THRUST && !(param & 0x40) &&
        !landed(actor) && dash_air_actor != actor &&
        (FIELD(uint16_t, actor, BUTTONS_PRESSED) & (HUNTER_X | HUNTER_A))) {
        forge_log(1, "[rise-lance] air action request: group=%u action=%u motion=0x%x",
            (unsigned)group, (unsigned)action,
            (unsigned)FIELD(uint16_t, actor, MOTION));
    }
    if ((group == 16 || group == 32) && !(param & 0x40) && !ground_active(actor) &&
        FIELD(uint16_t, actor, MOTION) == 0x566 && charge_step(actor)) return 0;
    if (group == 16 && !(param & 0x40) && charge_finish(actor) &&
        (action == 0x60 || action == 0x5f || action == LANCE_DASH_ACTION ||
         native_request_move(action) != NONE)) return 0;
    /* An authored Skyward ascent leaves the floor under the ground carrier.
     * Keep the native fall request from replacing its ascent or descent. */
    bool fall = (group == 64 && action == 33 && param == 12) ||
        (group == 4 && action == 1 && !param);
    if (fall && ground_active(actor) && preview_actor(actor) && in_carrier(actor) &&
        ground.move >= SKY_UP && ground.move <= SKY_LAND) return 0;
    if (group == 16 && !(param & 0x40) && try_dash_air_thrust(actor)) return 0;
    if (group == 4 && guard_dash_active(actor)) dash_air_actor = actor;
    else if (group != 4 && dash_air_actor == actor) dash_air_actor = 0;
    if (!landed(actor)) return native_action(actor, group, action, param);
    if (arts_ready && group == 16 && (param & 0x40)) {
        unsigned request_action = action;
        unsigned selection_slot = FIELD(Word, actor, ART_SELECTION);
        unsigned pressed_slot = pressed_art(actor);
        if (selection_slot >= 2 && pressed_slot >= 2) {
            forge_log(1, "[rise-lance] native art request ignored: no art slot (book=%s req_action=%u selection=%u pressed=%u)",
                active_book ? "BLUE" : "RED", request_action, selection_slot, pressed_slot);
            return 0;
        }
        /* 2.0.177: after a scroll swap the engine can issue an art request
         * with an action from the previous book's art while the HUD/current
         * book shows the new art.  Trust the button that is actually being
         * pressed (falling back to the engine's selected slot), then start
         * the current book's art even if the native action id is stale.
         * 2.0.178: log116 proved the RED book had slot0=1 ( Absolute Evasion )
         * while the engine kept requesting req_action=53 (the old Skyward
         * action) 698 times.  Since idx==3 returned 0 without starting or
         * clearing ART_SELECTION, the request never completed and the hunter
         * stayed stuck/stopped while pressing ZL.  Native absolute arts are
         * now started through begin_lance_art's absolute branch as well, and
         * a request that cannot start is cancelled by clearing the selection
         * so it cannot retry forever. */
        unsigned slot = pressed_slot < 2 ? pressed_slot : selection_slot;
        unsigned id = equipped_art(slot);
        unsigned idx = art_index(id);
        unsigned points = FIELD(uint16_t, actor, ART_POINTS + 2*slot);
        unsigned required = FIELD(uint16_t, actor, ART_REQUIRED + 2*slot);
        forge_log(1, "[rise-lance] native art request: req_action=%u selection=%u pressed_slot=%u book=%s id=%u idx=%u points=%u required=%u",
            request_action, selection_slot, pressed_slot,
            active_book ? "BLUE" : "RED", id, idx, points, required);
        if (id == 0 || (idx == 3 && !absolute_art(id))) {
            forge_log(1, "[rise-lance] native art request cancelled: no current art (slot=%u req_action=%u selection=%u)",
                slot, request_action, selection_slot);
            FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
            return 0;
        }
        uint16_t direction = input_direction(actor);
        if (absolute_art(id)) {
            bool started = begin_lance_art(actor, slot, direction);
            if (!started) {
                forge_log(1, "[rise-lance] native art request not started: slot=%u id=%u idx=%u points=%u required=%u",
                    slot, id, idx, points, required);
                FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
            }
            return started ? 1 : 0;
        }
        if (request_action != lance_arts[idx].action) {
            forge_log(1, "[rise-lance] native art action overridden by current book art: requested=%u expected=%u slot=%u id=%u",
                request_action, (unsigned)lance_arts[idx].action, slot, id);
        }
        if (ground_active(actor)) {
            float frame = FIELD(float, actor, MOTION_FRAME);
            if (!art_window(slot, frame, false)) {
                if (art_window(slot, frame, true)) {
                    /* The engine can repeat the art request while a ported
                     * art waits for its window.  A pending Spiral/Skyward
                     * command keeps the direction captured on its first
                     * accepted press instead of following later stick
                     * movement. */
                    bool keep_recorded_aim = ground.art_slot < 2 &&
                        art_uses_recorded_direction(equipped_art(ground.art_slot));
                    if (!keep_recorded_aim) {
                        ground.art_slot = slot;
                        ground.art_direction = direction;
                    }
                }
                return 0;
            }
        }
        bool started = begin_lance_art(actor, slot, direction);
        if (!started) {
            forge_log(1, "[rise-lance] native art request not started: slot=%u id=%u idx=%u points=%u required=%u",
                slot, id, idx, points, required);
            /* Do not leave the command scanner retrying a failed request. */
            FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;
        }
        return started ? 1 : 0;
    }
    unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
    unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
    mask_zr_synthetic_faces(&held, &pressed);
    unsigned guard = guard_button();
    bool drawn = FIELD(uint8_t, actor, DRAWN) & 1;
    enum Move move = group == 16 ? native_request_move(action) : NONE;
    bool engine_guard_dash_request = group == 16 && move == DASH_F &&
        (action == 0x16 || action == 0x27);
    bool guard_request = group == 32 && action == 0;
    bool thrust_request = group == 16 && action == LANCE_DASH_ACTION;
    bool attack_request = move != NONE || thrust_request;
    if (ground_active(actor)) {
        /* Leave damage, status and ledge actions to the native dispatcher. */
        if (in_carrier(actor) && (attack_request || guard_request ||
            (group == 1 && (action == 0 || native_evade(action)))))
            return 0;
        clear_ground(actor);
    }

    if (!drawn || FIELD(uint16_t, actor, ACTION_GROUP) >= 64)
        return native_action(actor, group, action, param);
    if ((held & HUNTER_ZL) && (attack_request || guard_request)) return 0;
    if (menu_owns_input()) return native_action(actor, group, action, param);

    enum Input input = read_input(held, pressed, guard, stick(actor));
    if ((move == MID || move == HIGH) &&
        cliff_jump_blocks_stale_attack(actor, group, action, move, pressed))
        return 0;
    /* 2.0.251/2.0.253: live logs show the engine requesting GROUP16 MID/HIGH
     * at the end of 16:87 climb recovery (and during/after the native
     * guard-advance step).  The engine can also synthesize/rematerialize a
     * pressed=0x100 A edge at the cancel node even with no physical press;
     * trusting read_input() let that unprompted HIGH through.  Only the raw
     * physical X/A edge captured before any hook/ZR/chord synthesis may
     * start this attack. */
    {
        unsigned climb_or_step_group =
            FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned climb_or_step_action =
            FIELD(uint16_t, actor, ACTION_NO);
        bool climb_recovery = climb_or_step_group == 16 &&
            climb_or_step_action == 87;
        if (preview_actor(actor) &&
            (climb_recovery || native_guard_step_recent(actor)) &&
            group == 16 && (move == MID || move == HIGH)) {
            bool fresh_raw_face_press =
                (raw_input_pressed & (HUNTER_X | HUNTER_A)) != 0;
            bool follow_buffered_attack =
                native_guard_step_follow_actor == actor &&
                native_guard_step_follow_ttl &&
                native_guard_step_follow_buffered != WAIT;
            if (follow_buffered_attack) {
                forge_log(1, "[rise-lance] climb/step attack deferred by follow buffer: req=%u/%u current=%u/%u motion=0x%x input=%u raw_pressed=0x%x",
                    (unsigned)group, (unsigned)action,
                    climb_or_step_group, climb_or_step_action,
                    (unsigned)FIELD(uint16_t, actor, MOTION),
                    (unsigned)input, raw_input_pressed);
                return 0;
            }
            if (!fresh_raw_face_press) {
                forge_log(1, "[rise-lance] climb/step stale attack suppressed: req=%u/%u current=%u/%u motion=0x%x input=%u held=0x%x pressed=0x%x raw_pressed=0x%x",
                    (unsigned)group, (unsigned)action,
                    climb_or_step_group, climb_or_step_action,
                    (unsigned)FIELD(uint16_t, actor, MOTION),
                    (unsigned)input, held, pressed, raw_input_pressed);
                return 0;
            }
            forge_log(1, "[rise-lance] climb/step attack allowed by fresh raw press: req=%u/%u current=%u/%u motion=0x%x input=%u held=0x%x pressed=0x%x raw_pressed=0x%x",
                (unsigned)group, (unsigned)action,
                climb_or_step_group, climb_or_step_action,
                (unsigned)FIELD(uint16_t, actor, MOTION),
                (unsigned)input, held, pressed, raw_input_pressed);
        }
    }
    /* Mashing ZR+X+A during the finisher or its recovery must not let the
     * native action path start a human cart directly (it could start the
     * other book's move after a book switch).  The finisher's own follow-up
     * queue handles the input instead and starts the current book's move
     * (Dash or Shield Charge) at the finisher's follow-up frame. */
    if (charge_finish(actor) &&
        (input == INPUT_SHIELD_RUN || input == INPUT_DASH)) {
        forge_log(1, "[rise-lance] charge finish human cart native path blocked: input=%u frame=%.1f",
            (unsigned)input, FIELD(float, actor, MOTION_FRAME));
        return 0;
    }
    if ((held & guard) && (held & (HUNTER_X | HUNTER_A)) == (HUNTER_X | HUNTER_A) &&
        (pressed & (guard | HUNTER_X | HUNTER_A))) {
        forge_log(1, "[rise-lance] action hook: state=%u action=%u req_group=%u req_action=%u atk=%u guard_req=%u held=0x%x pressed=0x%x input=%u ground=%u move=%u",
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)group, (unsigned)action,
            attack_request ? 1u : 0u, guard_request ? 1u : 0u,
            held, pressed, (unsigned)input,
            ground_active(actor) ? 1u : 0u,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE);
    }
    /* ZR+X+A while guard is still raising makes the game request the counter
     * (16:17).  Converting that request directly in the action hook started
     * 16:62/16:48 instead of the 16:3 charge loop.  Block the counter and
     * buffer the dash until the guard hook sees the ready guard (action<=1). */
    if (group == 16 && native_request_move(action) == COUNTER &&
        input == INPUT_DASH && FIELD(uint16_t, actor, ACTION_GROUP) == 32) {
        charge_chord_actor = actor;
        charge_chord_ttl = 12;
        forge_log(1, "[rise-lance] guard chord dash buffered: state=32 action=%u req_action=%u",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO), (unsigned)action);
        return 0;
    }
    bool native_mid_guard_dash = false;
    if (attack_request || guard_request || (group == 2 && input == INPUT_TACKLE)) {
        /* 2.0.248: Guild-style guard advance step-up.  When the engine asks
         * for guard advance (or our ZR+X gesture is about to become the
         * imported guard dash/shield tackle) and a real step is anywhere on
         * the dash line, start the native guard-advance action instead of
         * DASH_F/TACKLE.  It plays the stock w03 motion and lets the native
         * terrain system handle the climb. */
        bool input_guard_dash = input == INPUT_STEP || input == INPUT_TACKLE;
        bool engine_guard_dash = engine_guard_dash_request;
        bool step_follow_window =
            native_guard_step_follow_actor == actor &&
            native_guard_step_follow_ttl;
        if ((input_guard_dash || engine_guard_dash) &&
            (native_guard_step_recent(actor) || step_follow_window)) {
            unsigned active_step_group =
                FIELD(uint16_t, actor, ACTION_GROUP);
            unsigned active_step_action =
                FIELD(uint16_t, actor, ACTION_NO);
            bool active_climb_phase =
                (active_step_group == 1 &&
                 (active_step_action == 134 || active_step_action == 137 ||
                  active_step_action == 138)) ||
                (active_step_group == 4 && active_step_action == 17);
            /* 2.0.252: the native guard advance chain is
             * 16:22 -> (climb) 1:134 -> 16:39.  The engine requests the
             * 16:39 follow-up while the actor is still in 1:134.  Blocking
             * that request left the hunter frozen at the climb's last frame.
             * Let the engine's own 16:39 guard-advance follow-up run
             * natively; the old 16:22/39 duplicate guard below still stops
             * repeated requests once the follow-up is already playing. */
            if (engine_guard_dash &&
                native_guard_step_actor == actor &&
                native_guard_step_ttl && active_climb_phase) {
                forge_log(1, "[rise-lance] guard step engine follow request passed natively: req=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x raw_pressed=0x%x",
                    (unsigned)group, (unsigned)action,
                    active_step_group, active_step_action,
                    (unsigned)FIELD(uint16_t, actor, MOTION),
                    held, pressed, raw_input_pressed);
                return native_action(actor, group, action, param);
            }
            bool follow_buffered_request =
                native_guard_step_follow_actor == actor &&
                native_guard_step_follow_ttl &&
                native_guard_step_follow_buffered != WAIT;
            if (follow_buffered_request ||
                !native_guard_step_fresh_dash_press()) {
                forge_log(1, "[rise-lance] guard step repeat request suppressed: req=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x raw_pressed=0x%x",
                    (unsigned)group, (unsigned)action,
                    active_step_group, active_step_action,
                    (unsigned)FIELD(uint16_t, actor, MOTION),
                    held, pressed, raw_input_pressed);
                return 0;
            }
        }
        if ((input_guard_dash || engine_guard_dash) &&
            input != INPUT_SHIELD_RUN && input != INPUT_DASH &&
            input != INPUT_GUARD_POKE && stick(actor)) {
            if (native_guard_step_actor == actor && native_guard_step_ttl &&
                FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
                (FIELD(uint16_t, actor, ACTION_NO) == 22 ||
                 FIELD(uint16_t, actor, ACTION_NO) == 39))
                return 0;
            uint16_t step_direction = input_direction(actor);
            float step_height = 0.f, step_distance = 0.f;
            if (probe_high_step_ahead_limit(actor, step_direction, 640.f,
                                            &step_height, &step_distance)) {
                unsigned step_request_action = engine_guard_dash ? action : 22u;
                unsigned step_request_param = engine_guard_dash ? param : 0u;
                enum Move step_follow_kind = DASH_F;
                if (input == INPUT_TACKLE ||
                    (engine_guard_dash && input_remap_applied &&
                     book_shield_tackle[active_book]))
                    step_follow_kind = TACKLE;
                native_guard_step_prepare(actor, step_direction, step_height,
                                          step_distance, step_request_action,
                                          step_follow_kind);
                Word step_result = native_action(actor, 16,
                                                 step_request_action,
                                                 step_request_param);
                if (FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
                    FIELD(uint16_t, actor, ACTION_NO) == step_request_action)
                    return step_result;
                native_guard_step_cancel();
                forge_log(1, "[rise-lance] native guard advance step start failed: request=%u state=%u/%u",
                    step_request_action,
                    (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                    (unsigned)FIELD(uint16_t, actor, ACTION_NO));
            }
        }
        if (input == INPUT_DASH) return native_action(actor, 16, LANCE_DASH_ACTION, 0);
        if (input == INPUT_SHIELD_RUN ||
            (thrust_request && (held & guard) && input_remap_applied &&
             book_shield_charge[active_book]))
            move = SHIELD_RUN;
        else if (input == INPUT_STEP)
            move = DASH_F;
        else if (input == INPUT_TACKLE) {
            move = TACKLE;
        } else if (move == MID && input_remap_applied && stick(actor) &&
                   (held & (HUNTER_ZR | HUNTER_X)) == (HUNTER_ZR | HUNTER_X)) {
            /* Native MID requests can still carry the ZR+X press after the
             * guard-chord grace has replayed it. Follow the active book:
             * tackle book -> shield tackle, leap book -> guard dash. */
            if (book_shield_tackle[active_book]) {
                forge_log(1, "[rise-lance] native MID request with ZR+X -> shield tackle (tackle book)");
                move = TACKLE;
            } else {
                uint16_t aim = stick(actor) ? input_direction(actor) :
                    FIELD(uint16_t, actor, HEADING);
                /* A guard dash started from free state (idle/walk/guard
                 * raise) goes forward toward the stick direction.  Only a
                 * native attack inside group 16 keeps the combo-state
                 * relative side/back rule. */
                enum Move step;
                if (FIELD(uint16_t, actor, ACTION_GROUP) != 16) {
                    face(actor, aim);
                    step = DASH_F;
                } else {
                    step = dash_direction(actor, aim);
                }
                forge_log(1, "[rise-lance] native MID request with ZR+X -> guard dash (leap book) move=%u heading=%u aim=%u",
                    (unsigned)step, (unsigned)FIELD(uint16_t, actor, HEADING), (unsigned)aim);
                ground.direction = aim;
                ground.directed = stick(actor);
                move = step;
                native_mid_guard_dash = true;
            }
        }
        else if (input == INPUT_GUARD_POKE)
            move = GUARD_POKE;
        else if (input == INPUT_COUNTER)
            move = COUNTER;
        // A held R can reach the guard request after the hop has consumed its edge.
        else if (guard_request && ((pressed & guard) ||
                 ((held & guard) && FIELD(uint16_t, actor, ACTION_GROUP) == 1)))
            return begin_guard(actor, param);
    }
    /* A guard-chord grace replay can reach the native action request after
     * its pressed edge has gone (the log may show only "lone face=0x20").
     * In the Shield Tackle book, convert such native Guard Dash requests to
     * the shield tackle as well; otherwise follow-up A would become LEAP.
     * 2.0.175: only an explicit neutral guard+X press (read_input returning
     * INPUT_GUARD_POKE) is the guard poke.  The engine's own guard-walk /
     * guard-busy req1/134 requests often have no fresh face press and neutral
     * stick; converting those to guard poke caused "defensive flat thrusts"
     * after guard walking and after step climbs.  They now restore the
     * original shield tackle instead.
     * 2.0.254: keep this conversion after the step-follow handling so the
     * engine's 16:39 follow-up is still recognized as engine_guard_dash before
     * it is rewritten (otherwise a tackle-book step-up used to re-tackle). */
    if (move == DASH_F && input_remap_applied && book_shield_tackle[active_book]) {
        if (input == INPUT_GUARD_POKE) {
            /* An explicit neutral ZR+X press remains the guard poke. */
            forge_log(1, "[rise-lance] native guard dash request (neutral) -> guard poke (tackle book)");
            move = GUARD_POKE;
        } else {
            forge_log(1, "[rise-lance] native guard dash request -> shield tackle (tackle book)");
            move = TACKLE;
        }
    }
    /* 2.0.181: action55 (native evade) and action56 can be requested with B
     * merely held after a climb handoff.  In the old code action55 pressed-B
     * went through this free-hop conversion, but the held-B request after
     * 16:87 finished leaked as an uncontrollable action55/56/motion0x50e
     * lunge.  Accept a held B in free idle/walk states as well, so the
     * request is replaced by our own cancellable HOP_F/HOP_B. */
    unsigned native_request_group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned native_request_action = FIELD(uint16_t, actor, ACTION_NO);
    bool native_request_free = (native_request_group == 1 || native_request_group == 2) &&
        native_request_action <= 5;
    bool native_request_hop = native_request_free ||
        (native_request_group == 16 && native_request_action == 87 &&
         FIELD(uint16_t, actor, MOTION) == 0x569);
    bool native_evade_pressed = native_evade(action) && (pressed & HUNTER_B);
    bool native_evade_held_55 = action == 55 && (held & HUNTER_B) && native_request_hop;
    bool native_evade_held_56 = action == 56 && (held & HUNTER_B) && native_request_hop;
    /* 2.0.186: the engine can buffer an earlier B tap and issue request 1/55
     * or 1/56 at frame 34 of the 16:87/motion0x569 recovery after B is already
     * released.  Treat that buffered request itself as the hop request so the
     * same recovery does not sometimes leak action56/motion0x50e and sometimes
     * become a free hop.  2.0.195: the same combo-hop rule also covers the
     * follow-up strong-thrust chain (group1 actions 13/56/58), so a B request
     * during that chain cannot fall back to a free-state hop. */
    bool climb_chain_state =
        (native_request_group == 16 && native_request_action == 87) ||
        (native_request_group == 1 &&
         (native_request_action == 13 || native_request_action == 56 ||
          native_request_action == 58));
    bool native_evade_recovery = climb_chain_state &&
        (action == 55 || action == 56);
    bool native_evade_climb_buffer =
        climb_hop_buffer_actor == actor && climb_hop_buffer_ttl &&
        (action == 55 || action == 56);
    /* 2.0.250: the engine's B/evade request during the landing thrust's
     * recovery (0x595, or its 0x570 follow-up clip after F32) is still a
     * combo follow-up, not a free-state evade.  Without this the request
     * faced the stick and played HOP_F whenever B arrived at/after the F32
     * cancel node. */
    bool landing_thrust_recovery =
        preview_actor(actor) && landed(actor) &&
        native_request_group == 16 &&
        (FIELD(uint16_t, actor, MOTION) == 0x595 ||
         FIELD(uint16_t, actor, MOTION) == 0x570) &&
        (native_request_action == 86 || native_request_action == 25 ||
         native_request_action == 6);
    /* 2.0.259: a native shield bash (the "挥盾攻击" follow after landing or
     * a guard advance, 16:23 / motion 0x575 -> 0x576) is also a combo state.
     * Its B request must keep the combo facing and choose HOP_L/R/B/F by the
     * stick's relative direction.  Without this it fell through to the
     * free-hop branch below, faced the stick and played HOP_F (move=30),
     * which made a left step look like it had returned to free state. */
    bool native_bash_recovery =
        preview_actor(actor) && landed(actor) &&
        native_request_group == 16 && native_request_action == 23 &&
        (FIELD(uint16_t, actor, MOTION) == 0x575 ||
         FIELD(uint16_t, actor, MOTION) == 0x576);
    /* 2.0.282: the native action hook can run before the draw-attack queue
     * sees a B press during 16:11 / motion 0x569 (pilot log: req 1/14 at
     * frame 37 and req 1/13 at frame 43).  Those requests used to fall into
     * the free-hop branch below, facing the stick and turning a draw-attack
     * side hop into a free-state forward hop.  Keep the draw attack's facing
     * and relative direction exactly like the normal draw-attack follow. */
    unsigned native_current_motion = FIELD(uint16_t, actor, MOTION);
    bool native_draw_attack_recovery =
        preview_actor(actor) && landed(actor) &&
        native_request_group == 16 && native_request_action == 11 &&
        (native_current_motion == 0x582 ||
         native_current_motion == 0x569 ||
         native_current_motion == 0x501 ||
         native_current_motion == 0x60c);
    bool native_evade_landing =
        landing_thrust_recovery && group == 1 &&
        ((pressed | held) & HUNTER_B) &&
        (action == 13 || action == 55 || action == 56) &&
        FIELD(float, actor, STAMINA) > 0.f;
    if ((group == 1 && (native_evade_pressed || native_evade_held_55 ||
                        native_evade_held_56 || native_evade_recovery ||
                        native_evade_climb_buffer) &&
         FIELD(float, actor, STAMINA) > 0.f) || native_evade_landing) {
        unsigned current_group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned current_action = FIELD(uint16_t, actor, ACTION_NO);
        bool drop_state = current_group == 4 && current_action == 1;
        if (drop_state) {
            /* 2.0.141 suppressed a pending terrain drop as well; log92 showed
             * that stale ttl swallowing 26 B presses while the hunter was
             * landed (action55, physics=0), until an attack finally cleared
             * it.  Only block B while GU is actually in its drop action. */
            forge_log(1, "[rise-lance] free hop suppressed by terrain drop: current=%u/%u action=%u physics=%u landed=%u ttl=%u",
                current_group, current_action, (unsigned)action,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
                landed(actor) ? 1u : 0u, (unsigned)terrain_drop_ttl);
            return 0;
        }
        bool climb_pending = terrain_climb_actor == actor && terrain_climb_ttl;
        bool climb_state = (current_group == 4 && current_action == 17) ||
            (current_group == 1 && (current_action == 137 || current_action == 138));
        if (climb_pending || climb_state) {
            /* Do not overwrite the engine's own climb request with our hop. */
            forge_log(1, "[rise-lance] free hop deferred for terrain climb: current=%u/%u action=%u physics=%u landed=%u ttl=%u",
                current_group, current_action, (unsigned)action,
                (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
                landed(actor) ? 1u : 0u, (unsigned)terrain_climb_ttl);
            return 0;
        }
        bool directed = stick(actor);
        uint16_t facing = FIELD(uint16_t, actor, HEADING);
        uint16_t target = directed ? input_direction(actor) : facing;
        bool climb_recovery_hop = current_group == 16 && current_action == 87 &&
            FIELD(uint16_t, actor, MOTION) == 0x569;
        bool buffered_climb_hop = climb_hop_buffer_actor == actor &&
            climb_hop_buffer_ttl;
        if (landing_thrust_recovery) {
            /* Consume the queued landing follow so update_ground cannot run it
             * a second time after this request has become the combo hop. */
            charge_jump_follow = WAIT;
            charge_jump_follow_direction = 0;
            charge_jump_follow_directed = false;
            charge_jump_mute_sound_actor = 0;
            charge_jump_mute_sound_ttl = 0;
            directed = stick(actor);
            target = directed ? input_direction(actor) : facing;
            move = hop_direction(actor, directed, target, true);
            forge_log(1, "[rise-lance] landing thrust recovery hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        } else if (native_bash_recovery) {
            /* Same-facing relative hop as the other combo recoveries.  Only
             * a forward hop faces the stick; left/right/back hops retain the
             * native bash's facing so the combo direction stays intact. */
            move = hop_direction(actor, directed, target, true);
            if (move == HOP_F) face(actor, target);
            forge_log(1, "[rise-lance] native bash recovery hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        } else if (native_draw_attack_recovery) {
            /* 2.0.282: B pressed after the draw attack's own queue had
             * already moved into motion 0x569 can reach the action hook
             * directly.  Use the same combo-relative hop as follow_move:
             * forward faces the stick, left/right/back keep draw facing. */
            move = hop_direction(actor, directed, target, true);
            if (move == HOP_F) face(actor, target);
            forge_log(1, "[rise-lance] draw attack recovery hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        } else if (climb_recovery_hop || native_evade_recovery ||
            native_evade_climb_buffer) {
            /* 2.0.186: a hop out of the climb recovery is a combo-state
             * follow.  Use the same facing-relative rule as every other
             * recovery: stick backward becomes HOP_B/HOP_LONG instead of
             * facing the stick and playing HOP_F.  2.0.191: if an early
             * buffered press is present, use the direction captured at that
             * press even if the engine's request arrives after the state has
             * already returned to idle/free. */
            if (buffered_climb_hop) {
                directed = climb_hop_directed;
                target = climb_hop_direction;
                climb_hop_buffer_actor = 0;
                climb_hop_buffer_ttl = 0;
            }
            move = hop_direction(actor, directed, target, true);
            if (move == HOP_F) face(actor, target);
            forge_log(1, "[rise-lance] climb recovery hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        } else if (directed) {
            /* 2.0.123: no old-facing reference.  The walk turn is instant;
             * always face the stick and forward-hop in that direction. */
            face(actor, target);
            move = HOP_F;
            forge_log(1, "[rise-lance] free hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        } else {
            move = HOP_B;
            forge_log(1, "[rise-lance] free hop: stick=%u heading=%u move=%u",
                (unsigned)target, (unsigned)facing, (unsigned)move);
        }
    }
    if ((move == DASH_F || move == SHIELD_RUN || move == TACKLE) &&
        !native_mid_guard_dash) face(actor, input_direction(actor));
    if (move != NONE && begin_move(actor, move, move == MID || move == HIGH || move == CHARGE || is_hop(move), move == GUARD_POKE ? 12 : 6))
        return 0;
    return native_action(actor, group, action, param);
}

static Word walking_actor;

static bool walk_action(Word actor)
{
    return FIELD(uint16_t, actor, ACTION_GROUP) == 2 && FIELD(uint16_t, actor, ACTION_NO) == 0;
}

static bool custom_walk(Word actor)
{
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    return walking_actor == actor && walk_action(actor) &&
        (motion == 0x500 + M_WALK_LOOP || motion == 0x500 + M_WALK_STOP);
}

static void set_walk_rate(Word actor)
{
    FIELD(float, actor, WALK_RATE_SCALE) = 1.f;
    FIELD(float, actor, MOTION_RATE) = 1.f;
    FIELD(float, actor, PLAYER_MOTION_RATE) = 1.f;
}

static void play_walk(Word actor, bool moving, uint16_t heading)
{
    // Enter the rising part of the stride directly, including after attack recovery.
    unsigned slot = moving ? M_WALK_LOOP : M_WALK_STOP;
    if (!play_lance_motion(actor, slot, moving ? 30.f : 0.f, 1.f, 10)) return;
    walking_actor = actor;
    face(actor, heading);
    set_walk_rate(actor);
}

static Word lance_group1(Word actor, Word b, Word c, Word d)
{
    /* +0x318: group1 (idle, climbing, free movement).  This is the handler
     * that sees the sustained 137/138 climb and the following 1:0/2:0 idle;
    * guard restore must run here as well as in group16/group2. */
    if (step_guard_update(actor)) return 0;
    if (native_guard_step_follow_update(actor)) return 0;
    return native_group1(actor, b, c, d);
}

static Word lance_movement(Word actor, Word b, Word c, Word d)
{
    if (step_guard_update(actor)) return 0;
    if (native_guard_step_follow_update(actor)) return 0;
    if (!landed(actor) || !walk_action(actor) || !(FIELD(uint8_t, actor, DRAWN) & 1)) {
        if (walking_actor == actor) walking_actor = 0;
        return native_movement(actor, b, c, d);
    }

    uint16_t heading = FIELD(uint16_t, actor, HEADING);
    bool moving = !movement_owns_input(actor) && stick(actor);
    uint16_t target = moving ? input_direction(actor) : heading;
    // GU delays X while it waits for X+A. A short tap can expire in that delay.
    if (moving && read_input(FIELD(uint16_t, actor, BUTTONS_HELD),
                             FIELD(uint16_t, actor, BUTTONS_PRESSED), guard_button(), true) == INPUT_TACKLE) {
        if (native_guard_step_begin(actor, target, 22u, 0, TACKLE)) {
            walking_actor = 0;
            return 0;
        }
        if (begin_move(actor, TACKLE, 0, 6)) {
            walking_actor = 0;
            face(actor, target);
            return 0;
        }
    }
    if (!custom_walk(actor)) {
        walking_actor = 0;
        Word result = native_movement(actor, b, c, d);
        if (moving && walk_action(actor) && FIELD(uint16_t, actor, MOTION) == 0x504)
            play_walk(actor, true, heading);
        return result;
    }

    bool stopping = FIELD(uint16_t, actor, MOTION) == 0x500 + M_WALK_STOP;
    /* The damped free-state walk turn is kept (it was fine before the
     * 2.0.122 unlimited experiment); the hop itself still faces the stick
     * immediately in the B branch. */
    if (moving && !stopping) {
        // Follow the stride at the source pivot rates, easing into the target.
        int delta = (int16_t)(target - heading);
        int distance = delta < 0 ? -delta : delta;
        float rate = 65536.f / 64.f;
        if (distance > 16384) rate += (distance - 16384) * .0375f;
        if (distance < 3072) rate = 128.f + distance * (896.f / 3072.f);
        heading = limited_direction(heading, target, (int)(rate * FIELD(float, actor, 28) * FREE_TURN_RATE_MULTIPLIER));
    }
    face(actor, heading);
    Word result = 0;
    if ((moving && !stopping) || FIELD(uint16_t, actor, BUTTONS_PRESSED) ||
        (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button())) {
        result = native_movement(actor, b, c, d);
        if (!custom_walk(actor)) return result;
        face(actor, heading);
    }

    set_walk_rate(actor);
    if (stopping && moving) {
        play_walk(actor, true, heading);
    } else if (stopping && motion_ended(actor, FIELD(float, actor, MOTION_FRAME), F_WALK_STOP)) {
        walking_actor = 0;
        native_action(actor, 1, 0, 0);
    } else if (!stopping && !moving) {
        play_walk(actor, false, heading);
    }
    return result;
}

static void lance_air(Word actor)
{
    steer_charge_thrust(actor);
    trace_lance_state(actor);
    steer_charge_jump(actor);
    if (try_dash_air_thrust(actor)) return;
    bool taking_off = dash_air_actor == actor && !FIELD(uint8_t, actor, PHYSICS_MODE);
    native_air(actor);
    steer_charge_thrust(actor);
    steer_charge_jump(actor);
    if (taking_off && FIELD(uint16_t, actor, ACTION_GROUP) == 4) try_dash_air_thrust(actor);
}

/* 2.0.258/2.0.260: make the native human cart (原版突进, 人车) move faster
 * WITHOUT changing animation playback speed.
 *
 * The native Dash Attack is group16 action 3 / 47 with motion 0x566.  The
 * game integrates its root displacement into actor+0x40/+0x48 in the motion
 * update at main+0x954A68.  Version 2.0.258 scaled the playback rates
 * (+0x14b0/+0x50c), which also sped up the animation.  2.0.260 leaves both
 * playback rates completely untouched and scales only the horizontal
 * position delta after the native motion update.  Y is left to the game.
 * Scope is still only the straight human-cart loop (0x566): SHIELD_RUN,
 * the 0x565 windup, turn clips and the finisher are not affected. */
#define HUMAN_CART_SPEED_MULTIPLIER 1.2f
static bool human_cart_speed_live;
static Word human_cart_speed_actor;
static void (*native_motion_update)(Word actor);

static bool human_cart_speed_state(Word actor)
{
    if (!actor || !preview_actor(actor)) return false;
    if (FIELD(uint16_t, actor, ACTION_GROUP) != 16) return false;
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    if (action != LANCE_DASH_ACTION && action != 47) return false;
    return FIELD(uint16_t, actor, MOTION) == 0x566;
}

typedef void (*MotionUpdateFn)(Word actor);

static void human_cart_speed_restore(Word actor)
{
    if (!human_cart_speed_live) return;
    if (actor && actor == human_cart_speed_actor)
        forge_log(1, "[rise-lance] human cart move speed restore: action=%u motion=0x%x animation=unchanged",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION));
    human_cart_speed_live = false;
    human_cart_speed_actor = 0;
}

static void human_cart_speed_update(Word actor)
{
    if (!native_motion_update) return;
    if (!actor) {
        human_cart_speed_restore(0);
        return;
    }
    if (!human_cart_speed_state(actor)) {
        human_cart_speed_restore(actor);
        return;
    }
    if (!human_cart_speed_live || human_cart_speed_actor != actor) {
        if (human_cart_speed_live) human_cart_speed_restore(0);
        human_cart_speed_actor = actor;
        human_cart_speed_live = true;
        forge_log(1, "[rise-lance] human cart speed boost: x%.2f action=%u motion=0x%x animation=unchanged",
            (double)HUMAN_CART_SPEED_MULTIPLIER,
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION));
    }
}

static void human_cart_motion_update(Word actor)
{
    MotionUpdateFn original = (MotionUpdateFn)(uintptr_t)native_motion_update;
    bool boost = human_cart_speed_state(actor);
    float before_x = 0.f, before_z = 0.f;
    if (boost) {
        before_x = FIELD(float, actor, POSITION_X);
        before_z = FIELD(float, actor, POSITION_Z);
    }
    if (original) original(actor);
    if (!boost) return;
    float dx = FIELD(float, actor, POSITION_X) - before_x;
    float dz = FIELD(float, actor, POSITION_Z) - before_z;
    /* Ignore pathological jumps; human-cart motion steps are tiny. */
    if (dx > -200.f && dx < 200.f && dz > -200.f && dz < 200.f) {
        FIELD(float, actor, POSITION_X) =
            before_x + dx * HUMAN_CART_SPEED_MULTIPLIER;
        FIELD(float, actor, POSITION_Z) =
            before_z + dz * HUMAN_CART_SPEED_MULTIPLIER;
    }
}

// Stay inside the native charge so that the loop resumes without another windup.
static bool charge_step(Word actor)
{
    human_cart_speed_update(actor);
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    unsigned slot = FIELD(uint16_t, actor, MOTION) - 0x500u;
    if (!landed(actor) || FIELD(uint16_t, actor, ACTION_GROUP) != 16) return false;
    bool landing = slot == 154 && (action == 62 || action == 47);
    if (!landing && action != LANCE_DASH_ACTION && action != 47) return false;
    /* 2.0.238: a ZR+X+A chord buffered in the air, during the shared landing
     * clip, or while the native Dash was already starting is the current
     * book's human cart.  Replace the native Dash/landing path before 0x566
     * is shown when this book selects Shield Charge.  A book set to Dash
     * keeps the native path untouched. */
    if (charge_human_cart_chord_actor == actor && charge_human_cart_chord_ttl) {
        if (!book_shield_charge[active_book]) {
            charge_human_cart_chord_actor = 0;
            charge_human_cart_chord_ttl = 0;
            charge_human_cart_chord_landed = 0;
            forge_log(1, "[rise-lance] charge landing human cart chord discarded: current book uses Dash");
        } else if (landing || action == LANCE_DASH_ACTION || action == 47) {
            charge_human_cart_chord_actor = 0;
            charge_human_cart_chord_ttl = 0;
            charge_human_cart_chord_landed = 0;
            if (stick(actor)) face(actor, input_direction(actor));
            forge_log(1, "[rise-lance] charge landing human cart chord -> shield charge: action=%u motion=0x%x landed=%u",
                action, (unsigned)FIELD(uint16_t, actor, MOTION),
                landed(actor) ? 1u : 0u);
            if (begin_move(actor, SHIELD_RUN, 0, 12)) return true;
            forge_log(1, "[rise-lance] charge landing human cart chord -> shield charge rejected: action=%u motion=0x%x",
                action, (unsigned)FIELD(uint16_t, actor, MOTION));
        }
    }
    if (landing) {
        /* Do not cut the 0x59a landing clip into the charge loop or a turn;
         * only buffer a B command here.  It is consumed when GU itself
         * reaches the 0x566 loop (action 47), so the animation transition
         * stays native and connected. */
        if (!menu_owns_input() && stick(actor) &&
            (FIELD(uint16_t, actor, BUTTONS_PRESSED) & HUNTER_B) &&
            !charge_landing_ttl) {
            charge_landing_buffer = (uint8_t)dash_direction(actor, input_direction(actor));
            charge_landing_ttl = 60;
            forge_log(1, "[rise-lance] charge jump landing buffered: dir=%u action=%u motion=0x%x frame=%.1f",
                (unsigned)charge_landing_buffer, action,
                (unsigned)FIELD(uint16_t, actor, MOTION),
                FIELD(float, actor, MOTION_FRAME));
        }
        return false;
    }
    /* The native charge has a windup clip (0x565) before its loop (0x566).
     * Guarding used to be checked only in the loop, so a fresh ZR press in
     * the windup was ignored and the hunter stayed committed to the charge.
     * Accept the fresh press in both slots so the guard input is not lost. */
    if (!menu_owns_input() && (slot == 101 || slot == 102)) {
        unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
        if (pressed & guard_button()) {
            forge_log(1, "[rise-lance] charge guard cancel: action=%u motion=0x%x frame=%.1f",
                (unsigned)action, (unsigned)FIELD(uint16_t, actor, MOTION),
                FIELD(float, actor, MOTION_FRAME));
            return begin_move(actor, RUN_GUARD, 0, 12);
        }
    }
    if (slot == 102) {
        if (menu_owns_input()) return false;
        unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
        if (pressed & (HUNTER_X | HUNTER_A)) {
            if (stick(actor) && dash_direction(actor, input_direction(actor)) == DASH_B)
                return follow_move(actor, INPUT_REVERSE);
            /* MHGU Guild Style's dash finisher is a single thrust at any
             * dash speed.  Do not switch to the reference mod's Rise-style
             * two-hit RUN_DOUBLE on the speed-up byte (GU raises byte 7 when
             * the first full charge loop accelerates); fall through to the
             * native 16:6 / 0x570 finisher so it stays single-hit. */
            charge_jump_actor = actor;
            charge_jump_ttl = 60;
            charge_jump_aimed = false;
            charge_thrust_steering = false;
            forge_log(1, "[rise-lance] charge jump input: state=%u action=%u motion=0x%x heading=%u stick=%u",
                (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                (unsigned)FIELD(uint16_t, actor, MOTION),
                (unsigned)FIELD(uint16_t, actor, HEADING),
                stick(actor) ? 1u : 0u);
        }
        bool buffered = charge_landing_ttl != 0 && charge_landing_buffer != 0;
        if (!buffered) {
            if (!stick(actor)) return false;
            if (!(pressed & HUNTER_B)) return false;
        }
        enum Move dir = buffered ? (enum Move)charge_landing_buffer :
            dash_direction(actor, input_direction(actor));
        if (dir == DASH_F) {
            if (action == 47 || buffered) {
                if (buffered) {
                    charge_landing_buffer = 0;
                    charge_landing_ttl = 0;
                    forge_log(1, "[rise-lance] post-jump buffered input: dir=%u action=%u motion=0x%x",
                        (unsigned)dir, action, (unsigned)FIELD(uint16_t, actor, MOTION));
                }
                /* After a jump without an aerial attack GU returns to the charge
                 * loop as action 47 (motion 0x566).  B+forward there would end
                 * the charge (action 5), so request the native jump start (42)
                 * explicitly to allow another jump. */
                forge_log(1, "[rise-lance] post-jump charge rejump: action=%u motion=0x%x",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION));
                charge_air_actor = actor;
                charge_air_ttl = 180;
                native_action(actor, 16, 42, 0);
                return true;
            }
            return false;
        }
        if (buffered) {
            charge_landing_buffer = 0;
            charge_landing_ttl = 0;
            forge_log(1, "[rise-lance] post-jump buffered input: dir=%u action=%u motion=0x%x",
                (unsigned)dir, action, (unsigned)FIELD(uint16_t, actor, MOTION));
        }
        unsigned next = dir == DASH_B ? M_RUN_TURN : dir == DASH_L ? M_RUN_LEFT : M_RUN_RIGHT;
        if (next == M_RUN_TURN) {
            uint16_t heading = FIELD(uint16_t, actor, HEADING);
            uint16_t turned = (uint16_t)(heading + 0x8000u);
            face(actor, turned);
            forge_log(1, "[rise-lance] charge turn start: heading %u -> %u",
                (unsigned)heading, (unsigned)turned);
        }
        /* On the 180-degree turn the heading flips on this frame.  Blending
         * the previous dash pose with the new clip would blend across that
         * 180-degree flip (it reads as a snap).  The compensated turn clip's
         * frame 0 already has the old visual orientation, so start it without
         * a cross-fade; the side turns keep their normal blend. */
        unsigned blend = next == M_RUN_TURN ? 0u : LANCE_TRANSITION_BLEND;
        if (!play_lance_motion(actor, next, 0.f, 1.f, blend)) return false;
        FIELD(uint8_t, actor, HIT_ENABLE) = 0;
        return true;
    }
    if (slot != M_RUN_LEFT && slot != M_RUN_RIGHT && slot != M_RUN_TURN) return false;
    unsigned end = slot == M_RUN_TURN ? F_RUN_TURN : slot == M_RUN_LEFT ? F_RUN_LEFT : F_RUN_RIGHT;
    stamina(actor, -.25f * FIELD(float, actor, 28));
    if (FIELD(float, actor, STAMINA) <= 0.f) {
        native_action(actor, 16, 5, 0);
    } else if (motion_ended(actor, FIELD(float, actor, MOTION_FRAME), end)) {
        /* M_RUN_TURN's final playable frame is F_RUN_TURN=58, while its
         * extra last key (frame 59) is the exact dash-loop pose.  Blend the
         * short remaining leg/torso difference instead of snapping at 102. */
        if (!play_lance_motion(actor, 102, 0.f, 1.f, LANCE_TRANSITION_BLEND))
            native_action(actor, 16, 5, 0);
    }
    return true;
}

static bool charge_jump_landing_follow(Word actor, enum Input input,
    uint16_t heading, bool directed, float frame)
{
    if (input == WAIT) return false;
    /* 2.0.220: LAND_THRUST's normal follow node is the single cancel timing
     * for every landing follow (attacks, hop/evade, guard, shield tackle,
     * levelling step, human cart, sweep, sheathe, ...).  The landing event at
     * F12 only records the pre-input; nothing executes early. */
    if (frame < (float)LAND_THRUST_FOLLOW_FRAME) return false;
    if (!preview_actor(actor) || !landed(actor) || menu_owns_input() ||
        (FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL)) return false;
    if (FIELD(uint16_t, actor, ACTION_GROUP) != 16 ||
        FIELD(uint16_t, actor, MOTION) != 0x595 ||
        !charge_jump_landing_done) return false;
        forge_log(1, "[rise-lance] charge jump landing follow: input=%u frame=%.1f action=%u motion=0x%x",
            (unsigned)input, (double)frame,
        (unsigned)FIELD(uint16_t, actor, ACTION_NO),
        (unsigned)FIELD(uint16_t, actor, MOTION));
    ground.count = 0;
    ground.move = NONE;
    ground.buffered = input;
    ground.direction = heading;
    ground.directed = directed;
    return follow_move(actor, input);
}

static bool guard_follow_now(Word actor, enum Input input, uint16_t direction, bool directed)
{
    ground.actor = 0;
    ground.move = NONE;
    ground.count = 0;
    ground.buffered = input;
    ground.direction = direction;
    ground.directed = directed;
    return follow_move(actor, input);
}

static Word lance_weapon(Word actor, Word b, Word c, Word d)
{
    if (charge_jump_ttl && --charge_jump_ttl == 0) charge_jump_actor = 0;
    if (charge_landing_ttl && --charge_landing_ttl == 0) charge_landing_buffer = 0;
    if (charge_air_ttl && --charge_air_ttl == 0) charge_air_actor = 0;
    if (finisher_watch_ttl && --finisher_watch_ttl == 0) finisher_watch_actor = 0;
    if (charge_chord_ttl && --charge_chord_ttl == 0) charge_chord_actor = 0;
    if (terrain_drop_ttl && --terrain_drop_ttl == 0) terrain_drop_actor = 0;
    if (climb_hop_buffer_ttl && --climb_hop_buffer_ttl == 0)
        climb_hop_buffer_actor = 0;
    if (guard_return_actor == actor) {
        unsigned guard_return_group = FIELD(uint16_t, actor, ACTION_GROUP);
        if (guard_return_group != 16 && guard_return_group != 32) {
            guard_return_actor = 0;
            guard_return_ttl = 0;
        }
    }
    if (charge_chord_actor == actor && charge_chord_ttl &&
        FIELD(uint16_t, actor, ACTION_GROUP) != 32) {
        charge_chord_actor = 0;
        charge_chord_ttl = 0;
    }
    if (charge_landing_ttl) {
        unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned action = FIELD(uint16_t, actor, ACTION_NO);
        unsigned motion = FIELD(uint16_t, actor, MOTION);
        bool relevant = group == 16 &&
            ((motion == 0x59a && (action == 62 || action == 47)) ||
             (motion == 0x566 && (action == 3 || action == 47)));
        if (!relevant) {
            charge_landing_buffer = 0;
            charge_landing_ttl = 0;
        }
    }
    if (step_guard_update(actor)) return 0;
    if (native_guard_step_follow_update(actor)) return 0;
    /* 2.0.198: the native absolute arts (group 0x4000, action 1/2) normally
     * play to the end before the hunter can draw.  Let a fresh X press during
     * the last two thirds of the authored motion cancel straight into the
     * draw attack (16:11).  X is the draw-attack button, so a fresh edge is
     * required rather than buffering the art-activation face press. */
    if (preview_actor(actor) && !menu_owns_input()) {
        unsigned absolute_group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned absolute_action = FIELD(uint16_t, actor, ACTION_NO);
        if (absolute_group == 0x4000 && absolute_art(absolute_action) &&
            (absolute_draw_actor == actor ||
             ((FIELD(uint16_t, actor, BUTTONS_HELD) |
               FIELD(uint16_t, actor, BUTTONS_PRESSED)) & HUNTER_X))) {
            unsigned absolute_total = native_motion_total(actor);
            unsigned absolute_open = absolute_art_cancel_open(absolute_total);
            float absolute_frame = FIELD(float, actor, MOTION_FRAME);
            if (absolute_frame >= (float)absolute_open) {
                uint16_t absolute_aim = absolute_art_aim(actor, absolute_draw_heading);
                if (absolute_aim) face(actor, absolute_aim);
                forge_log(1, "[rise-lance] absolute art -> draw attack: action=%u motion=0x%x frame=%.1f total=%u open=%u",
                    absolute_action, (unsigned)FIELD(uint16_t, actor, MOTION),
                    absolute_frame, absolute_total, absolute_open);
                forge_log(1, "[rise-lance] absolute art draw aim: dir=%u stick=%u",
                    (unsigned)absolute_aim, stick(actor) ? 1u : 0u);
                absolute_draw_actor = 0;
                absolute_guard_actor = 0;
                clear_ground(actor);
                draw_attack_queue_actor = 0;
                draw_attack_queue_input = WAIT;
                FIELD(uint8_t, actor, DRAWN) |= 1;
                native_action(actor, 16, 11, 0);
                return 0;
            }
        }
    }
    /* 2.0.191: early B pre-input for the climb recovery and its follow-up
     * strong thrust.  The engine does not always request 1/55 or 1/56 when
     * B was tapped before its F34 window, so remember the press ourselves
     * and release a combo-state hop at the native follow node (or on the
     * short 0x501 / idle tail if the engine transitions without a request).
     * 2.0.195: the same pending press now survives the whole follow-up
     * strong-thrust chain (group1 actions 13/56/58), so B pressed after the
     * thrust during that chain still becomes a combo-direction hop at idle /
     * its native 55/56 request instead of resetting to a free hop. */
    {
        unsigned climb_group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned climb_action = FIELD(uint16_t, actor, ACTION_NO);
        unsigned climb_motion = FIELD(uint16_t, actor, MOTION);
        bool climb_phase_recovery = climb_group == 16 && climb_action == 87;
        bool climb_strong_chain = climb_group == 1 &&
            (climb_action == 13 || climb_action == 56 || climb_action == 58);
        bool climb_recovery = climb_phase_recovery || climb_strong_chain;
        bool climb_idle = (climb_group == 16 || climb_group == 1 || climb_group == 2) &&
            climb_action == 0;
        bool climb_hop_allowed = !menu_owns_input() && !ground_active(actor) &&
            FIELD(float, actor, STAMINA) > 0.f;
        if (climb_hop_buffer_actor == actor &&
            (!(climb_recovery || climb_idle) || !climb_hop_allowed)) {
            climb_hop_buffer_actor = 0;
            climb_hop_buffer_ttl = 0;
        }
        if (climb_recovery && climb_hop_allowed &&
            ((FIELD(uint16_t, actor, BUTTONS_HELD) |
              FIELD(uint16_t, actor, BUTTONS_PRESSED)) & HUNTER_B)) {
            if (climb_hop_buffer_actor != actor) {
                climb_hop_buffer_ttl = 240;
                bool directed = stick(actor);
                climb_hop_directed = directed;
                climb_hop_direction = directed ? input_direction(actor) :
                    FIELD(uint16_t, actor, HEADING);
            }
            climb_hop_buffer_actor = actor;
        }
        if (climb_hop_buffer_actor == actor && climb_hop_buffer_ttl &&
            (climb_recovery || climb_idle) && climb_hop_allowed) {
            float climb_frame = FIELD(float, actor, MOTION_FRAME);
            bool ready = climb_idle ||
                (climb_phase_recovery &&
                 ((climb_motion == 0x569 &&
                   climb_frame >= (float)CLIMB_RECOVERY_HOP_FRAME) ||
                  climb_motion == 0x501));
            if (ready) {
                bool directed = climb_hop_directed;
                uint16_t target = climb_hop_direction;
                uint16_t facing = FIELD(uint16_t, actor, HEADING);
                enum Move hop = hop_direction(actor, directed, target, true);
                if (hop == HOP_F) face(actor, target);
                forge_log(1, "[rise-lance] climb recovery hop (buffered): stick=%u heading=%u move=%u frame=%.1f motion=0x%x",
                    (unsigned)target, (unsigned)facing, (unsigned)hop,
                    climb_frame, climb_motion);
                climb_hop_buffer_actor = 0;
                climb_hop_buffer_ttl = 0;
                if (begin_move(actor, hop, 1, 6)) return 0;
            }
        }
    }
    steer_charge_jump(actor);
    steer_charge_thrust(actor);
    /* 2.0.162: do not use a guessed frame number to start the climb.  The
     * custom step carries real root motion, so measure its forward speed
     * along the move direction every frame.  Log101 showed a free hop
     * accelerating to about 10 units/frame; when it meets the step, forward
     * speed collapses below 1 unit/frame while sideways slide can remain.
     * Once the step has moved (armed), require two consecutive frames below
     * max(1.5, 20% of its peak forward speed) while a real ledge is ahead.
     * 2.0.164: only HOP_F does this, and only while the stick is being held
     * at the moment of the speed drop.  With no stick the hop is left
     * completely intact (no handoff, no climb).  One decision is latched per
     * hop so releasing the stick cannot change a normal hop halfway.
     * 2.0.167: a monster-body push is recorded for diagnostics but no longer
     * vetoes the hop.  A monster-only slowdown has no high step ahead and
     * cannot pass the probe; a real 50..260 step still hands off even if a
     * monster was touching the hunter at the start of the hop.
     * 2.0.166: revert the 2.0.165 finish_move handoff (it resumed the old
     * motion0x569 and triggered attack1/56).  Send the native 137/138 0xc
     * handoff as in the validated 2.0.164 path; the engine still issues the
     * sustained field request and chooses the real motion. */
    if (ground_active(actor) && in_carrier(actor) && is_climb_step_move(ground.move) &&
        FIELD(uint8_t, actor, PHYSICS_MODE) == 0 &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16) {
        float step_frame = FIELD(float, actor, MOTION_FRAME);
        if (step_frame != ground.step_frame) {
            float x = FIELD(float, actor, POSITION_X);
            float z = FIELD(float, actor, POSITION_Z);
            float dx = x - ground.step_x;
            float dz = z - ground.step_z;
            float forward = dx * lance_sine(ground.step_direction) +
                dz * lance_sine((uint16_t)(ground.step_direction + 0x4000u));
            float travel2 = dx * dx + dz * dz;
            ground.step_x = x;
            ground.step_z = z;
            ground.step_frame = step_frame;
            ground.step_forward = forward;
            /* 2.0.173: log111's first forward hop was already against the
             * step.  Its forward displacement stayed below 1.5/frame while
             * the collision slid the hunter sideways (about 1.7/frame), so
             * the old forward-only arm never opened the detector.  Arm on
             * meaningful total horizontal travel as well; the slow-forward
             * test and the real 50..260 ledge probe still decide whether
             * this is a step, and an open-ground hop still behaves as before. */
            /* 2.0.224: log146's last hops were blocked in place: every frame
             * moved less than the old 1.5 travel-arm threshold, so the step
             * probe never ran and only walking-up after the hop requested
             * native 137.  For a hop, arm at the same F10 node used by the
             * slow-frame gate even when the hunter cannot move at all. */
            if (forward > 1.5f || travel2 > 2.25f ||
                (is_hop(ground.move) &&
                 step_frame >= (float)HOP_STEP_CLIMB_ARM_FRAME))
                ground.step_armed = true;
            if (forward > ground.step_peak) ground.step_peak = forward;
            float slow_limit = ground.step_peak * .2f;
            if (slow_limit < 1.5f) slow_limit = 1.5f;
            if (ground.step_armed &&
                (!is_hop(ground.move) ||
                 step_frame >= (float)HOP_STEP_CLIMB_ARM_FRAME) &&
                forward < slow_limit) {
                if (ground.step_slow < 255) ++ground.step_slow;
            } else if (ground.step_armed) {
                ground.step_slow = 0;
            }
        }
        if (ground.step_armed && ground.step_slow >= 2 && !ground.step_skip) {
            if (!stick(actor)) {
                ground.step_skip = true;
                forge_log(1, "[rise-lance] step climb skipped, no stick: move=%u frame=%.1f speed=%.2f peak=%.2f",
                    (unsigned)ground.move, (double)step_frame,
                    (double)ground.step_forward, (double)ground.step_peak);
            } else {
                uint16_t ledge_direction = ground.step_direction;
                uint16_t stick_direction = input_direction(actor);
                int stick_delta = (int16_t)(stick_direction - ledge_direction);
                if (stick_delta < 0) stick_delta = -stick_delta;
                if (stick_delta > (int)STEP_CLIMB_STICK_ARC) {
                    ground.step_skip = true;
                    forge_log(1, "[rise-lance] step climb skipped, stick not toward step: move=%u step_dir=%u stick_dir=%u diff=%d frame=%.1f speed=%.2f peak=%.2f",
                        (unsigned)ground.move, (unsigned)ledge_direction,
                        (unsigned)stick_direction, stick_delta,
                        (double)step_frame, (double)ground.step_forward,
                        (double)ground.step_peak);
                } else {
                float ledge_height = 0.f, ledge_distance = 0.f;
                if (probe_high_step_ahead(actor, ledge_direction, &ledge_height,
                          &ledge_distance)) {
                    unsigned ledge_move = ground.move;
                    float ledge_rise = ledge_height - FIELD(float, actor, POSITION_Y);
                    bool native_step_started = false;
                    /* 2.0.254: shield dash/tackle must use the native shield
                     * guard-advance step-up even when the step is only reached
                     * mid-dash.  The old group1/137/138 ledge handoff is now
                     * reserved for hops / ordinary movement. */
                    if (ledge_move == DASH_F || ledge_move == TACKLE) {
                        enum Move step_kind = ledge_move == TACKLE ? TACKLE : DASH_F;
                        if (native_guard_step_begin(actor, ledge_direction, 22u, 0,
                                                    step_kind)) {
                            forge_log(1, "[rise-lance] guard dash mid-step -> native guard advance: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f",
                                (unsigned)ledge_move, (unsigned)ledge_direction,
                                (double)ledge_rise, (double)ledge_distance,
                                (double)step_frame);
                            native_step_started = true;
                        } else {
                            forge_log(1, "[rise-lance] guard dash mid-step native start failed, old climb fallback: move=%u dir=%u height=%.1f dist=%.1f",
                                (unsigned)ledge_move, (unsigned)ledge_direction,
                                (double)ledge_rise, (double)ledge_distance);
                        }
                    }
                    if (!native_step_started) {
                    unsigned climb_action = ledge_rise > 200.f ? 138u : 137u;
                    face(actor, ledge_direction);
                    if (ledge_move == HOP_F) ground.hop_heading = ledge_direction;
                    forge_log(1, "[rise-lance] high step ahead: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f speed=%.2f peak=%.2f action=%u param=0xc",
                        (unsigned)ledge_move, (unsigned)ledge_direction,
                        (double)ledge_rise, (double)ledge_distance,
                        (double)step_frame, (double)ground.step_forward,
                        (double)ground.step_peak, climb_action);
                    if (ledge_move == DASH_F || ledge_move == TACKLE) {
                        /* 2.0.168: shield tackle/guard dash keep ZR+X held.
                         * Drop the synthetic guard-chord edge and queued guard
                         * follow-up so the handoff cannot restart the tackle
                         * or fall straight back into the guard loop. */
                        guard_chord_pending = 0;
                        guard_chord_grace = 0;
                        guard_queue_actor = 0;
                        guard_queue_input = WAIT;
                        charge_chord_actor = 0;
                        charge_chord_ttl = 0;
                        guard_return_actor = 0;
                        guard_return_ttl = 0;
                        step_guard_hold_actor = actor;
                        step_guard_climb_actor = 0;
                        step_guard_unmask_actor = 0;
                        forge_log(1, "[rise-lance] step handoff cleared guard chord: move=%u",
                            (unsigned)ledge_move);
                        forge_log(1, "[rise-lance] step handoff suppresses ZR re-press: move=%u",
                            (unsigned)ledge_move);
                        forge_log(1, "[rise-lance] step handoff masks ZR guard until release: move=%u",
                            (unsigned)ledge_move);
                    }
                    native_action(actor, 1, climb_action, 0xc);
                    unsigned after_group = FIELD(uint16_t, actor, ACTION_GROUP);
                    unsigned after_action = FIELD(uint16_t, actor, ACTION_NO);
                    unsigned after_motion = FIELD(uint16_t, actor, MOTION);
                    bool sustained = after_group == 1 && after_action == climb_action &&
                        ((climb_action == 137 && after_motion == 0x53d) ||
                         (climb_action == 138 && after_motion == 0x79));
                    if (sustained) {
                        forge_log(1, "[rise-lance] native ledge climb accepted: move=%u height=%.1f dist=%.1f action=%u -> state=%u/%u motion=0x%x",
                            (unsigned)ledge_move, (double)ledge_rise,
                            (double)ledge_distance, climb_action, after_group,
                            after_action, after_motion);
                    } else if (after_group == 1 && after_action == climb_action) {
                        forge_log(1, "[rise-lance] native ledge climb handoff: move=%u height=%.1f dist=%.1f action=%u -> state=%u/%u motion=0x%x",
                            (unsigned)ledge_move, (double)ledge_rise,
                            (double)ledge_distance, climb_action, after_group,
                            after_action, after_motion);
                    } else {
                        forge_log(1, "[rise-lance] native ledge climb rejected: move=%u height=%.1f dist=%.1f action=%u state=%u/%u motion=0x%x",
                            (unsigned)ledge_move, (double)ledge_rise,
                            (double)ledge_distance, climb_action, after_group,
                            after_action, after_motion);
                    }
                    ground.step_skip = true;
                    if (ground_active(actor)) clear_ground(actor);
                    }
                } else {
                    if (ground.step_slow == 2) {
                    if (ground.step_monster_push) {
                        forge_log(1, "[rise-lance] step slowed, monster push but no high step ahead: move=%u dir=%u frame=%.1f speed=%.2f peak=%.2f",
                            (unsigned)ground.move, (unsigned)ledge_direction,
                            (double)step_frame, (double)ground.step_forward,
                            (double)ground.step_peak);
                    } else {
                        forge_log(1, "[rise-lance] step slowed, no high step ahead: move=%u dir=%u frame=%.1f speed=%.2f peak=%.2f",
                            (unsigned)ground.move, (unsigned)ledge_direction,
                            (double)step_frame, (double)ground.step_forward,
                            (double)ground.step_peak);
                    }
                    float candidate_height = 0.f, candidate_distance = 0.f;
                    if (probe_surface_candidate(actor, ledge_direction,
                                                &candidate_height, &candidate_distance)) {
                        forge_log(1, "[rise-lance] step slowed candidate: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f",
                            (unsigned)ground.move, (unsigned)ledge_direction,
                            (double)(candidate_height - FIELD(float, actor, POSITION_Y)),
                            (double)candidate_distance, (double)step_frame);
                    } else {
                        forge_log(1, "[rise-lance] step slowed candidate: none move=%u dir=%u frame=%.1f",
                            (unsigned)ground.move, (unsigned)ledge_direction,
                            (double)step_frame);
                    }
                    }
                    if (is_hop(ground.move)) {
                        float cliff_drop = 0.f, cliff_distance = 0.f;
                        if (probe_cliff_ahead(actor, ledge_direction, &cliff_drop,
                                               &cliff_distance)) {
                            face(actor, ledge_direction);
                            forge_log(1, "[rise-lance] cliff ahead -> action38: move=%u dir=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f",
                                (unsigned)ground.move, (unsigned)ledge_direction,
                                (double)cliff_drop, (double)cliff_distance,
                                (double)step_frame,
                                (double)FIELD(float, actor, POSITION_Y));
                            ground.step_skip = true;
                            if (ground_active(actor)) clear_ground(actor);
                            FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
                            native_action(actor, 16, 38, 0);
                            return 0;
                        }
                    }
                }
                }
            }
        }
    }
    /* 2.0.149: log90 showed shield tackle/guard dash dropping off a step
     * natively requesting 16:38 and then 16:86 (0x56, the jump thrust).
     * A free hop had been snapped back or restored to its own motion instead,
     * so it never entered that native chain.  Real downward steps now request
     * the same native jump (action38) before the fall is drawn; GU then enters
     * its native aerial thrust on X/A and our LAND_THRUST following logic
     * still handles the landing.  Small slopes up to 30u keep the custom
     * movement, and upward steps still use the existing snap.
     * 2.0.174: backsteps HOP_B/HOP_LONG are excluded from this native
     * down-step jump entirely.  The user does not want a backstep off a step
     * to launch airborne; forward and side hops retain the action38 jump. */
    if (ground_active(actor) && in_carrier(actor) && is_step_move(ground.move) &&
        !is_backstep_hop(ground.move) &&
        FIELD(uint8_t, actor, PHYSICS_MODE) == 2 &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16) {
        unsigned step_action = FIELD(uint16_t, actor, ACTION_NO);
        unsigned step_motion = FIELD(uint16_t, actor, MOTION);
        if (is_hop(ground.move)) {
            uint16_t from_heading = FIELD(uint16_t, actor, HEADING);
            uint16_t jump_heading = hop_step_facing(ground.move, ground.hop_heading);
            if (jump_heading != from_heading) {
                face(actor, jump_heading);
                ground.hop_heading = jump_heading;
                forge_log(1, "[rise-lance] hop step facing: move=%u %u -> %u",
                    (unsigned)ground.move, (unsigned)from_heading,
                    (unsigned)jump_heading);
            }
        } else if (is_swap_evade(ground.move)) {
            /* 2.0.172: a swap-evade down-step jump must leave along the
             * SWAP_EVADE clip's actual movement direction, not continue in
             * the pre-hop facing (which landed back on the step). */
            uint16_t from_heading = FIELD(uint16_t, actor, HEADING);
            uint16_t jump_heading = swap_evade_move_heading(
                ground.move, ground.swap_evade_heading);
            if (jump_heading != from_heading) {
                face(actor, jump_heading);
                forge_log(1, "[rise-lance] swap evade step facing: move=%u %u -> %u",
                    (unsigned)ground.move, (unsigned)from_heading,
                    (unsigned)jump_heading);
            }
        }
        /* >30u downward steps are no longer snapped, so any step move that
         * is airborne at this point is falling off a real step.  Request the
         * same native jump shield tackle uses, even before 0x56b appears. */
        if (step_action != 38 && step_action != LANCE_JUMP_THRUST) {
            forge_log(1, "[rise-lance] native step jump request: move=%u action=%u motion=0x%x y=%.1f floor=%.1f",
                (unsigned)ground.move, step_action, step_motion,
                (double)FIELD(float, actor, POSITION_Y),
                (double)FIELD(float, actor, FLOOR_Y));
            native_action(actor, 16, 38, 0);
        }
    }
    /* 2.0.175: the user asked for Draw Attack (16:11) to take the same
     * down-step airborne as the custom movement/LEAP.  A landed draw attack
     * that leaves a >30-unit ledge is physics2 with a downward velocity;
     * request action38 before the game turns it into its ordinary air/drop
     * chain.  Only the draw-attack motions are considered, so a knock-up or
     * an unrelated 16:11 state is left alone. */
    if (preview_actor(actor) && in_carrier(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        FIELD(uint16_t, actor, ACTION_NO) == 11 &&
        FIELD(uint8_t, actor, PHYSICS_MODE) == 2 &&
        FIELD(float, actor, VELOCITY + 4) <= 0.f) {
        unsigned draw_attack_motion = FIELD(uint16_t, actor, MOTION);
        if (draw_attack_motion == 0x582 || draw_attack_motion == 0x569 ||
            draw_attack_motion == 0x501) {
            float draw_target = 0.f, draw_diff = 0.f;
            if (probe_step_floor(actor, &draw_target, &draw_diff) &&
                FIELD(float, actor, POSITION_Y) - draw_target > 30.f) {
                forge_log(1, "[rise-lance] draw attack downstep jump request: action=%u motion=0x%x y=%.1f floor=%.1f drop=%.1f",
                    (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                    draw_attack_motion,
                    (double)FIELD(float, actor, POSITION_Y),
                    (double)draw_target,
                    (double)(FIELD(float, actor, POSITION_Y) - draw_target));
                draw_attack_queue_actor = 0;
                draw_attack_queue_input = WAIT;
                native_action(actor, 16, 38, 0);
                return 0;
            }
        }
    }
    trace_lance_state(actor);
    try_begin_scroll_swap(actor);
    /* Draw attack (16:11): accept every follow-up from DRAW_ATTACK_INPUT_FRAME
     * (frame 34, 16 frames before release) instead of accepting from frame 0
     * and holding the input for the whole attack.  Release it through the same
     * draw_attack_recovery() gate used by the scroll swap: frame 50 of the
     * attack clip (after its frame-49 hit), immediately in recovery. */
    unsigned draw_group = FIELD(uint16_t, actor, ACTION_GROUP);
    unsigned draw_action = FIELD(uint16_t, actor, ACTION_NO);
    bool in_draw_attack = preview_actor(actor) && draw_group == 16 &&
        draw_action == 11 && (FIELD(uint8_t, actor, DRAWN) & 1);
    if (in_draw_attack) {
        bool starting = draw_attack_queue_actor != actor;
        if (starting)
            draw_attack_queue_input = WAIT;
        draw_attack_queue_actor = actor;
        float draw_frame = FIELD(float, actor, MOTION_FRAME);
        bool draw_input_open = draw_frame >= (float)DRAW_ATTACK_INPUT_FRAME ||
            draw_attack_recovery(actor, draw_group, draw_action, draw_frame);
        if (!menu_owns_input()) {
            if (!starting && draw_input_open) {
                enum Input input = read_input(FIELD(uint16_t, actor, BUTTONS_HELD),
                                              FIELD(uint16_t, actor, BUTTONS_PRESSED),
                                              guard_button(), stick(actor));
                if (follow_attack_input(input)) {
                    if (draw_attack_queue_input != input)
                        forge_log(1, "[rise-lance] draw attack follow queued: input=%u frame=%.1f motion=0x%x",
                            (unsigned)input, draw_frame,
                            (unsigned)FIELD(uint16_t, actor, MOTION));
                    draw_attack_queue_input = input;
                }
            }
            if (draw_attack_queue_input != WAIT &&
                draw_attack_recovery(actor, draw_group, draw_action, draw_frame)) {
                enum Input next = draw_attack_queue_input;
                draw_attack_queue_input = WAIT;
                forge_log(1, "[rise-lance] draw attack follow: input=%u frame=%.1f motion=0x%x",
                    (unsigned)next, draw_frame,
                    (unsigned)FIELD(uint16_t, actor, MOTION));
                ground.count = 0;
                remember_input(actor, next);
                if (follow_move(actor, next)) return 0;
            }
        } else {
            draw_attack_queue_input = WAIT;
        }
    } else if (draw_attack_queue_actor == actor) {
        draw_attack_queue_actor = 0;
        draw_attack_queue_input = WAIT;
    }
    if (charge_step(actor)) return 0;
    /* The pure-jump landing uses GU slot 154 (motion 0x59a, 41 frames) in
     * action 62/47.  Speed the same clip up 2x instead of cutting it: GU still
     * reaches its own motion-end transition into action 47 / 0x566, so the
     * landing -> charge blend stays connected. */
    if (FIELD(uint16_t, actor, MOTION) != 0x59a) {
        charge_landing_fast = false;
    } else if (!charge_landing_fast && landed(actor) && !ground_active(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
        (FIELD(uint16_t, actor, ACTION_NO) == 62 || FIELD(uint16_t, actor, ACTION_NO) == 47)) {
        charge_landing_fast = true;
        forge_log(1, "[rise-lance] charge jump landing fast: action=%u motion=0x59a speed=2.0",
            (unsigned)FIELD(uint16_t, actor, ACTION_NO));
        play_lance_motion(actor, 154, 0.f, 2.0f, 0);
    }
    // GU 149 carries MOT 131. Keep the native aerial collision until touchdown.
    if (FIELD(uint16_t, actor, MOTION) == 0x595 && FIELD(float, actor, MOTION_FRAME) >= 12.f && landed(actor) &&
        FIELD(uint16_t, actor, ACTION_GROUP) == 16 && !ground_active(actor)) {
        float frame = FIELD(float, actor, MOTION_FRAME);
        if (!charge_jump_landing_done) {
            charge_jump_landing_done = true;
            if (charge_jump_attacked) {
                /* 2.0.206 (log135): one aerial thrust only.  Do not start a
                 * second LAND_THRUST automatically after touchdown, and do
                 * not carry an in-air mashed X/A into another attack. */
                forge_log(1, "[rise-lance] charge jump landing: attack -> no extra landing thrust frame=%.1f", frame);
                charge_jump_attacked = false;
                /* 2.0.220: keep every queued follow through touchdown; all
                 * inputs are consumed uniformly at LAND_THRUST_FOLLOW_FRAME
                 * (32) below.  The automatic second LAND_THRUST stays gone. */
                charge_jump_mute_sound_actor = actor;
                charge_jump_mute_sound_ttl = 90;
            } else {
                /* Pure jump landing (no aerial attack): Rise returns to the
                 * dash loop, so leave the native landing alone and let GU
                 * resume the charge for another turn / jump. */
                forge_log(1, "[rise-lance] charge jump landing: no attack -> dash loop frame=%.1f", frame);
                charge_jump_follow = WAIT;
            }
        }
        if (charge_jump_follow != WAIT) {
            if (charge_jump_landing_follow(actor, charge_jump_follow,
                    charge_jump_follow_direction, charge_jump_follow_directed,
                    frame)) {
                charge_jump_follow = WAIT;
                charge_jump_follow_direction = 0;
                charge_jump_follow_directed = false;
                /* The auto ground-thrust clip was replaced by the chosen
                 * landing follow, so its deferred weapon-sound mute must not
                 * silence that follow. */
                charge_jump_mute_sound_actor = 0;
                charge_jump_mute_sound_ttl = 0;
                return 0;
            }
        }
    }
    static Word finishing_actor;
    static enum Input queued;
    static float finishing_frame;
    bool finish_main = charge_finish_main(actor);
    bool finish_recovery = charge_finish_recovery(actor);
    if (finish_main) {
        float frame = FIELD(float, actor, MOTION_FRAME);
        bool starting = actor != finishing_actor || frame < finishing_frame;
        if (starting) queued = WAIT;
        finishing_actor = actor;
        finishing_frame = frame;
        finisher_watch_actor = actor;
        finisher_watch_ttl = 120;
        /* 2.0.115: same F14 input gate as SHIELD_THRUST.  Start remembering
         * follow-ups at frame 14 (after the initiating X/A edge has cleared)
         * and still release them at frame 44.  Hitstop at the finisher's
         * impact froze the motion frame, so a press made while the hit was
         * held before frame 28 was dropped.  Frames 0-13 remain ignored so
         * the press that started the finisher is not mistaken for a second
         * thrust. */
        if (!menu_owns_input()) {
            unsigned guard = guard_button();
            enum Input input = read_input(FIELD(uint16_t, actor, BUTTONS_HELD),
                                          FIELD(uint16_t, actor, BUTTONS_PRESSED), guard, stick(actor));
            /* 2.0.62 custom extension (MHGU does not allow this): the human
             * cart may follow the finisher too.  read_input already chose
             * Dash for the original-dash book and Shield Charge for the
             * shield-charge book, so this always starts the current book's
             * move.  It still waits for the shortened follow-up window. */
            if (frame >= (float)CHARGE_FINISH_INPUT_FRAME &&
                charge_finish_follow_input(input)) {
                if (queued != input)
                    forge_log(1, "[rise-lance] charge finish queued: input=%u frame=%.1f",
                        (unsigned)input, frame);
                queued = input;
            }
        } else {
            queued = WAIT;
        }
        if (frame >= (float)CHARGE_FINISH_FOLLOW_FRAME && queued != WAIT) {
            enum Input next = queued;
            queued = WAIT;
            forge_log(1, "[rise-lance] charge finish follow: input=%u frame=%.1f",
                (unsigned)next, frame);
            ground.count = 0;
            remember_input(actor, next);
            if (follow_move(actor, next)) return 0;
        }
        if (frame >= (float)CHARGE_FINISH_FOLLOW_FRAME &&
            charge_finish_art(actor, false)) return 0;
    } else if (finish_recovery) {
        /* The finisher's second motion (action 6 / 0x501, then state 1 /
         * action 56 / 0x501) is its recovery.  Its cancel point has already
         * passed, so a valid follow-up now cancels it immediately instead
         * of waiting for the recovery clip to finish. */
        queued = WAIT;
        finishing_actor = 0;
        finishing_frame = 0.f;
        finisher_watch_actor = actor;
        finisher_watch_ttl = 120;
        if (!menu_owns_input()) {
            unsigned guard = guard_button();
            enum Input input = read_input(FIELD(uint16_t, actor, BUTTONS_HELD),
                                          FIELD(uint16_t, actor, BUTTONS_PRESSED), guard, stick(actor));
            /* The recovery already passed its cancel point, so a valid
             * follow-up (including the custom human cart continuation)
             * cancels it immediately. */
            if (charge_finish_follow_input(input)) {
                forge_log(1, "[rise-lance] charge finish recovery follow: input=%u frame=%.1f",
                    (unsigned)input, FIELD(float, actor, MOTION_FRAME));
                ground.count = 0;
                remember_input(actor, input);
                if (follow_move(actor, input)) return 0;
            }
        }
        if (charge_finish_art(actor, true)) return 0;
    } else if (actor == finishing_actor || actor == finisher_watch_actor) {
        finishing_actor = 0;
        queued = WAIT;
        finishing_frame = 0.f;
        if (actor == finisher_watch_actor) {
            finisher_watch_actor = 0;
            finisher_watch_ttl = 0;
        }
    }
    if (ground_active(actor)) {
        /* 2.0.197: log130 shows the engine can switch the hop action to its
         * idle tail before update_ground's empty-air branch runs, leaving
         * HOP_B/HOP_LONG hanging in the air until the clip ends.  Check the
         * near-floor support here as well, before the action/carrier gate
         * can reject update_ground, and start the natural fall at once. */
        if (is_backstep_hop(ground.move) && !probe_floor_near(actor)) {
            float floor = FIELD(float, actor, FLOOR_Y);
            float fall = FIELD(float, actor, POSITION_Y) - floor;
            forge_log(1, "[rise-lance] backstep no floor -> natural fall (empty air): move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f",
                (unsigned)ground.move, FIELD(float, actor, MOTION_FRAME),
                (double)FIELD(float, actor, POSITION_Y), (double)floor,
                (double)fall);
            backstep_edge_nudge(actor, ground.move, FIELD(float, actor, MOTION_FRAME),
                                BACKSTEP_EDGE_NUDGE_FIXED);
            clear_ground(actor);
            FIELD(uint8_t, actor, PHYSICS_MODE) = 2;
            native_action(actor, 4, 1, 0);
            return 0;
        }
        bool sky = ground.move >= SKY_UP && ground.move <= SKY_LAND;
        bool hop_air = is_hop(ground.move) && in_carrier(actor);
        if ((landed(actor) || hop_air || (sky && preview_actor(actor))) && in_carrier(actor) &&
            FIELD(uint16_t, actor, MOTION) == 0x500 + ground_motions[ground.move].slot) {
            update_ground(actor);
            return 0;
        }
        /* Physics can leave the floor before GU dispatches its air action. */
        if (FIELD(uint8_t, actor, PHYSICS_MODE) == 2 && guard_dash_active(actor))
            dash_air_actor = actor;
        clear_ground(actor);
    }
    if (try_dash_air_thrust(actor)) return 0;
    Word result = native_weapon(actor, b, c, d);
    steer_charge_thrust(actor);
    steer_charge_jump(actor);
    return result;
}

/* 2.0.246: keep the native normal-guard flag active during the whole native
 * guard state group (state 32), not only the steady hold/walk actions.  Live
 * logs showed roar (0x40:0x0c) landing during the raise (state32 action 0,
 * motion 0x505), and wind pressure (0x40:0x11, 0x40:0x03) landing during the
 * shield-lowering animation (state32 action 2, motion 0x507).  Those phases
 * did not have GUARD_FLAG, so the native hit check could not accept the guard.
 * Setting the flag here does not bypass angle, stamina, unblockable or Guard
 * Up checks; it only lets those native checks run during raise and lower. */
static Word native_guard_flag_actor;
static uint16_t native_guard_flag_logged_action = 0xffff;
static uint16_t native_guard_flag_logged_motion = 0xffff;

static void native_guard_enable_flag(Word actor)
{
    if (!actor || actor != bound_actor || !preview_actor(actor)) return;
    if (FIELD(uint16_t, actor, ACTION_GROUP) != 32) return;
    unsigned action = FIELD(uint16_t, actor, ACTION_NO);
    if (action > 7) return;
    if (!landed(actor)) return;
    if (!(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))
        FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
    native_guard_flag_actor = actor;
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    if (native_guard_flag_logged_action != action ||
        native_guard_flag_logged_motion != motion) {
        native_guard_flag_logged_action = (uint16_t)action;
        native_guard_flag_logged_motion = (uint16_t)motion;
        forge_log(1, "[rise-lance] native guard active: action=%u motion=0x%x frame=%.1f flags=0x%x",
            action, motion, FIELD(float, actor, MOTION_FRAME),
            (unsigned)FIELD(Word, actor, ACTION_FLAGS));
    }
}

static void native_guard_flag_maintain(Word actor)
{
    if (native_guard_flag_actor && native_guard_flag_actor != actor) {
        native_guard_flag_actor = 0;
        native_guard_flag_logged_action = 0xffff;
        native_guard_flag_logged_motion = 0xffff;
    }
    if (!actor) return;
    native_guard_step_maintain(actor);
    if (FIELD(uint16_t, actor, ACTION_GROUP) == 32) {
        native_guard_enable_flag(actor);
        return;
    }
    if (native_guard_flag_actor == actor && !ground_active(actor)) {
        if (FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG)
            FIELD(Word, actor, ACTION_FLAGS) &= ~GUARD_FLAG;
        native_guard_flag_actor = 0;
        native_guard_flag_logged_action = 0xffff;
        native_guard_flag_logged_motion = 0xffff;
    }
}

static Word lance_guard(Word actor, Word b, Word c, Word d)
{
    trace_lance_state(actor);
    native_guard_enable_flag(actor);
    if (native_guard_step_follow_update(actor)) return 0;
    /* 2.0.251: the native guard-advance step ends into state32 action2 with
     * the player's ZR already released.  A synthetic A held during the chain
     * left guard_queue_input=HIGH, and the release path fired it as an
     * unprompted HIGH attack.  Ignore stale queued/derived follow-ups while
     * the step is active or in its grace unless a fresh physical action
     * button arrived. */
    bool native_guard_step_stale_follow =
        native_guard_step_recent(actor) &&
        !native_guard_step_fresh_follow_press();
    if (native_guard_step_stale_follow && guard_queue_input != WAIT) {
        forge_log(1, "[rise-lance] guard step stale follow cleared: input=%u action=%u motion=0x%x raw_pressed=0x%x",
            (unsigned)guard_queue_input,
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION), raw_input_pressed);
        guard_queue_actor = 0;
        guard_queue_input = WAIT;
    }
    /* Scroll swap is available from the guard stance too, including while
     * ZR is released and the shield is lowering. */
    if (try_begin_scroll_swap(actor)) return 0;
    /* Hunter Arts can be used while guarding (and during guard recovery).
     * The native art key state is read after the ZL chord grace has replayed
     * the face; start the equipped art directly so releasing ZR and pressing
     * ZL+X/A does not fall through the native guard's narrower art window. */
    if (landed(actor) && !forge_graphics_isMenuOpen() &&
        (FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL)) {
        unsigned action = FIELD(uint16_t, actor, ACTION_NO);
        if (action <= 2) {
            unsigned slot = pressed_art(actor);
            if (slot < 2) {
                uint16_t direction = input_direction(actor);
                if (begin_lance_art(actor, slot, direction)) {
                    forge_log(1, "[rise-lance] guard art start: state=%u action=%u slot=%u",
                        (unsigned)FIELD(uint16_t, actor, ACTION_GROUP), action, slot);
                    return 0;
                }
            }
        }
    }
    if (landed(actor) && !menu_owns_input()) {
        unsigned held = FIELD(uint16_t, actor, BUTTONS_HELD);
        unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
        unsigned action = FIELD(uint16_t, actor, ACTION_NO);
        mask_zr_synthetic_faces(&held, &pressed);
        if (guard_blockstun_actor == actor) {
            if (action <= 1) {
                guard_blockstun_actor = 0;
                guard_blockstun_ttl = 0;
            }
        } else if (action == 5) {
            guard_blockstun_actor = actor;
            guard_blockstun_ttl = 100;
            forge_log(1, "[rise-lance] normal guard blockstun start: action=%u motion=0x%x frame=%.1f",
                action, (unsigned)FIELD(uint16_t, actor, MOTION),
                FIELD(float, actor, MOTION_FRAME));
        }
        bool guard_blockstun = guard_blockstun_actor == actor && guard_blockstun_ttl;
        if (guard_queue_actor != actor) {
            guard_queue_actor = actor;
            guard_queue_input = WAIT;
        }
        bool guard_zr_held = (held & guard_button()) != 0;
        if (whiff_reguard_ttl > 0.f) {
            whiff_reguard_ttl -= FIELD(float, actor, 28);
            if (whiff_reguard_ttl <= 0.f) {
                whiff_reguard_ttl = 0.f;
                whiff_reguard_actor = 0;
            }
        }
        /* 2.0.219: a fresh ZR tap just after a whiffed precise guard must be a
         * new precise guard even if the engine already entered guard action 6
         * (guard busy/walk transition).  This window is only created by the
         * whiff JUST handoff above, so ordinary blockstun keeps its 12-frame
         * guard_busy protection. */
        if (book_precise_guard[active_book] && guard_zr_held &&
            (pressed & guard_button()) && !(held & (HUNTER_X | HUNTER_A)) &&
            whiff_reguard_actor == actor && whiff_reguard_ttl > 0.f) {
            whiff_reguard_actor = 0;
            whiff_reguard_ttl = 0.f;
            guard_busy_actor = 0;
            guard_busy_age = 0;
            forge_log(1, "[rise-lance] whiff guard re-press during guard -> JUST: action=%u motion=0x%x",
                action, (unsigned)FIELD(uint16_t, actor, MOTION));
            return begin_guard(actor, 0);
        }
        /* 2.0.194: while the sheathed ZR draw-guard is still raising
         * (native state 32 action 7 etc.), force GUARD_FLAG on so an ordinary
         * guard book has defensive effect from the start of the animation,
         * not only after the draw-guard completes.  Precise-guard books still
         * convert to JUST once the native state becomes actionable below. */
        if (sheathed_guard_actor == actor && sheathed_guard_ttl && guard_zr_held &&
            !(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG)) {
            FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
            forge_log(1, "[rise-lance] sheathed draw guard active: action=%u motion=0x%x",
                action, (unsigned)FIELD(uint16_t, actor, MOTION));
        }
        /* 2.0.188: sheathed ZR reaches native guard state 32 (often 32:7/1)
         * via the R+X+A draw entry, bypassing lane_action->begin_guard.
         * 2.0.195: convert as soon as the draw-guard is in action 7 too, not
         * only after it reaches action<=1, so a precise-guard book never
         * visibly plays the ordinary draw-guard raise first.  Do not override
         * a guard-busy hit reaction or guard-return handoff. */
        if (sheathed_guard_actor == actor && sheathed_guard_ttl &&
            guard_zr_held && action <= 7 && guard_busy_actor != actor &&
            guard_return_actor != actor) {
            sheathed_guard_actor = 0;
            sheathed_guard_ttl = 0;
            if (book_precise_guard[active_book]) {
                /* 2.0.197: log130 showed JUST started from the native 32:7
                 * draw-guard leaving DRAWN=0, so after JUST finished the
                 * hunter was sheathed again (and the input hook kept
                 * injecting synthetic X/A faces on rapid ZR presses).  Mark
                 * the weapon drawn before switching to JUST. */
                FIELD(uint8_t, actor, DRAWN) |= 1;
                forge_log(1, "[rise-lance] sheathed guard -> precise guard: action=%u motion=0x%x",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION));
                return begin_guard(actor, 0);
            }
        }
        if (guard_return_actor == actor) {
            if (!guard_zr_held) {
                guard_return_actor = 0;
                guard_return_ttl = 0;
            } else if (action == 0 && !pressed && guard_queue_input == WAIT) {
                /* Skip the native guard-raise transition after a guard dash or
                 * shield tackle: go straight to the native guard hold loop. */
                forge_log(1, "[rise-lance] guard return -> native guard hold: action=%u motion=0x%x",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION));
                guard_return_ttl = 250;
                finish_move(actor, 32, 1);
                FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;
                forge_log(1, "[rise-lance] guard hold requested: state=%u action=%u motion=0x%x",
                    (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                    (unsigned)FIELD(uint16_t, actor, ACTION_NO),
                    (unsigned)FIELD(uint16_t, actor, MOTION));
                return 0;
            }
        }
        /* 2.0.198: a fresh ZR-only tap while the shield is lowering (or in
         * the guard loop) is the next precise guard.  ZR+X/A is left to the
         * normal guard-follow attack paths below. */
        if (book_precise_guard[active_book] && guard_zr_held &&
            (pressed & guard_button()) &&
            !(held & (HUNTER_X | HUNTER_A)) && action <= 2 &&
            guard_busy_actor != actor && guard_return_actor != actor) {
            forge_log(1, "[rise-lance] guard re-press -> whiff precise guard: action=%u motion=0x%x",
                action, (unsigned)FIELD(uint16_t, actor, MOTION));
            return begin_guard(actor, 0);
        }
        /* Releasing ZR keeps the native guard-lowering animation.  Recognized
         * attacks/evades/sheathe can still cancel it above, but moving the
         * stick or pressing unrelated buttons no longer drops the shield to
         * idle: log131 showed the hunter getting hit in that cancelled gap. */
        if (!guard_zr_held && !(held & HUNTER_ZL)) {
            enum Input guard_input = read_input(held, pressed, guard_button(), stick(actor));
            if (!native_guard_step_stale_follow &&
                (follow_attack_input(guard_input) ||
                 guard_input == INPUT_SHEATHE)) {
                guard_queue_input = guard_input;
                guard_queue_direction = input_direction(actor);
                guard_queue_directed = stick(actor);
            }
            if (native_guard_step_stale_follow) {
                if (guard_queue_input != WAIT ||
                    follow_attack_input(guard_input) ||
                    guard_input == INPUT_SHEATHE) {
                    forge_log(1, "[rise-lance] guard release follow suppressed after step: queued=%u input=%u action=%u motion=0x%x raw_pressed=0x%x",
                        (unsigned)guard_queue_input, (unsigned)guard_input,
                        action, (unsigned)FIELD(uint16_t, actor, MOTION),
                        raw_input_pressed);
                }
                guard_queue_actor = 0;
                guard_queue_input = WAIT;
            } else if (guard_queue_input != WAIT && !guard_blockstun) {
                enum Input next = guard_queue_input;
                uint16_t direction = guard_queue_direction;
                bool directed = guard_queue_directed;
                guard_queue_actor = 0;
                guard_queue_input = WAIT;
                forge_log(1, "[rise-lance] guard release cancel: input=%u action=%u motion=0x%x",
                    (unsigned)next, action, (unsigned)FIELD(uint16_t, actor, MOTION));
                if (guard_follow_now(actor, next, direction, directed)) return 0;
            }
            /* No recognized follow-up: keep the native guard-lowering
             * animation and its defensive frames. */
        }
        if (!guard_zr_held && !(held & HUNTER_ZL) && action <= 1) {
            /* 2.0.199: start the guard lowering immediately on ZR release
             * instead of waiting for the native guard-hold transition. */
            if (guard_release_started_actor != actor) {
                guard_release_started_actor = actor;
                forge_log(1, "[rise-lance] guard release start now: action=%u motion=0x%x",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION));
            }
            native_action(actor, 32, 2, 0);
        } else if (guard_zr_held && guard_release_started_actor == actor) {
            guard_release_started_actor = 0;
        }
        /* The authored action2 starts with motion 0x506 (a static hold)
         * before switching to 0x507 (the actual shield lowering).  Fast-forward
         * the static part so releasing ZR begins on the lowering animation. */
        if (!guard_zr_held && !(held & HUNTER_ZL) && action == 2 &&
            FIELD(uint16_t, actor, MOTION) == 0x506) {
            unsigned guard_total = native_motion_total(actor);
            if (guard_total > 1) {
                float guard_frame = FIELD(float, actor, MOTION_FRAME);
                if (guard_frame < (float)guard_total - 1.f) {
                    FIELD(float, actor, MOTION_FRAME) = (float)guard_total - 1.f;
                    if (guard_release_static_actor != actor) {
                        guard_release_static_actor = actor;
                        forge_log(1, "[rise-lance] guard release skip static: motion=0x%x frame=%.1f total=%u",
                            (unsigned)FIELD(uint16_t, actor, MOTION),
                            guard_frame, guard_total);
                    }
                }
            }
        } else if (guard_release_static_actor == actor) {
            guard_release_static_actor = 0;
        }
        if (guard_zr_held && action > 1) {
            if (guard_busy_actor != actor) {
                guard_busy_actor = actor;
                guard_busy_age = 1;
                forge_log(1, "[rise-lance] guard busy start: action=%u motion=0x%x frame=%.1f",
                    action, (unsigned)FIELD(uint16_t, actor, MOTION),
                    FIELD(float, actor, MOTION_FRAME));
            } else if (guard_busy_age < 255) {
                ++guard_busy_age;
            }
            if (!(pressed & HUNTER_B)) {
                enum Input guard_input = read_input(held, pressed, guard_button(), stick(actor));
                if (!native_guard_step_stale_follow &&
                    (follow_attack_input(guard_input) ||
                     guard_input == INPUT_SHEATHE)) {
                    if (guard_queue_input != guard_input)
                        forge_log(1, "[rise-lance] guard follow queued: input=%u action=%u motion=0x%x",
                            (unsigned)guard_input, action,
                            (unsigned)FIELD(uint16_t, actor, MOTION));
                    guard_queue_input = guard_input;
                    guard_queue_direction = input_direction(actor);
                    guard_queue_directed = stick(actor);
                }
            }
            if (guard_queue_input != WAIT &&
                guard_busy_age >= GUARD_BLOCK_CANCEL_FRAMES &&
                !guard_blockstun) {
                enum Input next = guard_queue_input;
                uint16_t direction = guard_queue_direction;
                bool directed = guard_queue_directed;
                guard_queue_actor = 0;
                guard_queue_input = WAIT;
                forge_log(1, "[rise-lance] guard block cancel: input=%u action=%u age=%u motion=0x%x",
                    (unsigned)next, action, (unsigned)guard_busy_age,
                    (unsigned)FIELD(uint16_t, actor, MOTION));
                if (guard_follow_now(actor, next, direction, directed)) return 0;
            }
        } else if (guard_busy_actor == actor) {
            guard_busy_actor = 0;
            guard_busy_age = 0;
        }
        if (charge_finish(actor)) {
            enum Input input = read_input(held, pressed, guard_button(), stick(actor));
            if (input == INPUT_SHIELD_RUN || input == INPUT_DASH) {
                forge_log(1, "[rise-lance] charge finish human cart guard path blocked: input=%u action=%u",
                    (unsigned)input, action);
                return 0;
            }
        }
        if (charge_chord_actor == actor && charge_chord_ttl && action <= 1) {
            charge_chord_actor = 0;
            charge_chord_ttl = 0;
            forge_log(1, "[rise-lance] guard chord dash start: state=32 action=%u",
                action);
            return native_action(actor, 16, LANCE_DASH_ACTION, 0);
        }
        /* A follow-up pressed during guard hit-stun was queued above.  Once
         * the guard is actionable again, use it instead of waiting for a new
         * button edge that will never come. */
        if (guard_queue_actor == actor && guard_queue_input != WAIT &&
            action <= 1 && (held & guard_button()) &&
            !(held & HUNTER_ZL)) {
            enum Input guard_input = guard_queue_input;
            uint16_t direction = guard_queue_direction;
            bool directed = guard_queue_directed;
            guard_queue_actor = 0;
            guard_queue_input = WAIT;
            forge_log(1, "[rise-lance] guard follow: input=%u action=%u motion=0x%x",
                (unsigned)guard_input, action,
                (unsigned)FIELD(uint16_t, actor, MOTION));
            if (guard_follow_now(actor, guard_input, direction, directed)) return 0;
        }
        bool guard_combo = (held & guard_button()) &&
            (held & (HUNTER_X | HUNTER_A)) == (HUNTER_X | HUNTER_A);
        if (guard_combo && (pressed & (guard_button() | HUNTER_X | HUNTER_A))) {
            enum Input input = read_input(held, pressed, guard_button(), stick(actor));
            forge_log(1, "[rise-lance] guard hook: state=%u action=%u held=0x%x pressed=0x%x input=%u ground=%u move=%u",
                (unsigned)FIELD(uint16_t, actor, ACTION_GROUP), action, held, pressed,
                (unsigned)input,
                ground_active(actor) ? 1u : 0u,
                ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE);
        }
        if (action <= 1) {
            enum Input input = read_input(held, pressed, guard_button(), stick(actor));
            if (input == INPUT_DASH)
                return native_action(actor, 16, LANCE_DASH_ACTION, 0);
        }
        if ((held & guard_button()) && (pressed & HUNTER_B) && action >= 2 && action <= 4 &&
            begin_move(actor, POWER_START, 0, 6)) return 0;
        if (action <= 1) {
            enum Input input = read_input(held, pressed, guard_button(), stick(actor));
            if (input == INPUT_GUARD_POKE && begin_move(actor, GUARD_POKE, 0, 12)) return 0;
            if (input == INPUT_STEP || input == INPUT_TACKLE || input == INPUT_SHIELD_RUN) {
                if ((input == INPUT_STEP || input == INPUT_TACKLE) && stick(actor)) {
                    uint16_t step_direction = input_direction(actor);
                    float step_height = 0.f, step_distance = 0.f;
                    if (probe_high_step_ahead_limit(actor, step_direction, 640.f,
                                                    &step_height, &step_distance)) {
                        native_guard_step_prepare(actor, step_direction, step_height,
                                                  step_distance, 22u,
                                                  input == INPUT_TACKLE ? TACKLE : DASH_F);
                        native_action(actor, 16, 22, 0);
                        if (FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&
                            FIELD(uint16_t, actor, ACTION_NO) == 22)
                            return 0;
                        native_guard_step_cancel();
                        forge_log(1, "[rise-lance] native guard advance step start failed: request=%u state=%u/%u",
                            22u,
                            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
                            (unsigned)FIELD(uint16_t, actor, ACTION_NO));
                    }
                }
                face(actor, input_direction(actor));
                enum Move move = input == INPUT_STEP ? DASH_F : input == INPUT_TACKLE ? TACKLE : SHIELD_RUN;
                if (begin_move(actor, move, 0, 6)) return 0;
            }
        }
    }
    return native_guard(actor, b, c, d);
}

static bool power_guard(enum Move move)
{
    return move == POWER_START || move == POWER_LOOP || move == POWER_LEFT || move == POWER_RIGHT;
}

static Word lance_guard_angle(Word actor, Word incoming, Word c, Word d)
{
    native_guard_enable_flag(actor);
    static unsigned guard_probe_count;
    if (actor == bound_actor && preview_actor(actor) && guard_probe_count < 120) {
        ++guard_probe_count;
        uint16_t probe_facing = FIELD(uint16_t, actor, TARGET_HEADING);
        int probe_delta = (int)(int16_t)(incoming - probe_facing);
        if (probe_delta < 0) probe_delta = -probe_delta;
        forge_log(1, "[rise-lance] guard angle probe: incoming=%u facing=%u delta=%d state=%u action=%u motion=0x%x flags=0x%x n3214=0x%x n3215=0x%x n3216=0x%x n321c=%d",
            (unsigned)incoming, (unsigned)probe_facing, probe_delta,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            (unsigned)FIELD(Word, actor, ACTION_FLAGS),
            (unsigned)FIELD(uint16_t, actor, 0x3214),
            (unsigned)FIELD(uint8_t, actor, 0x3215),
            (unsigned)FIELD(uint8_t, actor, 0x3216),
            (int)FIELD(int16_t, actor, 0x321c));
    }
    if (!landed(actor) || !(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))
        return native_guard_angle(actor, incoming, c, d);
    uint16_t facing = FIELD(uint16_t, actor, TARGET_HEADING);
    int delta = (int16_t)(incoming - facing);
    if (delta < 0) delta = -delta;
    // GU already checks +/-110 degrees. A front-facing retry re-enters here at delta zero.
    if (delta <= 20025) return 0;
    /* 2.0.192: the 2.0.189 all-direction precise-guard cone was too crude
     * (it guarded diagonal-rear and direct-rear hits).  Restore the existing
     * front/side range: up to GUARD_HALF_ARC (~140 degrees) and the
     * power-guard exception.  Front-side attacks are still covered; anything
     * further toward the back falls through the native rejection. */
    if (delta > (int)GUARD_HALF_ARC &&
        !(ground_active(actor) && in_carrier(actor) && power_guard(ground.move)))
        return 0;
    // Keep GU's unblockable flags, Guard Up, stamina and action checks.
    return call(0x2f2ba0, actor, facing, 0, 0);
}

static Word lance_guard_power(Word actor, Word b, Word c, Word d)
{
    Word power = native_guard_power(actor, b, c, d);
    if (!landed(actor) || !in_carrier(actor) ||
        !(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG)) return power;
    if (!ground_active(actor)) {
        /* 2.0.194: keep the sheathed draw-guard at least ordinary guard
         * strength while it is still raising (before the native guard state
         * has finished).  Other native guard states keep their normal power. */
        if (sheathed_guard_actor == actor && sheathed_guard_ttl &&
            (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button()) &&
            power < GUARD_MEDIUM)
            return GUARD_MEDIUM;
        return power;
    }
    enum Move move = ground.move;
    if (move == JUST) {
        float frame = FIELD(float, actor, MOTION_FRAME);
        if (frame < GUARD_OPENING) return 1;
        /* 2.0.188: keep at least ordinary guard strength even if ZR was
         * released after the precise window; the guard flag now persists. */
        if (power < GUARD_MEDIUM) power = GUARD_MEDIUM;
        if (frame < GUARD_HOLD_FRAME && power >= GUARD_MEDIUM && power < GUARD_HEAVY)
            return GUARD_HEAVY;
    }
    if (move == ANCHOR || move == ANCHOR_HOLD) return 1;
    if (((move >= DASH_F && move <= DASH_B) || move == TACKLE || move == SHIELD_RUN) &&
        power >= GUARD_MEDIUM && power < GUARD_HEAVY) return GUARD_MEDIUM - 1;
    return power;
}

static Word lance_camera_shake(Word actor, Word preset, Word flags)
{
    /* GU's Lance guard callback requests preset 15. Only remap that request during our moves. */
    if (actor == guard_shake_actor && preset == 15) {
        if (ground.move == TACKLE) return 0;
        preset = LANCE_LIGHT_SHAKE;
    }
    return native_camera_shake(actor, preset, flags);
}

static Word lance_guard_contact_raw(Word actor, Word kind, Word hit, Word damage,
                                    bool with_shake)
{
    if (with_shake) guard_shake_actor = actor;
    Word result = native_contact(actor, kind, hit, damage);
    if (with_shake) guard_shake_actor = 0;
    return result;
}

/* 2.0.261: ordinary guard blocks cost one third of the native stamina.
 * Successful precise guards (JUST_HIT) and guard-dash blocks still use
 * lance_guard_contact_without_stamina() below and remain completely free. */
static Word lance_guard_contact(Word actor, Word kind, Word hit, Word damage)
{
    float before = FIELD(float, actor, STAMINA);
    Word result = lance_guard_contact_raw(actor, kind, hit, damage, true);
    float after = FIELD(float, actor, STAMINA);
    if (after < before) {
        float spent = before - after;
        FIELD(float, actor, STAMINA) = before - spent / 3.f;
        forge_log(1, "[rise-lance] guard stamina cost 1/3: before=%.1f native=%.1f now=%.1f",
            (double)before, (double)spent,
            (double)FIELD(float, actor, STAMINA));
    } else if (!(guard_stamina_actor == actor && guard_stamina_ttl)) {
        /* The native guard update may debit stamina only after this callback. */
        guard_cost_actor = actor;
        guard_cost_last = after;
        guard_cost_ttl = GUARD_STAMINA_FREE_FRAMES;
    }
    return result;
}

/* 2.0.235: successful guard-dash blocks and successful precise guards should
 * not pay the native guard stamina cost.  The guard dash's own 160-point dash
 * cost at start is unchanged.  Snapshot around the contact and arm a short
 * protection window for native bookkeeping that may happen after this call. */
static Word lance_guard_contact_without_stamina(Word actor, Word kind, Word hit,
                                                Word damage, enum Move move,
                                                bool precise, bool use_guard_contact)
{
    float before = FIELD(float, actor, STAMINA);
    Word result = use_guard_contact
        ? lance_guard_contact_raw(actor, kind, hit, damage, true)
        : native_contact(actor, kind, hit, damage);
    float after = FIELD(float, actor, STAMINA);
    if (after < before)
        FIELD(float, actor, STAMINA) = before;
    guard_cost_actor = 0;
    guard_cost_ttl = 0;
    if (guard_stamina_actor != actor || !guard_stamina_ttl) {
        guard_stamina_actor = actor;
        guard_stamina_floor = before;
    } else if (before > guard_stamina_floor) {
        guard_stamina_floor = before;
    }
    guard_stamina_ttl = GUARD_STAMINA_FREE_FRAMES;
    forge_log(1, "[rise-lance] successful guard keeps stamina: move=%u precise=%u kind=%u before=%.1f after=%.1f kept=%.1f",
        (unsigned)move, precise ? 1u : 0u, (unsigned)kind,
        (double)before, (double)after,
        (double)FIELD(float, actor, STAMINA));
    return result;
}

static Word lance_contact(Word actor, Word kind, Word hit, Word damage)
{
    if (preview_actor(actor)) {
        unsigned group = FIELD(uint16_t, actor, ACTION_GROUP);
        unsigned action = FIELD(uint16_t, actor, ACTION_NO);
        unsigned motion = FIELD(uint16_t, actor, MOTION);
        uint16_t mv = FIELD(uint16_t, actor, HIT_MV);
        if (group == 16 && action == 3 && motion == 0x566) {
            static bool cart_mv_logged;
            if (!cart_mv_logged) {
                cart_mv_logged = true;
                forge_log(1, "[rise-lance] ground cart contact MV: %u", (unsigned)mv);
            }
        } else if (group == 16 && action == 6 && motion == 0x570) {
            static bool finisher_mv_logged;
            if (!finisher_mv_logged) {
                finisher_mv_logged = true;
                forge_log(1, "[rise-lance] ground finisher contact MV: %u", (unsigned)mv);
            }
        } else if (group == 16 && action == 86 && motion == 0x596) {
            static bool aerial_finisher_mv_contact_logged;
            if (!aerial_finisher_mv_contact_logged) {
                aerial_finisher_mv_contact_logged = true;
                forge_log(1, "[rise-lance] aerial finisher contact MV: %u target=%u",
                    (unsigned)mv, (unsigned)AERIAL_FINISHER_MV);
            }
        }
    }
    if (preview_actor(actor) && ground_active(actor) &&
        is_windproof_tremorproof_art(ground.move)) {
        forge_log(1, "[rise-lance] art contact: move=%u action=%u:%u motion=0x%x frame=%.1f physics=%u kind=%u damage=%.1f flags=0x%x",
            (unsigned)ground.move,
            (unsigned)FIELD(uint16_t, actor, ACTION_GROUP),
            (unsigned)FIELD(uint16_t, actor, ACTION_NO),
            (unsigned)FIELD(uint16_t, actor, MOTION),
            (double)FIELD(float, actor, MOTION_FRAME),
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            (unsigned)kind, (double)damage,
            (unsigned)FIELD(Word, actor, ACTION_FLAGS));
    }
    if (!ground_active(actor) || !landed(actor) || !in_carrier(actor) || kind > 2) {
        if (actor && landed(actor) &&
            (FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))
            return lance_guard_contact(actor, kind, hit, damage);
        return native_contact(actor, kind, hit, damage);
    }
    enum Move move = ground.move;
    if (move == ANCHOR || move == ANCHOR_HOLD) {
        // GU proxy for attack strength, before Guard skill reduction.
        unsigned raw = FIELD(uint8_t, hit, 3);
        Word result = native_contact(actor, 0, hit, damage);
        anchor_buff_actor = actor;
        kind = raw < GUARD_MEDIUM ? 0 : raw < GUARD_HEAVY ? 1 : 2;
        anchor_color = kind;
        if (FIELD(float, actor, ENRAGED_TIME) > 0.f && FIELD(uint8_t, actor, ENRAGED_COLOR) != kind) {
            // Let GU retire the previous color before applying the new one.
            FIELD(float, actor, ENRAGED_TIME) = 0.f;
            anchor_restart_ticks = 2;
        } else {
            FIELD(uint8_t, actor, ENRAGED_COLOR) = kind;
            FIELD(float, actor, ENRAGED_TIME) = 1800.f;
        }
        uint16_t direction = input_direction(actor);
        advance_move(actor, ANCHOR_THRUST, 1);
        ground.turn_target = direction;
        return result;
    }
    /* 2.0.264 added the same startup guard to the second thrust; 2.0.287
     * removed it because Rise only guards on Spiral Thrust's first thrust.
     * A block during the first thrust still gives the art buff and keeps
     * the move running. */
    if (move == SPIRAL &&
        FIELD(float, actor, MOTION_FRAME) < ground_motions[move].guard_end) {
        if (kind) return lance_guard_contact(actor, kind, hit, damage);
        Word result = lance_guard_contact(actor, 0, hit, damage);
        art_buff_actor = actor;
        spiral_buff_left = 600.f;
        return result;
    }
    if (move == JUST && FIELD(float, actor, MOTION_FRAME) < GUARD_OPENING) {
        Word result = lance_guard_contact_without_stamina(actor, 0, hit, damage,
                                                           move, true, false);
        pending_flash_actor = actor;
        pending_flash_mode = FX_GUARD;
        forge_log(1, "[rise-lance] successful precise guard -> JUST_HIT: frame=%.1f",
            FIELD(float, actor, MOTION_FRAME));
        advance_move(actor, JUST_HIT, 0);
        grant_invulnerability(actor, (float)ground_motions[JUST_HIT].end);
        return result;
    }
    if (move == COUNTER && FIELD(float, actor, MOTION_FRAME) < ground_motions[COUNTER].guard_end) {
        Word result = lance_guard_contact(actor, 0, hit, damage);
        ground.blocked = true;
        return result;
    }
    if (power_guard(move)) return lance_guard_contact(actor, 0, hit, damage);
    if (move >= DASH_F && move <= DASH_B)
        return lance_guard_contact_without_stamina(actor, kind, hit, damage,
                                                    move, false, true);
    return lance_guard_contact(actor, kind, hit, damage);
}

static float __attribute__((pcs("aapcs-vfp"))) enraged_multiplier(Word actor)
{
    if (actor == anchor_buff_actor && preview_actor(actor) &&
        (anchor_restart_ticks || FIELD(float, actor, ENRAGED_TIME) > 0.f)) {
        static const float multipliers[] = {1.10f, 1.15f, 1.20f};
        return multipliers[anchor_color];
    }
    return native_enraged_multiplier(actor);
}

static Word lance_art_active(Word actor, Word id, Word c, Word d)
{
    if (id == ART_ANCHOR && hud_art_record == FIELD(Word, actor, EQUIP_RECORD) + 4)
        return 0;
    return native_art_active(actor, id, c, d);
}

/* 2.0.138 kept the custom hop / guard dash / shield tackle across a step up
 * to 120 units.  2.0.149 keeps only tiny drops (<=30 units); larger downward
 * steps go to GU's native jump + aerial thrust (action38 -> action86), as
 * log90 showed after shield tackle dropped off the platform.  This helper
 * is now only the safety net for a <=30 bump that reaches the terrain hook. */
static bool keep_move_small_drop(Word actor)
{
    if (!ground_active(actor) || !in_carrier(actor) || !preview_actor(actor)) return false;
    enum Move move = ground.move;
    if (!is_step_move(move)) return false;
    float floor = FIELD(float, actor, FLOOR_Y);
    float drop = FIELD(float, actor, POSITION_Y) - floor;
    if (!(drop > 0.5f && drop <= 30.f)) return false;
    FIELD(float, actor, POSITION_Y) = floor;
    FIELD(float, actor, VELOCITY + 4) = 0.f;
    FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
    forge_log(1, "[rise-lance] move kept across %.1f-unit step: move=%u frame=%.1f",
        (double)drop, (unsigned)move, FIELD(float, actor, MOTION_FRAME));
    return true;
}

static Word lance_terrain_action(Word actor, Word group, Word action, Word flags)
{
    if (preview_actor(actor) && group == 4 && action == 17) {
        forge_log(1, "[rise-lance] terrain climb request: physics=%u ground=%u move=%u y=%.1f floor=%.1f",
            (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            ground_active(actor) ? 1u : 0u,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
            (double)FIELD(float, actor, POSITION_Y),
            (double)FIELD(float, actor, FLOOR_Y));
        terrain_climb_actor = actor;
        terrain_climb_ttl = 12;
        if (ground_active(actor)) clear_ground(actor);
    }
    if (preview_actor(actor) && group == 4 && action == 1 &&
        FIELD(uint8_t, actor, PHYSICS_MODE) == 2) {
        /* 2.0.141: remember the pending drop for free-state B suppression
         * (log 79: the drop request arrived while walking, then B started a
         * custom HOP_F and the engine reasserted it as 0x56b). */
        terrain_drop_actor = actor;
        terrain_drop_ttl = 8;
        forge_log(1, "[rise-lance] terrain drop request: ground=%u move=%u y=%.1f floor=%.1f drop=%.1f stick=%u held=0x%x target=%u heading=%u",
            ground_active(actor) ? 1u : 0u,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
            (double)FIELD(float, actor, POSITION_Y),
            (double)FIELD(float, actor, FLOOR_Y),
            (double)(FIELD(float, actor, POSITION_Y) - FIELD(float, actor, FLOOR_Y)),
            stick(actor) ? 1u : 0u,
            (unsigned)FIELD(uint16_t, actor, BUTTONS_HELD),
            (unsigned)FIELD(uint16_t, actor, TARGET_HEADING),
            (unsigned)FIELD(uint16_t, actor, HEADING));
        if (ground_active(actor) && in_carrier(actor) && is_step_move(ground.move)) {
            if (keep_move_small_drop(actor)) return 0;
            forge_log(1, "[rise-lance] terrain drop not kept: move=%u drop=%.1f frame=%.1f",
                (unsigned)ground.move,
                (double)(FIELD(float, actor, POSITION_Y) - FIELD(float, actor, FLOOR_Y)),
                FIELD(float, actor, MOTION_FRAME));
        }
    }
    return native_terrain_action(actor, group, action, flags);
}

/* 2.0.142: skip GU's jump/ledge-drop motion switch during our own movement
 * actions while airborne.  Modelled on the allowed riseTachi hopper_floor
 * hook: clear JUMP_FLAG only inside the floor query, restore it afterwards.
 * Log 80 still showed action25/0x56b after a free HOP_F and action38 takeover
 * during shield tackle; this aims to keep the custom movement action intact. */
static Word lance_floor(Word actor, Word b, Word c, Word d)
{
    unsigned motion = FIELD(uint16_t, actor, MOTION);
    bool owned = false;
    if (preview_actor(actor)) {
        if (ground_active(actor) && in_carrier(actor) && is_step_move(ground.move))
            owned = true;
        else if (is_step_motion(motion))
            owned = true;
        else if (terrain_drop_actor == actor && terrain_drop_ttl)
            owned = true;
    }
    if (!owned) {
        floor_skip_log_actor = 0;
        return native_floor(actor, b, c, d);
    }
    bool step_active = (ground_active(actor) && in_carrier(actor) &&
                        is_step_move(ground.move)) || is_step_motion(motion);
    if (step_active) {
        float target = 0.f, diff = 0.f;
        float before = FIELD(float, actor, POSITION_Y);
        if (probe_step_floor(actor, &target, &diff)) {
            bool native_drop = target < before - 30.f;
            if (!native_drop) {
                FIELD(float, actor, POSITION_Y) = target;
                FIELD(float, actor, VELOCITY + 4) = 0.f;
                FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
                forge_log(1, "[rise-lance] floor probe %s %.1f units: move=%u motion=0x%x",
                    target < before ? "stepped down" : "stepped up",
                    (double)diff,
                    ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
                    (unsigned)motion);
            }
        }
    }
    uint8_t jump = FIELD(uint8_t, actor, JUMP_FLAG);
    FIELD(uint8_t, actor, JUMP_FLAG) = 0;
    Word result = native_floor(actor, b, c, d);
    FIELD(uint8_t, actor, JUMP_FLAG) = jump;
    /* 2.0.145: act inside the floor query itself, before GU can switch the
     * motion to action25/0x56b.  Log 85 showed the flag skip still followed
     * by 0x56b and no move-stepped-down log (the ground update did not run
     * in time).  Ground the actor onto the returned floor when it is a small
     * drop. */
    float floor_after = FIELD(float, actor, FLOOR_Y);
    float floor_drop = FIELD(float, actor, POSITION_Y) - floor_after;
    if (step_active && floor_drop > 0.5f && floor_drop <= 30.f) {
        FIELD(float, actor, POSITION_Y) = floor_after;
        FIELD(float, actor, VELOCITY + 4) = 0.f;
        FIELD(uint8_t, actor, PHYSICS_MODE) = 0;
        forge_log(1, "[rise-lance] floor stepped down %.1f units: move=%u motion=0x%x",
            (double)floor_drop,
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
            (unsigned)motion);
    }
    if (floor_skip_log_actor != actor) {
        floor_skip_log_actor = actor;
        forge_log(1, "[rise-lance] floor jump flag skipped: move=%u motion=0x%x physics=%u y=%.1f floor=%.1f drop=%.1f",
            ground_active(actor) ? (unsigned)ground.move : (unsigned)NONE,
            (unsigned)motion, (unsigned)FIELD(uint8_t, actor, PHYSICS_MODE),
            (double)FIELD(float, actor, POSITION_Y),
            (double)floor_after, (double)floor_drop);
    }
    return result;
}

/* 2.0.208: the mod's own swing cue for the post-landing ground thrust was
 * already skipped, but the native action still issued its own weapon sound.
 * Drop native PlayWeaponSound calls for the short window armed at touchdown.
 * Our own cue calls go through the same patched function and therefore honor
 * the same mute. */
static Word lance_play_weapon_sound(Word manager, Word actor, Word a, Word b,
                                    Word c, Word d, int e)
{
    if (charge_jump_mute_sound_ttl && charge_jump_mute_sound_actor == actor) {
        forge_log(1, "[rise-lance] charge jump landing native weapon sound muted: actor=0x%x a=%u b=%u c=%u d=%u e=%d",
            actor, a, b, c, d, e);
        return 0;
    }
    if (!native_play_weapon_sound) return 0;
    return native_play_weapon_sound(manager, actor, a, b, c, d, e);
}

/* 2.0.242: native attack hits call main+0x2a2720 to add their art-gauge gain
 * to all hunter-art slots (and raise the native full-gauge event when a slot
 * reaches its requirement).  Block only the local Rise-style lance actor;
 * other weapons, other players and non-art actors continue through the original
 * trampoline untouched.  Time-based art charging is implemented separately in
 * arts.inc and is not affected. */
static Call native_art_hit_gain;
static bool art_hit_charge_blocked_logged;

static Word lance_art_hit_gain(Word actor, Word gain, Word c, Word d)
{
    if (actor == bound_actor && arts_style()) {
        if (!art_hit_charge_blocked_logged) {
            art_hit_charge_blocked_logged = true;
            forge_log(1, "[rise-lance] native art attack charge blocked: actor=0x%08x gain=%u",
                (unsigned)actor, (unsigned)gain);
        }
        return 0;
    }
    return native_art_hit_gain ? native_art_hit_gain(actor, gain, c, d) : 0;
}

static bool install_ground(void)
{
    const struct { Word slot, function; void *detour; void **original; } hooks[] = {
        {0x2f8, 0x2ab670, lance_action, (void **)&native_action},
        {0x318, 0x2cbfcc, lance_group1, (void **)&native_group1},
        {0x31c, 0x2e5810, lance_movement, (void **)&native_movement},
        {0x320, 0x2b8178, lance_weapon, (void **)&native_weapon},
        {0x328, 0x2c4eec, lance_guard, (void **)&native_guard},
        {0x33c, 0x2c8110, lance_air, (void **)&native_air},
        {0x584, 0x2f4a24, lance_guard_angle, (void **)&native_guard_angle},
        {0x588, 0x2f4a2c, lance_guard_power, (void **)&native_guard_power},
        {0x590, 0x117dc84, lance_contact, (void **)&native_contact},
        {0x630, 0x2a8b34, lance_art_request, (void **)&native_art_request},
        {0x198, 0x117e134, lance_art_active, (void **)&native_art_active},
        {0x200, 0x117e2e8, enraged_multiplier, (void **)&native_enraged_multiplier},
        {0x1fc, 0x26893c, lance_sharpness, (void **)&native_lance_sharpness},
    };
    Word vtable = base + LANCE_VTABLE;
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        Word address = FIELD(Word, vtable, hooks[i].slot);
        if (address != base + hooks[i].function) {
            forge_log(3, "[rise-lance] unsupported ground callback %x", hooks[i].slot);
            return false;
        }
        *hooks[i].original = (void *)(uintptr_t)address;
    }
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(*hooks); ++i) {
        Word address = vtable + hooks[i].slot;
        lance_patches[i] = forge_patch_create((void *)(uintptr_t)address, &hooks[i].detour, 4, 0);
        if (lance_patches[i].address) forge_patch_enable(&lance_patches[i]);
        if (FIELD(Word, address, 0) == (Word)(uintptr_t)hooks[i].detour) continue;
        for (unsigned n = 0; n <= i; ++n) {
            if (!lance_patches[n].address) continue;
            forge_patch_disable(&lance_patches[n]);
            forge_patch_destroy(&lance_patches[n]);
        }
        forge_log(3, "[rise-lance] could not install ground callback %x", hooks[i].slot);
        return false;
    }
    Word enemy_hit = base + 0x170968;
    Word first = FIELD(Word, enemy_hit, 0), second = FIELD(Word, enemy_hit, 4);
    if ((first == 0xe92d41f0 && second == 0xe24dd010) || (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)enemy_hit, (void *)capture_leap_contact, (void **)&native_enemy_hit);
    if (!native_enemy_hit) forge_log(3, "[rise-lance] could not attach Leaping Thrust contact");
    forge_hook_create((void *)(uintptr_t)(base + 0x2b7240), (void *)lance_hit_init,
                      (void **)&native_hit_init);
    if (!native_hit_init) forge_log(3, "[rise-lance] could not attach native hit init");
    /* sHitPush resolves these player/monster pairs in separate passes.
     * The attack, terrain and player/player collision queries are independent. */
    const struct { Word offset; Call replacement; Call *original; } push_hooks[] = {
        {0x17cf40, lance_monster_push, &native_monster_push},
        {0x17ea00, lance_monster_air_push, &native_monster_air_push},
    };
    for (unsigned i = 0; i < sizeof(push_hooks) / sizeof(*push_hooks); ++i) {
        Word target = base + push_hooks[i].offset;
        first = FIELD(Word, target, 0);
        second = FIELD(Word, target, 4);
        if ((first == 0xe92d4ff0 && second == 0xe28db01c) ||
            (first == 0xe51ff004 && second))
            forge_hook_create((void *)(uintptr_t)target, (void *)push_hooks[i].replacement,
                              (void **)push_hooks[i].original);
        if (!*push_hooks[i].original)
            forge_log(3, "[rise-lance] could not attach monster push callback %x", push_hooks[i].offset);
    }
    Word camera_shake = base + 0x2a063c;
    first = FIELD(Word, camera_shake, 0);
    second = FIELD(Word, camera_shake, 4);
    if ((first == 0xe92d4070 && second == 0xe24dd008) || (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)camera_shake, (void *)lance_camera_shake, (void **)&native_camera_shake);
    if (!native_camera_shake) forge_log(3, "[rise-lance] could not attach guard camera shake");
    Word terrain_action = base + 0x2831e0;
    first = FIELD(Word, terrain_action, 0);
    second = FIELD(Word, terrain_action, 4);
    if ((first == 0xe92d4800 && second == 0xe3a0cc25) ||
        (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)terrain_action, (void *)lance_terrain_action,
                          (void **)&native_terrain_action);
    if (!native_terrain_action)
        forge_log(3, "[rise-lance] could not attach small-drop terrain keep");
    else
        forge_log(1, "[rise-lance] small-drop terrain keep ready");
    Word floor_entry = base + 0x2e846c;
    first = FIELD(Word, floor_entry, 0);
    second = FIELD(Word, floor_entry, 4);
    if ((first == 0xe92d4df0 && second == 0xe28db018) ||
        (first == 0xe51ff004 && second && !(second & 3)))
        forge_hook_create((void *)(uintptr_t)floor_entry, (void *)lance_floor,
                          (void **)&native_floor);
    if (!native_floor)
        forge_log(3, "[rise-lance] could not attach floor terrain skip");
    else
        forge_log(1, "[rise-lance] floor terrain skip ready");
    Word weapon_sound = base + 0x4f0be8;
    first = FIELD(Word, weapon_sound, 0);
    second = FIELD(Word, weapon_sound, 4);
    if ((first == 0xe92d4ff0 && second == 0xe24dd00c) ||
        (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)weapon_sound,
                          (void *)lance_play_weapon_sound,
                          (void **)&native_play_weapon_sound);
    if (!native_play_weapon_sound)
        forge_log(3, "[rise-lance] could not attach PlayWeaponSound mute hook");
    else
        forge_log(1, "[rise-lance] landing follow-up weapon-sound mute ready");
    Word art_hit_gain = base + 0x2a2720;
    first = FIELD(Word, art_hit_gain, 0);
    second = FIELD(Word, art_hit_gain, 4);
    if ((first == 0xe92d47f0 && second == 0xed2d8b04) ||
        (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)art_hit_gain,
                          (void *)lance_art_hit_gain,
                          (void **)&native_art_hit_gain);
    if (!native_art_hit_gain)
        forge_log(3, "[rise-lance] could not attach native art hit-gain disable");
    else
        forge_log(1, "[rise-lance] native art attack charge disable ready");
    Word motion_update = base + 0x954a68;
    first = FIELD(Word, motion_update, 0);
    second = FIELD(Word, motion_update, 4);
    if ((first == 0xe92d4ff0 && second == 0xe24dd004) ||
        (first == 0xe51ff004 && second))
        forge_hook_create((void *)(uintptr_t)motion_update,
                          (void *)human_cart_motion_update,
                          (void **)&native_motion_update);
    if (!native_motion_update)
        forge_log(3, "[rise-lance] could not attach human cart move-only speed hook");
    else
        forge_log(1, "[rise-lance] human cart move-only speed hook ready");
    forge_log(1, "[rise-lance] Sunbreak ground action routes ready");
    return true;
}

#define FIELD_HISTORY_FRAMES 96u
#define FIELD_HISTORY_DUMP 64u

struct FieldFrame {
    Word actor;
    uint32_t air, contact;
    uint16_t group, action, motion, heading, target_heading;
    uint16_t held, pressed;
    uint8_t physics, landed, jump, drawn, area;
    float frame, x, y, z, floor, vx, vy, vz;
};

static struct FieldFrame field_history[FIELD_HISTORY_FRAMES];
static unsigned field_history_next, field_history_count;
static Word field_history_actor;

static void record_field_snapshot(Word actor)
{
    if (!actor) return;
    if (actor != field_history_actor) {
        field_history_actor = actor;
        field_history_next = 0;
        field_history_count = 0;
    }
    struct FieldFrame *s = &field_history[field_history_next];
    s->actor = actor;
    s->group = FIELD(uint16_t, actor, ACTION_GROUP);
    s->action = FIELD(uint16_t, actor, ACTION_NO);
    s->motion = FIELD(uint16_t, actor, MOTION);
    s->frame = FIELD(float, actor, MOTION_FRAME);
    s->physics = FIELD(uint8_t, actor, PHYSICS_MODE);
    s->landed = landed(actor) ? 1 : 0;
    s->jump = FIELD(uint8_t, actor, JUMP_FLAG);
    s->drawn = FIELD(uint8_t, actor, DRAWN);
    s->area = FIELD(uint8_t, actor, ROLL_AREA);
    s->heading = FIELD(uint16_t, actor, HEADING);
    s->target_heading = FIELD(uint16_t, actor, TARGET_HEADING);
    s->held = FIELD(uint16_t, actor, BUTTONS_HELD);
    s->pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);
    s->air = FIELD(Word, actor, AIR_STATE);
    s->contact = FIELD(Word, actor, 0x2770);
    s->x = FIELD(float, actor, POSITION_X);
    s->y = FIELD(float, actor, POSITION_Y);
    s->z = FIELD(float, actor, POSITION_Z);
    s->floor = FIELD(float, actor, FLOOR_Y);
    s->vx = FIELD(float, actor, VELOCITY);
    s->vy = FIELD(float, actor, VELOCITY + 4);
    s->vz = FIELD(float, actor, VELOCITY + 8);
    if (++field_history_next == FIELD_HISTORY_FRAMES) field_history_next = 0;
    if (field_history_count < FIELD_HISTORY_FRAMES) field_history_count++;
}

static void dump_field_history(Word actor, const char *reason)
{
    if (!actor || actor != field_history_actor || !field_history_count) return;
    unsigned count = field_history_count < FIELD_HISTORY_DUMP ?
        field_history_count : FIELD_HISTORY_DUMP;
    unsigned start = (field_history_next + FIELD_HISTORY_FRAMES - count) %
        FIELD_HISTORY_FRAMES;
    forge_log(1, "[rise-lance] field history dump (%u frames): %s",
        count, reason ? reason : "");
    for (unsigned i = 0; i < count; ++i) {
        const struct FieldFrame *s = &field_history[(start + i) % FIELD_HISTORY_FRAMES];
        forge_log(1, "[rise-lance] field history [-%u]: state=%u/%u motion=0x%x frame=%.1f physics=%u landed=%u jump=%u drawn=%u area=%u heading=%u target=%u held=0x%x pressed=0x%x air=0x%x contact=0x%x pos=%.1f,%.1f,%.1f floor=%.1f vel=%.1f,%.1f,%.1f",
            count - 1 - i,
            (unsigned)s->group, (unsigned)s->action, (unsigned)s->motion,
            (double)s->frame,
            (unsigned)s->physics, (unsigned)s->landed, (unsigned)s->jump,
            (unsigned)s->drawn, (unsigned)s->area, (unsigned)s->heading,
            (unsigned)s->target_heading, (unsigned)s->held, (unsigned)s->pressed,
            (unsigned)s->air, (unsigned)s->contact,
            (double)s->x, (double)s->y, (double)s->z, (double)s->floor,
            (double)s->vx, (double)s->vy, (double)s->vz);
    }
}
