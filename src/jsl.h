// JS LAUNCHER: estado compartilhado, configuracoes e interfaces (skins).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <SDL2/SDL.h>

#include "apps.h"
#include "fx.h"
#include "gfx.h"
#include "platform.h"
#include "sysinfo.h"

#define JSL_VERSION   "3.07"
#define SELF_TITLE_ID "JSLN00001"

// Telas do menu, na mesma ordem do preview.
typedef enum { PG_HOME, PG_LIBRARY, PG_PKG, PG_DLC, PG_UPDATES, PG_STORAGE, PG_SETTINGS, PG_COUNT } Page;
extern const char*  PAGE_NAMES[PG_COUNT];
extern const char*  PAGE_SUBS[PG_COUNT];
extern const IconId PAGE_ICONS[PG_COUNT];

// Mesma ordem da central INTERFACE do preview.
typedef enum {
    SKIN_VISION, SKIN_CLASSIC, SKIN_RETRO, SKIN_GLASS, SKIN_COUNT
} SkinId;

typedef enum { FAM_ORIGINAL, FAM_RETRO, FAM_HOME, FAM_GREEN, FAM_COUNT } Family;

// Opcoes de cada interface (como no painel de detalhes da central).
typedef struct {
    int accent;   // 0..3 (indice em Skin.accents)
    int motion;   // 0 parado .. 3 intenso
    int size;     // 0 P, 1 M, 2 G (tamanho das capas)
    int extra;    // opcao propria (ver Skin.extra_label)
} SkinOpt;

typedef struct {
    int     skin;           // aplicada
    int     preferred;      // -1 = nenhuma
    int     previous;       // -1 = nenhuma
    int     sort;           // SortMode
    SkinOpt opt[SKIN_COUNT];
} Settings;

// Cores e cantos usados pelas paginas compartilhadas.
typedef struct {
    SDL_Color accent, text, muted, panel, line, sel;
    int radius, tile_radius;
} Theme;

typedef struct {
    const char* name;
    const char* tagline;
    const char* description;
    Family      family;
    uint32_t    accents[4];        // 0xRRGGBB, o primeiro e o padrao
    const char* extra_label;
    const char* extra_hint;
    int         extra_default;
    int         font_reg, font_bold;
    Theme       theme;             // accent e substituido pela cor escolhida
    FxMode      fx;
    void (*enter)(void);
    void (*input)(uint32_t btn);   // so na tela inicial
    void (*draw_static)(void);     // partes paradas (vao para a camada de fundo)
    void (*draw)(void);            // o que muda a cada quadro
    SDL_Rect    page_area;         // onde Biblioteca/Configuracoes aparecem
} Skin;

typedef struct {
    AppEntry apps[APP_MAX];
    int      count;
    int      recent[APP_MAX];      // indices em apps[], mais recentes primeiro
    Settings set;
    Page     page;
    bool     jb_ok;

    int      cur;                  // interface em uso agora (aplicada ou em previa)
    int      preview;              // -1 ou interface em previa
    uint32_t preview_until;
    int      banner_btn;
    Theme    th;                   // tema da interface atual com a cor escolhida

    int   lib_sel;  float lib_scroll;
    int   list_sel[PG_COUNT]; float list_scroll[PG_COUNT];   // listas dos gerenciadores
    // configuracoes
    int   st_zone, st_tab, st_card, st_det;
    int   ic_sel;                  // interface escolhida na central

    char     toast[160];
    uint32_t toast_until;

    uint32_t now;  float t, dt;
    char     clock[8], date[16];

    SDL_Surface* bg;
    bool         layer_dirty;
    SDL_Surface* logo; int logo_w, logo_h;

    // biblioteca: modo, filtro, pesquisa por letra, barra de ferramentas, favoritos
    int   lib_mode;                // 0 grade, 1 lista
    int   lib_filter;              // ver LIB_FILTER_NAMES
    int   lib_letter;              // 0 tudo, 1..26 A..Z, 27 numeros/outros
    int   lib_zone, lib_tool;      // 0 conteudo, 1 barra de ferramentas, 2 escolhendo a letra
    int   lib_pick;
    char  favs[128][APP_ID_LEN];
    int   fav_count;
    // painel de detalhes (tela inicial) e transicao de pagina
    bool     details;
    int      det_btn;
    uint32_t page_at;
    int      page_dy;              // deslocamento vertical da pagina durante a transicao
    SDL_Rect area;                 // area das paginas definida pela interface (w = 0: usa page_area)

    // estado livre para a interface atual
    int   zone, sel, menu, btn, cat, item[8];
    float ax, acat, aitem, k[64];
} App;

extern App G;
extern const Skin* SKINS[SKIN_COUNT];
extern const char* FAMILY_NAMES[FAM_COUNT];

static inline const Skin*  skin(void)    { return SKINS[G.cur]; }
static inline const Theme* theme(void)   { return &G.th; }
static inline SkinOpt*     opt(void)     { return &G.set.opt[G.cur]; }
// Movimento: so particulas leves por cima da camada parada. g_motion_off = protecao contra lentidao.
extern bool g_motion_off;
#define JSL_STATIC_BG 0
static inline int          motion(void)  { return (JSL_STATIC_BG || g_motion_off) ? 0 : G.set.opt[G.cur].motion; }
static inline float        csz(void)     { static const float s[3] = { 0.85f, 1.f, 1.18f }; return s[G.set.opt[G.cur].size]; }
SDL_Color hexc(uint32_t rgb, int a);
SDL_Color skin_accent(int id);

// core.c
void settings_load(void);
void settings_save(void);
void app_reload(void);
void app_use_skin(int id);             // monta a interface (sem mudar a aplicada)
void app_apply_skin(int id);           // aplica e salva (guarda a anterior)
void app_start_preview(int id);
void app_end_preview(bool apply);
void app_set_option(int id, int field, int delta);   // 0 cor, 1 movimento, 2 tamanho, 3 extra
void app_go(Page p);
void app_launch(int idx);
void app_toast(const char* msg);
void app_cycle_sort(int delta);
const char* sort_name(void);
const char* motion_name(int m);
const AppEntry* recent_app(int i);
int  recent_index(int i);
float approach(float cur, float target, float speed);

// icones dos apps
void icons_reset(void);
void draw_app_icon(int idx, int x, int y, int size, int rad, int alpha);
void draw_app_art(int idx, int x, int y, int w, int h, int alpha);   // icone "esticado" como arte de fundo

// rastreio do primeiro quadro (mostra na tela o pedaco que vai ser desenhado)
extern void (*g_trace_fn)(const char*);
static inline void trace(const char* s) { if (g_trace_fn) g_trace_fn(s); }

extern bool g_media_pending;

// pecas comuns
void draw_toast(void);
void draw_legend(int y, SDL_Color c, const char* text);
void draw_logo(int x, int cy, int w, int alpha);
void draw_banner(void);
void draw_skin_thumb(int id, int x, int y, int w, int h);

int  nav_pick(const SDL_Rect* r, int n, int cur, int dx, int dy);

// paginas compartilhadas (pages.c)
bool pages_input(uint32_t btn);
void page_draw(void);

// interfaces
extern const Skin SKIN_DEF_VISION, SKIN_DEF_CLASSIC, SKIN_DEF_RETRO, SKIN_DEF_GLASS;
// favoritos e filtros da biblioteca
void fav_load(void);
bool fav_has(const char* title_id);
void fav_toggle(const char* title_id);
extern const char* LIB_FILTER_NAMES[];
#define LIB_FILTER_COUNT 6
int  lib_view(int* out);           // indices de G.apps que passam no filtro/pesquisa
bool app_is_game(const AppEntry* a);
// animacoes curtas: redesenha ate este instante mesmo sem movimento
extern uint32_t g_anim_until;
void anim_kick(uint32_t ms);
void retro_towers(int x, int y, int w, int h, float scale, int alpha);
