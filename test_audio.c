#include "../src/audio.h"
#include <time.h>
static void wav(const char *fn, int16_t *d, int frames) {
    FILE *f = fopen(fn, "wb"); uint32_t dl = frames * 4, sr = AU_RATE, br = sr * 4; uint16_t ch = 2, bits = 16, fmt = 1, ba = 4; uint32_t sz = 36 + dl, sixteen = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&sixteen, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f); fwrite(d, 4, frames, f); fclose(f);
}
static double rms(int16_t *d, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)d[i] * d[i]; return sqrt(s / n) / 32768.0; }
/* szacowanie dominującej częstotliwości przez autokorelację */
static float dom(int16_t *d, int frames) {
    float best = 0; int bl = 0;
    for (int lag = 80; lag < 900; lag++) { double s = 0; for (int i = 0; i + lag < frames; i += 2) s += (double)d[i*2] * d[(i+lag)*2]; if (s > best) { best = (float)s; bl = lag; } }
    return bl ? (float)AU_RATE / bl : 0;
}
int main(void) {
    audio_init();
    static int16_t buf[AU_RATE * 2 * 2];
    int frames = AU_RATE;
    /* silnik 3000 rpm, 4 cyl => 100 Hz zapłonów */
    g_au.mode = 1; g_au.engineOn = 1; g_au.cyl = 4; g_au.rpm = 3000; g_au.load = 0.5f; g_au.volSfx = 1; g_au.volMusic = 0; g_au.pitch = 1;
    for (int b = 0; b < frames / AU_FRAMES; b++) audio_mix(buf + b * AU_FRAMES * 2, AU_FRAMES);
    int16_t *tail = buf + (frames / 2) * 2;
    printf("engine 3000rpm: rms %.3f dominant ~%.0f Hz (expect ~100)\n", rms(tail, frames), dom(tail, frames / 2));
    wav("/tmp/engine.wav", buf, frames);
    g_au.rpm = 6000;
    for (int b = 0; b < frames / AU_FRAMES; b++) audio_mix(buf + b * AU_FRAMES * 2, AU_FRAMES);
    tail = buf + (frames / 2) * 2;
    printf("engine 6000rpm: rms %.3f dominant ~%.0f Hz (expect ~200)\n", rms(tail, frames), dom(tail, frames / 2));
    /* opony */
    g_au.rpm = 3000; g_au.skid = 1; g_au.speed = 20;
    for (int b = 0; b < frames / AU_FRAMES; b++) audio_mix(buf + b * AU_FRAMES * 2, AU_FRAMES);
    printf("with skid: rms %.3f\n", rms(buf + frames, frames));
    /* sfx */
    g_au.skid = 0;
    for (int id = 0; id < SFX_COUNT; id++) {
        sfx_play(id, 1.f);
        double pk = 0; int16_t *bb = buf;
        for (int b = 0; b < 4; b++) { audio_mix(bb, AU_FRAMES); for (int i = 0; i < AU_FRAMES * 2; i++) pk = fmax(pk, fabs(bb[i] / 32768.0)); bb += AU_FRAMES * 2; }
        for (int b = 0; b < 200; b++) audio_mix(buf, AU_FRAMES);
        printf("sfx %2d peak %.2f\n", id, pk);
    }
    /* muzyka – 4 utwory po 20s: sprawdź NaN/clip */
    g_au.engineOn = 0; g_au.mode = 2; g_au.volMusic = 1.f;
    for (int tr = 0; tr < 4; tr++) {
        g_au.track = tr; double pk = 0, e = 0; long n = 0; int bad = 0;
        static int16_t big[AU_RATE * 2 * 16]; int fr = AU_RATE * 16;
        for (int b = 0; b < fr / AU_FRAMES; b++) audio_mix(big + b * AU_FRAMES * 2, AU_FRAMES);
        for (int i = 0; i < fr * 2; i++) { double v = big[i] / 32768.0; pk = fmax(pk, fabs(v)); e += v * v; n++; if (big[i] == 32767 || big[i] == -32768) bad++; }
        printf("music track %d: peak %.2f rms %.3f clipped %d\n", tr, pk, sqrt(e / n), bad);
        char fn[64]; sprintf(fn, "/tmp/music%d.wav", tr); wav(fn, big, fr);
    }
    /* wydajność */
    clock_t t0 = clock(); g_au.mode = 1; g_au.engineOn = 1; g_au.track = 1; g_au.skid = 0.6f;
    for (int b = 0; b < 2000; b++) audio_mix(buf, AU_FRAMES);
    double sec = (double)(clock() - t0) / CLOCKS_PER_SEC; double audioSec = 2000.0 * AU_FRAMES / AU_RATE;
    printf("perf: %.2fs CPU for %.1fs audio on this machine (x%.0f realtime)\n", sec, audioSec, audioSec / sec);
    puts("AUDIO OK");
    return 0;
}
