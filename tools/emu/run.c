// Headless runner for the mGBA libretro core: runs a ROM for N frames with
// scripted input, saving screenshots (PPM) and the work RAM at chosen frames.
//   run <core.so> <rom.gba> <frames> [shot_every] [outdir] [keys]
// Set DUMP_AT=<frame> to dump the memory regions after that frame.
// Set PEEK="chain;chain..." (and PEEK_EVERY=<n>, default 1) to print values to
// stdout: a chain "addr,off1,off2,..." reads v=*addr, then v=*(v+off) for each
// offset, and prints v (a null pointer on the way prints 0).
// Set STEER="frame:tx,ty;frame:tx,ty..." with STEER_X and STEER_Y (PEEK-style
// chains giving 24.8 fixed-point positions) to steer from that frame toward
// (tx, ty) pixels with the D-pad, holding L to rise (the fly cheat). The keys
// used are printed as "keys <script>" so another ROM can replay them.
// Set STATE_AT=<frame> to write the core's savestate as <dir>/state_<frame>.ss
// (LOAD_STATE=<frame>:<file> starts from one).
// after that frame (mGBA can load it: mgba -t <file>).
// Set POKE="frame:chain=value[/4];..." to write memory (see poke() below), e.g.
// to turn on a cheat flag or move the player.
// keys: "frame:mask,frame:mask..." where mask is the libretro joypad bits
// (A=8 B=0 START=3 SELECT=2 UP=4 DOWN=5 LEFT=6 RIGHT=7 L=10 R=11).
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct retro_game_info { const char* path; const void* data; size_t size; const char* meta; };
typedef bool (*env_t)(unsigned, void*);
#define ENV_GET_LOG_INTERFACE 27
#define ENV_SET_PIXEL_FORMAT 10
#define ENV_GET_SYSTEM_DIRECTORY 9
#define ENV_GET_SAVE_DIRECTORY 31
#define ENV_GET_VARIABLE 15
struct log_cb { void (*log)(int, const char*, ...); };
#define ENV_SET_MEMORY_MAPS (36 | 0x10000)
struct mem_desc { uint64_t flags; void* ptr; size_t offset, start, select, disconnect, len; const char* space; };
struct mem_map { const struct mem_desc* d; unsigned n; };
static struct mem_desc regions[64]; static unsigned nregions;

static unsigned width, height; static const void* lastFrame; static size_t lastPitch;
static unsigned keys;
static void logf_(int level, const char* fmt, ...) {
    if (level < 2) return;
    va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
}
static bool env(unsigned cmd, void* data) {
    switch (cmd) {
    case ENV_SET_PIXEL_FORMAT: return *(int*)data == 2;  // RGB565
    case ENV_SET_MEMORY_MAPS: {
        const struct mem_map* m = data;
        for (unsigned i = 0; i < m->n && nregions < 64; ++i) regions[nregions++] = m->d[i];
        return true;
    }
    case ENV_GET_LOG_INTERFACE: ((struct log_cb*)data)->log = logf_; return true;
    case ENV_GET_SYSTEM_DIRECTORY: case ENV_GET_SAVE_DIRECTORY: *(const char**)data = "/tmp"; return true;
    default: return false;
    }
}
static void video(const void* d, unsigned w, unsigned h, size_t pitch) {
    if (d) { lastFrame = d; width = w; height = h; lastPitch = pitch; }
}
static void audio(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t audio_batch(const int16_t* d, size_t f) { (void)d; return f; }
static void poll(void) {}
static int16_t input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
    (void)idx; if (port || dev != 1) return 0;
    if (id == 256) return (int16_t)keys;  // RETRO_DEVICE_ID_JOYPAD_MASK
    return (keys >> id) & 1;
}
// Every mapped region (EWRAM, IWRAM, I/O, palette, VRAM, OAM...) as
// <dir>/mem_<frame>_<address>.bin.
static void dump(const char* dir, int frame) {
    for (unsigned i = 0; i < nregions; ++i) {
        const struct mem_desc* r = &regions[i];
        if (!r->ptr || !r->len) continue;
        char p[512]; snprintf(p, sizeof p, "%s/mem_%05d_%08zx.bin", dir, frame, r->start);
        FILE* o = fopen(p, "wb"); if (!o) continue;
        fwrite((const char*)r->ptr + r->offset, 1, r->len, o); fclose(o);
    }
}
// A 32-bit read through the memory map; 0 outside it.
static uint32_t rd32(uint32_t a) {
    for (unsigned i = 0; i < nregions; ++i) {
        const struct mem_desc* r = &regions[i];
        if (!r->ptr || !r->len || a < r->start || a - r->start + 4 > r->len) continue;
        const size_t o = a - r->start;
        uint32_t v; memcpy(&v, (const char*)r->ptr + r->offset + o, 4); return v;
    }
    return 0;
}
static void wr(uint32_t a, uint32_t v, int size) {
    for (unsigned i = 0; i < nregions; ++i) {
        const struct mem_desc* r = &regions[i];
        if (!r->ptr || !r->len || a < r->start || a - r->start + size > r->len) continue;
        memcpy((uint8_t*)r->ptr + r->offset + (a - r->start), &v, size); return;
    }
}
// "frame:addr,off1,...,offN=value[/4]": v=*addr, v=*(v+off) for all but the
// last offset, then write a byte (or 4 bytes with /4) at v+offN. Once, before
// the frame; "frame+:" writes before every frame from then on.
static void poke(const char* spec, int frame) {
    while (*spec) {
        char* e; int fr = (int)strtol(spec, &e, 0); int every = *e == '+'; if (every) ++e;
        uint32_t a = (uint32_t)strtoul(e + 1, &e, 0);
        long offs[16]; int n = 0;
        while (*e == ',' && n < 16) offs[n++] = strtol(e + 1, &e, 0);
        uint32_t v = (uint32_t)strtoul(e + 1, &e, 0); int size = 1;
        if (*e == '/') size = (int)strtol(e + 1, &e, 0);
        if (frame == fr || (every && frame > fr)) {
            if (n) { a = rd32(a); for (int k = 0; k < n - 1 && a; ++k) a = rd32(a + (uint32_t)offs[k]); if (a) a += (uint32_t)offs[n - 1]; }
            if (a) wr(a, v, size);
        }
        if (*e != ';') break;
        spec = e + 1;
    }
}
static int32_t chain(const char* spec) {
    char* e; uint32_t v = rd32((uint32_t)strtoul(spec, &e, 0));
    while (*e == ',') { long off = strtol(e + 1, &e, 0); v = v ? rd32(v + (uint32_t)off) : 0; }
    return (int32_t)v;
}
static void peek(const char* spec, int frame) {
    printf("%d", frame);
    while (*spec) {
        char* e; uint32_t v = rd32((uint32_t)strtoul(spec, &e, 0));
        while (*e == ',') { long off = strtol(e + 1, &e, 0); v = v ? rd32(v + (uint32_t)off) : 0; }
        printf(" %d", (int32_t)v);
        if (*e != ';') break;
        spec = e + 1;
    }
    printf("\n");
}
static void shot(const char* dir, int frame) {
    if (!lastFrame) return;
    char path[512]; snprintf(path, sizeof path, "%s/frame%05d.ppm", dir, frame);
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%u %u\n255\n", width, height);
    for (unsigned y = 0; y < height; ++y) {
        const uint16_t* row = (const uint16_t*)((const char*)lastFrame + y * lastPitch);
        for (unsigned x = 0; x < width; ++x) {
            uint16_t p = row[x]; unsigned char c[3] = {(p >> 11) << 3, ((p >> 5) & 63) << 2, (p & 31) << 3};
            fwrite(c, 1, 3, f);
        }
    }
    fclose(f);
}
#define SYM(ret, n, args) ret (*n) args = (ret (*) args)dlsym(core, #n); if (!n) { fprintf(stderr, "no %s\n", #n); return 1; }
int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage\n"); return 2; }
    void* core = dlopen(argv[1], RTLD_NOW); if (!core) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    SYM(void, retro_set_environment, (env_t)) SYM(void, retro_set_video_refresh, (void*))
    SYM(void, retro_set_audio_sample, (void*)) SYM(void, retro_set_audio_sample_batch, (void*))
    SYM(void, retro_set_input_poll, (void*)) SYM(void, retro_set_input_state, (void*))
    SYM(void, retro_init, (void)) SYM(bool, retro_load_game, (const struct retro_game_info*))
    SYM(void, retro_run, (void)) SYM(void*, retro_get_memory_data, (unsigned))
    SYM(size_t, retro_get_memory_size, (unsigned))
    SYM(size_t, retro_serialize_size, (void)) SYM(bool, retro_serialize, (void*, size_t))
    SYM(bool, retro_unserialize, (const void*, size_t))
    retro_set_environment(env); retro_set_video_refresh((void*)video);
    retro_set_audio_sample((void*)audio); retro_set_audio_sample_batch((void*)audio_batch);
    retro_set_input_poll((void*)poll); retro_set_input_state((void*)input);
    retro_init();
    FILE* f = fopen(argv[2], "rb"); if (!f) { perror(argv[2]); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    void* rom = malloc(n); if (fread(rom, 1, n, f) != (size_t)n) { fprintf(stderr, "short read\n"); return 1; } fclose(f);
    struct retro_game_info gi = {argv[2], rom, (size_t)n, NULL};
    if (!retro_load_game(&gi)) { fprintf(stderr, "load failed\n"); return 1; }
    int frames = atoi(argv[3]); int every = argc > 4 ? atoi(argv[4]) : 0;
    // DUMP_AT=<frame>: write every memory region after that frame.
    const char* da = getenv("DUMP_AT"); int dumpAt = da ? atoi(da) : -1;
    const char* sa = getenv("STATE_AT"); int stateAt = sa ? atoi(sa) : -1;
    const char* pk = getenv("PEEK"); const char* pe = getenv("PEEK_EVERY");
    int peekEvery = pe ? atoi(pe) : 1;
    const char* pokes = getenv("POKE");
    const char* steer = getenv("STEER"); static char keylog[1 << 20]; int keylog_len = 0, logged = 0;
    const char* dir = argc > 5 ? argv[5] : "."; const char* script = argc > 6 ? argv[6] : "";
    // LOAD_STATE=<frame>:<file>: start from a STATE_AT savestate made at that
    // frame (the key script keeps its frame numbers; keys start released).
    int first = 0;
    const char* ls = getenv("LOAD_STATE");
    if (ls) {
        first = atoi(ls); const char* path = strchr(ls, ':');
        FILE* sf = path ? fopen(path + 1, "rb") : NULL;
        if (!sf) { fprintf(stderr, "LOAD_STATE: cannot open\n"); return 1; }
        fseek(sf, 0, SEEK_END); long sn = ftell(sf); fseek(sf, 0, SEEK_SET);
        void* sb = malloc(sn);
        if (fread(sb, 1, sn, sf) != (size_t)sn || !retro_unserialize(sb, sn)) { fprintf(stderr, "LOAD_STATE failed\n"); return 1; }
        fclose(sf); free(sb);
    }
    for (int i = first; i < frames; ++i) {
        // apply key changes scheduled for this frame
        const char* s = script;
        while (*s) { int fr = atoi(s); const char* c = strchr(s, ':'); if (!c) break;
            unsigned m = (unsigned)strtoul(c + 1, NULL, 0); if (fr == i) keys = m;
            s = strchr(c, ','); if (!s) break; ++s; }
        if (steer) {
            // the latest target whose frame has come
            int tf = -1, tx = 0, ty = 0; const char* q = steer;
            while (*q) {
                char* e; int f = (int)strtol(q, &e, 0); int x = (int)strtol(e + 1, &e, 0);
                int y = (int)strtol(e + 1, &e, 0);
                if (f <= i) { tf = f; tx = x; ty = y; }
                if (*e != ';') break;
                q = e + 1;
            }
            if (tf >= 0 && tx >= 0) {  // a target with x < 0 hands control back to the script
                const int x = chain(getenv("STEER_X")) >> 8, y = chain(getenv("STEER_Y")) >> 8;
                unsigned m = 0;
                if (tx - x > 3) m |= 1u << 7; else if (x - tx > 3) m |= 1u << 6;
                if (y - ty > 3) m |= 1u << 10;
                if (m != keys || !logged) {
                    keys = m; logged = 1;
                    keylog_len += snprintf(keylog + keylog_len, sizeof keylog - keylog_len, ",%d:%u", i, m);
                }
            }
        }
        if (pokes) poke(pokes, i);
        retro_run();
        if (dumpAt == i + 1) dump(dir, i + 1);
        if (stateAt == i + 1) {
            size_t n = retro_serialize_size(); void* buf = malloc(n);
            if (buf && retro_serialize(buf, n)) {
                char p[512]; snprintf(p, sizeof p, "%s/state_%05d.ss", dir, i + 1);
                FILE* o = fopen(p, "wb"); if (o) { fwrite(buf, 1, n, o); fclose(o); }
            }
            free(buf);
        }
        if (pk && (i + 1) % peekEvery == 0) peek(pk, i + 1);
        if (every && (i + 1) % every == 0) shot(dir, i + 1);
    }
    shot(dir, frames);
    if (steer) printf("keys %s\n", keylog + (keylog_len ? 1 : 0));
    // work RAM (id 2 = system RAM: EWRAM on mGBA)
    void* ram = retro_get_memory_data(2); size_t rs = retro_get_memory_size(2);
    if (ram) { char p[512]; snprintf(p, sizeof p, "%s/ewram.bin", dir); FILE* o = fopen(p, "wb"); fwrite(ram, 1, rs, o); fclose(o); }
    return 0;
}
