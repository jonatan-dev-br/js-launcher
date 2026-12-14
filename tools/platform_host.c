// Simulador no PC (SDL2): teclado como controle + roteiro de teste.
//   JSL_KEYS="R R D X ..."  (um botao a cada 12 quadros)  R L U D X O T S 1 2 M
//   JSL_SHOTS="40:a.bmp 90:b.bmp"  (screenshots em quadros especificos)
#include "platform.h"
#include <sys/statvfs.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <SDL2/SDL.h>

static char     g_keys[1024];
static int      g_key_pos;
static uint32_t g_frame;
static uint32_t g_pending;

bool plat_init(void)
{
    const char* k = getenv("JSL_KEYS");
    snprintf(g_keys, sizeof(g_keys), "%s", k ? k : "");
    return true;
}

void plat_hide_splash(void) {}
bool plat_jailbreak(void) { return true; }
int  plat_launch(const char* id) { printf("[host] abrir %s\n", id); return 0; }

static uint32_t map_char(char c)
{
    switch (c) {
    case 'R': return BTN_RIGHT;  case 'L': return BTN_LEFT;
    case 'U': return BTN_UP;     case 'D': return BTN_DOWN;
    case 'X': return BTN_CROSS;  case 'O': return BTN_CIRCLE;
    case 'T': return BTN_TRIANGLE; case 'S': return BTN_SQUARE;
    case '1': return BTN_L1;     case '2': return BTN_R1;
    case 'M': return BTN_OPTIONS;
    }
    return 0;
}

uint32_t plat_buttons(uint32_t now)
{
    (void)now;
    uint32_t b = g_pending;
    g_pending = 0;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) exit(0);
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
            case SDLK_RIGHT: b |= BTN_RIGHT; break;  case SDLK_LEFT: b |= BTN_LEFT; break;
            case SDLK_UP: b |= BTN_UP; break;        case SDLK_DOWN: b |= BTN_DOWN; break;
            case SDLK_RETURN: b |= BTN_CROSS; break; case SDLK_ESCAPE: b |= BTN_CIRCLE; break;
            case SDLK_q: b |= BTN_L1; break;         case SDLK_e: b |= BTN_R1; break;
            case SDLK_t: b |= BTN_TRIANGLE; break;   case SDLK_s: b |= BTN_SQUARE; break;
            case SDLK_m: b |= BTN_OPTIONS; break;
            }
        }
    }
    // roteiro: um botao a cada 12 quadros, depois de 30 quadros de espera
    if (g_frame > 30 && (g_frame % 12) == 0) {
        while (g_keys[g_key_pos] == ' ') g_key_pos++;
        if (g_keys[g_key_pos]) {
            char c = g_keys[g_key_pos++];
            if (c == '.') return b;          // '.' = esperar
            b |= map_char(c);
        }
    }
    return b;
}

void plat_time(PlatTime* t)
{
    time_t now = time(NULL);
    struct tm* tm = localtime(&now);
    t->year = tm->tm_year + 1900; t->month = tm->tm_mon + 1; t->day = tm->tm_mday;
    t->hour = tm->tm_hour; t->minute = tm->tm_min;
}

const char* plat_asset(const char* rel)
{
    static char buf[4][256];
    static int i;
    i = (i + 1) & 3;
    snprintf(buf[i], sizeof(buf[i]), "./%s", rel);
    return buf[i];
}

const char* plat_data_dir(void) { mkdir("./data", 0777); return "./data"; }
const char* plat_apps_root(void) { return "./fake"; }

bool plat_after_frame(void* window, uint32_t frame)
{
    g_frame = frame;
    const char* shots = getenv("JSL_SHOTS");
    if (shots) {
        char want[32];
        snprintf(want, sizeof(want), "%u:", frame);
        const char* p = strstr(shots, want);
        if (p && (p == shots || p[-1] == ' ')) {
            p += strlen(want);
            char name[128]; int n = 0;
            while (p[n] && p[n] != ' ' && n < 127) { name[n] = p[n]; n++; }
            name[n] = 0;
            SDL_SaveBMP(SDL_GetWindowSurface((SDL_Window*)window), name);
        }
    }
    const char* end = getenv("JSL_FRAMES");
    if (end && frame >= (uint32_t)atoi(end)) return false;
    return true;
}

bool plat_disk(const char* path, long long* total, long long* avail)
{
    char full[300];
    snprintf(full, sizeof(full), "%s%s", plat_apps_root(), path);
    struct statvfs v;
    if (statvfs(full, &v) != 0 || v.f_blocks == 0) return false;
    *total = (long long)v.f_blocks * (long long)v.f_frsize;
    *avail = (long long)v.f_bavail * (long long)v.f_frsize;
    return true;
}
