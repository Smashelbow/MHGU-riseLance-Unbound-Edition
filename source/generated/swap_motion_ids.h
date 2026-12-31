/* Slots 24..32 in the Lance preview bank are repointed to the nine Sunbreak
 * Switch Skill Swap clips imported from the Rise Long Sword motion bank.
 * The old generated MOT_* clips that used these slots are not referenced by
 * the plugin. */
enum {
    M_SWAP_DRAWN = 24, F_SWAP_DRAWN = 96,
    M_SWAP_SHEATHED = 25, F_SWAP_SHEATHED = 128,
    M_SWAP_SPRINT = 26, F_SWAP_SPRINT = 32,
    M_SWAP_EVADE_F = 27, F_SWAP_EVADE_F = 105,
    M_SWAP_EVADE_R = 28, F_SWAP_EVADE_R = 106,
    M_SWAP_EVADE_B = 29, F_SWAP_EVADE_B = 109,
    M_SWAP_EVADE_L = 30, F_SWAP_EVADE_L = 106,
    M_SWAP_UPPER = 31, F_SWAP_UPPER = 17,
    M_SWAP_SPIRIT = 32, F_SWAP_SPIRIT = 41,
};
