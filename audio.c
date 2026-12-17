#include "audio.h"
#ifdef SFR_PSP
#include <pspkernel.h>
#include <pspaudio.h>
#endif

AudioShared g_au;

/* ------------------------------------------------------------------------- */
#define TBL 2048
static float s_sin[TBL + 1];
static float s_engLow[TBL + 1], s_engHigh[TBL + 1];
static int s_ready = 0;

static inline float sin_t(float ph) {                  /* ph w cyklach */
    ph -= floorf(ph);
    float x = ph * TBL; int i = (int)x; float f = x - i;
    return s_sin[i] + (s_sin[i + 1] - s_sin[i]) * f;
}
static inline float tbl_t(const float *t, float ph) {
    ph -= floorf(ph);
    float x = ph * TBL; int i = (int)x; float f = x - i;
    return t[i] + (t[i + 1] - t[i]) * f;
}
static inline float midi_f(float n) { return 440.f * exp2f((n - 69.f) / 12.f); }

static uint32_t s_rng = 22222u;
static inline float noise(void) {
    s_rng = s_rng * 1664525u + 1013904223u;
    return ((int32_t)s_rng >> 8) * (1.0f / 8388608.0f);
}

void audio_tables_init(void) {
    if (s_ready) return;
    for (int i = 0; i <= TBL; i++) s_sin[i] = sinf(TAU_F * i / TBL);
    for (int i = 0; i <= TBL; i++) {
        float ph = (float)i / TBL, lo = 0, hi = 0;
        for (int k = 1; k <= 6; k++) lo += sinf(TAU_F * k * ph + 0.7f * k) / powf((float)k, 1.5f);
        for (int k = 1; k <= 18; k++) hi += sinf(TAU_F * k * ph + 0.35f * k) / powf((float)k, 0.85f);
        s_engLow[i] = lo * 0.5f; s_engHigh[i] = hi * 0.28f;
    }
    /* normalizacja */
    float m1 = 0, m2 = 0;
    for (int i = 0; i < TBL; i++) { m1 = maxf_(m1, absf_(s_engLow[i])); m2 = maxf_(m2, absf_(s_engHigh[i])); }
    for (int i = 0; i <= TBL; i++) { s_engLow[i] /= m1; s_engHigh[i] /= m2; }
    s_ready = 1;
}

/* ------------------------------------------------------------------------- */
/* efekty jednorazowe */
typedef struct { int id; float t, vol, ph, f; int on; } Voice;
#define NVOICE 14
static Voice s_voice[NVOICE];
#define QN 32
static volatile int s_qh = 0, s_qt = 0;
static struct { int id; float vol; } s_q[QN];

void sfx_play(int id, float vol) {
    int n = (s_qh + 1) % QN;
    if (n == s_qt) return;
    s_q[s_qh].id = id; s_q[s_qh].vol = vol;
    s_qh = n;
}
static void voice_start(int id, float vol) {
    int slot = -1; float oldest = -1;
    for (int i = 0; i < NVOICE; i++) {
        if (!s_voice[i].on) { slot = i; break; }
        if (s_voice[i].t > oldest) { oldest = s_voice[i].t; slot = i; }
    }
    Voice *v = &s_voice[slot];
    v->id = id; v->t = 0; v->vol = vol; v->ph = 0; v->f = 0; v->on = 1;
}
static float voice_sample(Voice *v, float dt) {
    float t = v->t, o = 0;
    switch (v->id) {
    case SFX_UI_MOVE: o = sin_t(1500.f * t) * expf(-t * 60.f) * 0.5f; if (t > 0.08f) v->on = 0; break;
    case SFX_UI_OK: { float f = t < 0.06f ? 700.f : 1050.f; o = sin_t(f * t) * expf(-t * 16.f) * 0.6f; if (t > 0.25f) v->on = 0; } break;
    case SFX_UI_BACK: o = sin_t((520.f - 200.f * t) * t) * expf(-t * 18.f) * 0.55f; if (t > 0.2f) v->on = 0; break;
    case SFX_ERROR: o = ((fmodf(t * 150.f, 1.f) < 0.5f) ? 1.f : -1.f) * 0.18f * expf(-t * 10.f); if (t > 0.3f) v->on = 0; break;
    case SFX_BUY: {
        float f1 = 1320.f, f2 = 1760.f; float e = expf(-t * 7.f);
        o = (sin_t(f1 * t) * (t < 0.12f ? 1.f : 0.f) + sin_t(f2 * t) * (t > 0.09f ? 1.f : 0.f)) * e * 0.5f;
        o += sin_t(3520.f * t) * expf(-t * 12.f) * 0.15f; if (t > 0.7f) v->on = 0; } break;
    case SFX_ACH: {
        static const float seq[5] = { 523.25f, 659.25f, 783.99f, 1046.5f, 1318.5f };
        int k = (int)(t / 0.09f); if (k > 4) k = 4;
        float tt = t - k * 0.09f; o = sin_t(seq[k] * t) * expf(-tt * 5.f) * 0.5f + sin_t(seq[k] * 2.f * t) * expf(-tt * 9.f) * 0.15f;
        if (t > 1.2f) v->on = 0; } break;
    case SFX_BANK: {
        static const float seq[3] = { 392.f, 523.25f, 659.25f };
        int k = (int)(t / 0.07f); if (k > 2) k = 2;
        float tt = t - k * 0.07f; o = sin_t(seq[k] * t) * expf(-tt * 6.f) * 0.45f;
        if (t > 0.6f) v->on = 0; } break;
    case SFX_LOST: o = (sin_t((200.f - 90.f * t) * t) * 0.4f + noise() * 0.12f) * expf(-t * 5.f); if (t > 0.6f) v->on = 0; break;
    case SFX_BONUS: o = sin_t((900.f + 600.f * t * 4.f) * t) * expf(-t * 14.f) * 0.35f; if (t > 0.25f) v->on = 0; break;
    case SFX_NEAR: o = noise() * expf(-t * 16.f) * 0.18f * sin_t(2.f * t * 3.f); o += sin_t((300.f + 900.f * t) * t) * expf(-t * 10.f) * 0.2f; if (t > 0.4f) v->on = 0; break;
    case SFX_CRASH_S: {
        float e = expf(-t * 14.f); v->f += (noise() - v->f) * 0.18f;
        o = (v->f * 1.8f + sin_t((120.f - 60.f * t) * t) * 0.9f) * e; if (t > 0.45f) v->on = 0; } break;
    case SFX_CRASH_L: {
        float e = expf(-t * 5.5f); v->f += (noise() - v->f) * 0.14f;
        o = (v->f * 2.4f + noise() * 0.5f * expf(-t * 20.f) + sin_t((90.f - 35.f * t) * t) * 1.2f) * e
          + sin_t(780.f * t) * 0.22f * expf(-t * 9.f) * (sin_t(11.f * t) * 0.5f + 0.5f);
        if (t > 1.4f) v->on = 0; } break;
    case SFX_CONE: o = (sin_t((280.f - 120.f * t) * t) + noise() * 0.5f) * expf(-t * 22.f) * 0.7f; if (t > 0.25f) v->on = 0; break;
    case SFX_SHIFT: v->f += (noise() - v->f) * 0.5f; o = (v->f * 0.9f + sin_t(160.f * t) * 0.6f) * expf(-t * 45.f) * 0.5f; if (t > 0.12f) v->on = 0; break;
    case SFX_GRIND: o = (((fmodf(t * 95.f, 1.f) < 0.5f) ? 1.f : -1.f) * 0.5f + noise() * 0.5f) * expf(-t * 7.f) * 0.5f; if (t > 0.45f) v->on = 0; break;
    case SFX_POP: v->f += (noise() - v->f) * 0.35f; o = v->f * 2.2f * expf(-t * 35.f); if (t > 0.18f) v->on = 0; break;
    case SFX_HB: {
        float tk = fmodf(t, 0.045f); int n = (int)(t / 0.045f);
        o = noise() * expf(-tk * 220.f) * 0.45f; if (n > 5) v->on = 0; } break;
    case SFX_STALL: o = (sin_t((80.f - 55.f * t) * t) * 0.8f + noise() * 0.2f) * expf(-t * 7.f); if (t > 0.6f) v->on = 0; break;
    case SFX_REPAIR: {
        int k = (int)(t / 0.11f); float tt = t - k * 0.11f;
        o = (noise() * 0.4f + sin_t((k & 1 ? 240.f : 180.f) * t) * 0.6f) * expf(-tt * 40.f) * 0.5f;
        if (k > 5) v->on = 0; } break;
    case SFX_START: {
        float e = (t < 0.2f) ? t / 0.2f : expf(-(t - 0.2f) * 4.f);
        o = (sin_t(55.f * (1.f + t) * t) * 0.6f + sin_t(110.f * (1.f + t) * t) * 0.3f + noise() * 0.12f) * e;
        if (t > 1.2f) v->on = 0; } break;
    default: v->on = 0;
    }
    v->t += dt;
    return o * v->vol;
}

/* ------------------------------------------------------------------------- */
/* muzyka */
typedef struct {
    const char *name; int bpm; int swing;
    int roots[4]; int minor[4];       /* korzenie akordów (MIDI) i typ 0 dur 1 moll 2 m7 3 maj7 */
    const char *kick, *snare, *hat, *bass, *arp, *lead;
    int style;
} Song;

static const Song s_songs[4] = {
  { "Menu", 78, 0, { 45, 41, 48, 43 }, { 2, 3, 3, 0 },
    "x.......x.......", "................", "....x.......x...", "x.......x.......", "x.x.x.x.x.x.x.x.", "................", 0 },
  { "Midnight Yard", 104, 0, { 45, 41, 48, 43 }, { 1, 0, 0, 0 },
    "x...x...x...x...", "....x.......x...", "..x...x...x...x.", "x.xxo.x.x.xxo.x.", "xxxxxxxxxxxxxxxx", "x...x.o.....x.x.", 1 },
  { "Rust Belt", 132, 0, { 41, 37, 44, 39 }, { 1, 0, 0, 0 },
    "x.....x...x.....", "....x.......x..x", "xxxxxxxxxxxxxxxx", "x.....x...x.....", "x..x..x..x..x...", "x.....x.x.......", 2 },
  { "Sunset Drift", 84, 1, { 50, 43, 48, 53 }, { 2, 2, 3, 3 },
    "x.....x...x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "x.....x.x.......", "x.x.x.x.x.x.x.x.", "..x...x.......x.", 3 },
};

typedef struct {
    float tPos; int step, bar;
    float bassF, bassE, bassPh, bassSlide;
    float arpF, arpE, arpPh;
    float leadF, leadE, leadPh;
    float kickE, kickPh, snE, hatE, clapE, cowE, cowPh;
    float padPh[4], padF[4], padLp[2];
    float hatNoise, snFilt;
    int curTrack;
} Music;
static Music s_mu;

static void chord_notes(const Song *sg, int bar, int notes[4]) {
    int r = sg->roots[bar & 3], ty = sg->minor[bar & 3];
    int third = (ty == 1 || ty == 2) ? 3 : 4;
    int seventh = (ty == 2) ? 10 : (ty == 3 ? 11 : 7);
    notes[0] = r + 12; notes[1] = r + 12 + third; notes[2] = r + 12 + 7; notes[3] = r + 12 + (ty >= 2 ? seventh : 12);
}

static void music_step(const Song *sg, Music *m) {
    int st = m->step & 15, bar = m->bar;
    int sec = (bar >> 2) & 3;
    if (sg->style == 0) sec = 3;
    int notes[4]; chord_notes(sg, bar, notes);
    /* akord pada: płynne przejście */
    for (int i = 0; i < 4; i++) m->padF[i] = midi_f((float)notes[i]);
    if (sg->kick[st] == 'x') m->kickE = 1.f;
    if (sec >= 1 && sg->snare[st] == 'x') { m->snE = 1.f; m->clapE = 1.f; }
    if (sec >= 1 && sg->hat[st] == 'x') m->hatE = (st & 3) == 2 ? 1.f : 0.7f;
    char b = sg->bass[st];
    if (b != '.') {
        int rt = sg->roots[bar & 3] - 12; if (b == 'o') rt += 12;
        m->bassF = midi_f((float)rt); m->bassE = 1.f; m->bassSlide = (sg->style == 2) ? 1.5f : 0.f;
    }
    if (sec >= 1 && sg->arp[st] == 'x') {
        static const int order[8] = { 0, 1, 2, 3, 2, 1, 2, 3 };
        int idx = order[(m->step) & 7];
        m->arpF = midi_f((float)notes[idx] + (sg->style == 2 ? 12.f : 0.f)); m->arpE = 1.f;
    }
    if (sec >= 2 && sg->lead[st] != '.') {
        static const int mel[8] = { 0, 2, 1, 3, 2, 1, 0, 3 };
        int idx = mel[(m->step >> 1) & 7];
        float n = (float)notes[idx] + 12.f + (sg->lead[st] == 'o' ? 12.f : 0.f);
        m->leadF = midi_f(n); m->leadE = 1.f;
        if (sg->style == 2) { m->cowE = 1.f; }
    }
}

static void music_mix(float *outL, float *outR, float dt, int track, float vol) {
    Music *m = &s_mu;
    if (track < 0 || track > 3) track = 0;
    const Song *sg = &s_songs[track];
    if (m->curTrack != track) {
        memset(m, 0, sizeof *m); m->curTrack = track;
        for (int i = 0; i < 4; i++) m->padF[i] = 220.f;
    }
    float stepLen = 60.f / sg->bpm / 4.f;
    float len = stepLen * ((sg->swing && (m->step & 1)) ? 1.25f : (sg->swing ? 0.75f : 1.f));
    m->tPos += dt;
    if (m->tPos >= len) {
        m->tPos -= len; m->step++; if ((m->step & 15) == 0) m->bar++;
        music_step(sg, m);
    }
    int sec = (sg->style == 0) ? 3 : ((m->bar >> 2) & 3);
    float L = 0, R = 0;
    /* pad */
    {
        float padAmp = (sg->style == 1) ? 0.13f : (sg->style == 3 ? 0.12f : 0.10f);
        if (sg->style == 0) padAmp = 0.17f;
        float p = 0;
        for (int i = 0; i < 4; i++) {
            m->padPh[i] += m->padF[i] * dt;
            float ph = m->padPh[i];
            float saw = 2.f * (ph - floorf(ph)) - 1.f;
            float det = 2.f * ((ph * 1.006f) - floorf(ph * 1.006f)) - 1.f;
            p += (sg->style == 3) ? (sin_t(ph) * 0.8f + sin_t(ph * 2.f) * 0.2f) : (saw + det) * 0.5f;
        }
        p *= 0.25f;
        float cut = (sg->style == 3) ? 0.05f : (sg->style == 1 ? 0.07f : 0.05f);
        m->padLp[0] += (p - m->padLp[0]) * cut; m->padLp[1] += (m->padLp[0] - m->padLp[1]) * cut;
        p = m->padLp[1] * padAmp * 3.2f;
        L += p; R += p;
    }
    /* bas */
    if (m->bassE > 0.0005f) {
        float f = m->bassF; if (m->bassSlide > 0) f *= 1.f + 0.4f * m->bassE * m->bassE * 0.0f;
        m->bassPh += f * dt;
        float ph = m->bassPh, s;
        if (sg->style == 2) s = sin_t(ph) * 0.9f + sin_t(ph * 2.f + 0.3f * sin_t(ph)) * 0.35f;       /* 808 */
        else if (sg->style == 3) s = sin_t(ph) * 0.9f + sin_t(ph * 2.f) * 0.15f;
        else { float saw = 2.f * (ph - floorf(ph)) - 1.f; s = (saw * 0.45f + sin_t(ph) * 0.6f); }
        float amp = (sg->style == 2) ? 0.42f : 0.30f;
        s *= m->bassE * amp;
        L += s; R += s;
        m->bassE *= expf(-dt * ((sg->style == 2) ? 2.6f : (sg->style == 3 ? 3.0f : 6.0f)));
    }
    /* arpeggio */
    if (m->arpE > 0.001f) {
        m->arpPh += m->arpF * dt;
        float s;
        if (sg->style == 3) s = sin_t(m->arpPh) * 0.7f + sin_t(m->arpPh * 2.f) * 0.18f + sin_t(m->arpPh * 4.f) * 0.05f;      /* rhodes */
        else if (sg->style == 2) s = sin_t(m->arpPh) * 0.6f + sin_t(m->arpPh * 2.76f) * 0.3f;                                  /* dzwonek */
        else { float ph = m->arpPh - floorf(m->arpPh); s = (ph < 0.3f ? 1.f : -1.f) * 0.35f; }
        float a = s * m->arpE * 0.14f;
        L += a * 1.0f; R += a * 0.55f;
        m->arpE *= expf(-dt * ((sg->style == 3) ? 4.0f : (sg->style == 2 ? 7.f : 12.f)));
    }
    /* lead */
    if (m->leadE > 0.001f) {
        m->leadPh += m->leadF * dt;
        float ph = m->leadPh - floorf(m->leadPh);
        float s = (sg->style == 1) ? (2.f * ph - 1.f) * 0.5f + sin_t(m->leadPh * 0.5f) * 0.2f
                : (sg->style == 3) ? sin_t(m->leadPh) * 0.6f
                : sin_t(m->leadPh) * 0.5f + sin_t(m->leadPh * 3.f) * 0.15f;
        float a = s * m->leadE * 0.11f;
        L += a * 0.6f; R += a;
        m->leadE *= expf(-dt * ((sg->style == 1) ? 3.0f : 4.5f));
    }
    /* perkusja */
    if (m->kickE > 0.001f) {
        float f = 48.f + 110.f * m->kickE * m->kickE * m->kickE;
        m->kickPh += f * dt;
        float k = sin_t(m->kickPh) * m->kickE * ((sg->style == 2) ? 0.7f : 0.55f);
        L += k; R += k;
        m->kickE *= expf(-dt * ((sg->style == 2) ? 7.f : 10.f));
    }
    if (m->snE > 0.001f) {
        float n = noise() * 0.5f;
        m->snFilt += (n - m->snFilt) * 0.6f;
        float s = (n - m->snFilt * 0.3f) * 0.6f + sin_t(185.f * m->snE * 0.3f + m->tPos * 0.f) * 0.0f;
        s = s * m->snE * 0.30f + sin_t(190.f * (m->tPos + 0.0f)) * m->snE * m->snE * 0.12f;
        L += s; R += s;
        m->snE *= expf(-dt * 17.f);
    }
    if (m->clapE > 0.001f && sg->style == 2) {
        float s = noise() * m->clapE * 0.18f;
        L += s * 0.7f; R += s * 0.7f; m->clapE *= expf(-dt * 24.f);
    } else m->clapE *= expf(-dt * 24.f);
    if (m->hatE > 0.001f) {
        float n = noise(); float hp = n - m->hatNoise; m->hatNoise = n * 0.4f + m->hatNoise * 0.6f;
        float s = hp * m->hatE * 0.12f;
        L += s * 0.8f; R += s;
        m->hatE *= expf(-dt * ((sg->style == 2) ? 45.f : 32.f));
    }
    if (m->cowE > 0.001f) {
        m->cowPh += dt;
        float s = ((fmodf(m->cowPh * 587.f, 1.f) < 0.5f) ? 1.f : -1.f) * 0.5f + ((fmodf(m->cowPh * 845.f, 1.f) < 0.5f) ? 1.f : -1.f) * 0.5f;
        s *= m->cowE * 0.05f; L += s; R += s; m->cowE *= expf(-dt * 20.f);
    }
    (void)sec;
    *outL += L * vol; *outR += R * vol;
}

/* ------------------------------------------------------------------------- */
/* silnik, opony, wiatr */
static struct {
    float phase, sub, lp1, lp2, intake, rpmS, loadS, tireBp[2], tireF, gravLp, windLp, rainHp, rainLast, skidS, speedS, hornPh, limT, tick;
    float resoState[2];
} s_e;

void audio_mix(int16_t *out, int frames) {
    if (!s_ready) audio_tables_init();
    const float dt = 1.0f / AU_RATE;
    /* zdarzenia */
    while (s_qt != s_qh) { voice_start(s_q[s_qt].id, s_q[s_qt].vol); s_qt = (s_qt + 1) % QN; }

    float rpmT = g_au.rpm, loadT = g_au.load, spdT = g_au.speed, skidT = g_au.skid;
    float gravT = g_au.gravel, rainT = g_au.rain;
    int on = g_au.engineOn; float cyl = (float)(g_au.cyl > 0 ? g_au.cyl : 4);
    float pitchMul = g_au.pitch > 0 ? g_au.pitch : 1.f;
    float timbre = g_au.timbre;
    float vm = g_au.volMusic, vs = g_au.volSfx;
    int track = g_au.track, mode = g_au.mode;
    int lim = g_au.limiter > 0.f, horn = g_au.horn;
    float musVol = vm * (mode == 1 ? 0.55f : 0.9f);
    if (track < 0) track = 0;
    int mtrack = (mode == 1 || mode == 2) ? track : 0;
    if (mode == 1 && track == 0) musVol = 0;
    if (mode == 2) musVol *= 0.5f;

    for (int i = 0; i < frames; i++) {
        /* wygładzanie parametrów */
        s_e.rpmS += (rpmT - s_e.rpmS) * 0.0016f * 6.f;
        s_e.loadS += (loadT - s_e.loadS) * 0.0012f * 8.f;
        s_e.skidS += (skidT - s_e.skidS) * 0.0015f * 12.f;
        s_e.speedS += (spdT - s_e.speedS) * 0.0008f;
        float sfx = 0, eng = 0;
        if (on && (mode == 1)) {
            float rpm = s_e.rpmS; if (rpm < 300) rpm = 300;
            float fire = rpm / 60.f * cyl * 0.5f * pitchMul;
            s_e.phase += fire * dt; if (s_e.phase > 1e4f) s_e.phase -= 1e4f;
            float ld = clampf(s_e.loadS, 0, 1);
            float w = tbl_t(s_engLow, s_e.phase) * (1.f - ld * 0.8f - timbre * 0.2f) + tbl_t(s_engHigh, s_e.phase) * (ld * 0.8f + timbre * 0.2f);
            /* nierówna praca - podharmoniczna */
            s_e.sub += fire * 0.5f * dt; if (s_e.sub > 1e4f) s_e.sub -= 1e4f;
            w += sin_t(s_e.sub) * (0.22f + 0.12f * (1.f - ld));
            /* szum ssania */
            float n = noise();
            s_e.intake += (n - s_e.intake) * 0.12f;
            w += s_e.intake * (0.10f + 0.45f * ld * clampf(rpm / 6000.f, 0, 1));
            float cutoff = 0.05f + clampf(rpm / 7000.f, 0, 1) * 0.22f + ld * 0.10f + timbre * 0.05f;
            s_e.lp1 += (w - s_e.lp1) * cutoff; s_e.lp2 += (s_e.lp1 - s_e.lp2) * cutoff;
            float amp = 0.42f + 0.30f * ld;
            if (lim) { s_e.limT += dt; amp *= (fmodf(s_e.limT * 22.f, 1.f) < 0.5f) ? 1.f : 0.25f; }
            eng = s_e.lp2 * amp;
        }
        if (mode == 1) {
            /* opony */
            float sk = s_e.skidS;
            if (sk > 0.01f) {
                float n = noise();
                float f = 0.12f + 0.16f * sk + clampf(s_e.speedS / 60.f, 0, 1) * 0.05f;
                float q = 0.045f;
                float lp = s_e.tireBp[0] + f * s_e.tireBp[1];
                float hp = n - lp - q * s_e.tireBp[1] * 8.f;
                s_e.tireBp[1] += f * hp; s_e.tireBp[0] = lp;
                float sq = s_e.tireBp[1] * 1.9f;
                s_e.tireF += 1100.f * dt * (1.f + 0.6f * sk);
                float tone = sin_t(s_e.tireF) * 0.12f * sk;
                float amp = powf(sk, 1.2f) * 0.55f;
                sfx += (sq * 0.9f + tone) * amp * (1.f - gravT * 0.6f);
                s_e.gravLp += (n - s_e.gravLp) * 0.25f;
                sfx += s_e.gravLp * gravT * sk * 0.9f;
            }
            /* wiatr */
            float wn = noise();
            s_e.windLp += (wn - s_e.windLp) * 0.06f;
            float ws = clampf(s_e.speedS / 55.f, 0, 1);
            sfx += s_e.windLp * ws * ws * 0.55f;
            /* tarcie toczenia po żwirze */
            if (gravT > 0.1f && s_e.speedS > 1.f) { s_e.gravLp += (wn - s_e.gravLp) * 0.3f; sfx += s_e.gravLp * gravT * clampf(s_e.speedS / 25.f, 0, 1) * 0.25f; }
            /* przegrzanie – syk */
            if (g_au.overheat) sfx += noise() * 0.03f;
            if (horn) { s_e.hornPh += dt; float h = ((fmodf(s_e.hornPh * 415.f, 1.f) < 0.5f) ? 1.f : -1.f) + ((fmodf(s_e.hornPh * 523.f, 1.f) < 0.5f) ? 1.f : -1.f); sfx += h * 0.07f; }
        }
        if (rainT > 0.01f) {
            float n = noise(); float hp = n - s_e.rainLast; s_e.rainLast = n * 0.5f + s_e.rainLast * 0.5f;
            sfx += hp * rainT * 0.07f;
        }
        for (int v = 0; v < NVOICE; v++) if (s_voice[v].on) sfx += voice_sample(&s_voice[v], dt);
        float L = 0, R = 0;
        if (musVol > 0.001f) music_mix(&L, &R, dt, mtrack, musVol * 0.9f);
        float sf = (eng + sfx) * vs * 1.15f;
        L += sf; R += sf;
        /* miękkie ograniczenie */
        L = L / (1.f + absf_(L) * 0.6f) * 1.35f; R = R / (1.f + absf_(R) * 0.6f) * 1.35f;
        L = clampf(L, -1, 1); R = clampf(R, -1, 1);
        out[i * 2] = (int16_t)(L * 30000.f); out[i * 2 + 1] = (int16_t)(R * 30000.f);
    }
}

/* ------------------------------------------------------------------------- */
#ifdef SFR_PSP
static volatile int s_run = 0;
static int s_thid = -1;
static int16_t s_buf[2][AU_FRAMES * 2] __attribute__((aligned(64)));

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AU_FRAMES, PSP_AUDIO_FORMAT_STEREO);
    if (ch < 0) { s_run = 0; return 0; }
    int cur = 0;
    while (s_run) {
        audio_mix(s_buf[cur], AU_FRAMES);
        sceAudioOutputBlocking(ch, PSP_AUDIO_VOLUME_MAX, s_buf[cur]);
        cur ^= 1;
    }
    sceAudioChRelease(ch);
    return 0;
}
void audio_init(void) {
    audio_tables_init();
    g_au.volMusic = 0.6f; g_au.volSfx = 0.8f; g_au.pitch = 1.f; g_au.cyl = 4;
    s_run = 1;
    s_thid = sceKernelCreateThread("sfr_audio", audio_thread, 0x12, 0x10000, PSP_THREAD_ATTR_USER, NULL);
    if (s_thid >= 0) sceKernelStartThread(s_thid, 0, NULL);
}
void audio_shutdown(void) {
    s_run = 0;
    if (s_thid >= 0) { sceKernelWaitThreadEnd(s_thid, NULL); sceKernelDeleteThread(s_thid); s_thid = -1; }
}
#else
void audio_init(void) { audio_tables_init(); g_au.volMusic = 0.6f; g_au.volSfx = 0.8f; g_au.pitch = 1.f; g_au.cyl = 4; }
void audio_shutdown(void) {}
#endif
