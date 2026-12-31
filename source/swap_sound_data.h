/* Sound cue frames for the Sunbreak Long Sword Switch Skill Swap clips.
 * Frames come from the reference Rise LS v1.40.0 standard source
 * (rise-v1/plugin/c/rise_scroll_audio.h).
 *
 * The distributed rise_ls_core.arc contains a compact snd_rise_ls with only
 * 17 playable entries. The original scroll cue indices (29..35, 24..26,
 * 18..19, 14..17) are dropped by the reference's compact audio map, so the
 * reference swap itself is silent for those cues. To keep this plug-in
 * audible with the same packaged bank, each dropped cue is routed to a
 * retained weapon cue of the same general family:
 *   event 1422435439 -> compact 0..1  (retained event 1748312891)
 *   event  651073565 -> compact 4..5  (retained event  884736170)
 *   event 3638640327 -> compact 2     (retained event 2673006335)
 * The retained follow-up events 884736170 and 1748312891 keep their exact
 * compact indices. This is an audible fallback, not a claim that the
 * untrimmed Monster Hunter Rise swap clips are in the reference ARC. */
#pragma once
typedef struct {
    float frame;
    unsigned short first, count;
    unsigned event;
} RiseSoundCue;

static const RiseSoundCue rise_scroll_sound_cues[] = {
    {11.000000f, 0, 2, 1422435439u},
    {40.000000f, 4, 2, 651073565u},
    {13.000000f, 0, 2, 1422435439u},
    {42.000000f, 4, 2, 651073565u},
    {5.000000f, 0, 2, 1422435439u},
};
static const unsigned short rise_scroll_sound_offsets[] = {0, 2, 4, 5};

static const RiseSoundCue rise_scroll_evade_sound_cues[] = {
    {23.000000f, 4, 2, 651073565u},
    {30.000000f, 2, 1, 3638640327u},
    {61.000000f, 4, 2, 651073565u},
    {92.000000f, 0, 2, 1422435439u},
    {23.000000f, 4, 2, 651073565u},
    {30.000000f, 2, 1, 3638640327u},
    {61.000000f, 4, 2, 651073565u},
    {92.000000f, 0, 2, 1422435439u},
    {23.000000f, 4, 2, 651073565u},
    {30.000000f, 2, 1, 3638640327u},
    {61.000000f, 4, 2, 651073565u},
    {87.000000f, 0, 2, 1422435439u},
    {23.000000f, 4, 2, 651073565u},
    {30.000000f, 2, 1, 3638640327u},
    {61.000000f, 4, 2, 651073565u},
    {88.000000f, 0, 2, 1422435439u},
};
static const unsigned short rise_scroll_evade_sound_offsets[] = {0, 4, 8, 12, 16};

static const RiseSoundCue rise_scroll_follow_sound_cues[] = {
    {4.000000f, 2, 1, 3638640327u},
    {16.000000f, 4, 2, 884736170u},
    {1.000000f, 2, 1, 3638640327u},
    {6.000000f, 4, 2, 884736170u},
    {8.000000f, 0, 2, 1748312891u},
    {10.000000f, 0, 2, 1422435439u},
    {13.000000f, 0, 2, 1748312891u},
};
static const unsigned short rise_scroll_follow_sound_offsets[] = {0, 2, 7};
