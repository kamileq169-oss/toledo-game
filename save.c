#include "save.h"
#ifdef SFR_PSP
#include <pspiofilemgr.h>
#endif

#define SAVE_MAGIC 0x53465232u
#define SAVE_VER 3u

static char g_path[300] = "save.dat";
static char g_alt[300] = "";

void save_set_path(const char *argv0) {
    if (!argv0) return;
    const char *slash = strrchr(argv0, '/');
    if (slash) {
        size_t n = (size_t)(slash - argv0 + 1);
        if (n < sizeof g_path - 16) { memcpy(g_path, argv0, n); strcpy(g_path + n, "save.dat"); }
    }
#ifdef SFR_PSP
    strcpy(g_alt, "ms0:/PSP/SAVEDATA/SFRIDE00/save.dat");
#endif
}

void save_defaults(SaveData *s) {
    memset(s, 0, sizeof *s);
    s->magic = SAVE_MAGIC; s->version = SAVE_VER;
    s->credits = 600;
    s->selected = 0;
    for (int i = 0; i < NUM_CARS; i++) carstate_default(&s->cars[i], i);
    s->set.gearMode = 1; s->set.assist = 1; s->set.timeOfDay = 1; s->set.weather = 0;
    s->set.music = 1; s->set.musicVol = 6; s->set.sfxVol = 8; s->set.mph = 0; s->set.showFps = 0;
    s->set.camDefault = 0; s->set.steerSens = 3; s->set.skid = 1; s->set.particles = 1;
}

uint32_t save_checksum(const SaveData *s) {
    const uint8_t *p = (const uint8_t *)s;
    size_t n = sizeof *s - sizeof s->checksum;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static int try_read(const char *path, SaveData *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    SaveData tmp;
    size_t r = fread(&tmp, 1, sizeof tmp, f);
    fclose(f);
    if (r != sizeof tmp) return 0;
    if (tmp.magic != SAVE_MAGIC || tmp.version != SAVE_VER) return 0;
    if (tmp.checksum != save_checksum(&tmp)) return 0;
    if (tmp.selected < 0 || tmp.selected >= NUM_CARS || !tmp.cars[tmp.selected].owned) return 0;
    *out = tmp;
    return 1;
}

int save_load(SaveData *s) {
    if (try_read(g_path, s)) return 1;
    if (g_alt[0] && try_read(g_alt, s)) return 1;
    return 0;
}

static int try_write(const char *path, const SaveData *s) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    size_t w = fwrite(s, 1, sizeof *s, f);
    fclose(f);
    return w == sizeof *s;
}

int save_write(const SaveData *s) {
    SaveData t = *s;
    t.magic = SAVE_MAGIC; t.version = SAVE_VER;
    t.checksum = save_checksum(&t);
    if (try_write(g_path, &t)) return 1;
#ifdef SFR_PSP
    sceIoMkdir("ms0:/PSP/SAVEDATA/SFRIDE00", 0777);
    if (g_alt[0] && try_write(g_alt, &t)) return 1;
#endif
    return 0;
}
