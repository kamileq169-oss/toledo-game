#ifndef AUDIO_H
#define AUDIO_H
#include "common.h"

#define AU_RATE 44100
#define AU_FRAMES 512

typedef struct {
    volatile float rpm, load, speed, skid, gravel, rain, limiter, volMusic, volSfx, timbre, pitch;
    volatile int engineOn, cyl, mode, track, horn, overheat, wetSurface;
} AudioShared;
extern AudioShared g_au;

enum {
    SFX_UI_MOVE, SFX_UI_OK, SFX_UI_BACK, SFX_BUY, SFX_ACH, SFX_BANK, SFX_LOST, SFX_BONUS,
    SFX_CRASH_S, SFX_CRASH_L, SFX_CONE, SFX_SHIFT, SFX_GRIND, SFX_POP, SFX_HB, SFX_STALL,
    SFX_START, SFX_NEAR, SFX_REPAIR, SFX_ERROR, SFX_COUNT
};

void audio_init(void);
void audio_shutdown(void);
void sfx_play(int id, float vol);
void audio_mix(int16_t *out, int frames);   /* stereo, przeplot */
void audio_tables_init(void);

#endif
