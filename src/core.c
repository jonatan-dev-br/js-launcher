#include "jsl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

App G;
bool g_motion_off;
void (*g_trace_fn)(const char*);
const Skin* SKINS[SKIN_COUNT] = { &SKIN_DEF_VISION, &SKIN_DEF_CLASSIC, &SKIN_DEF_RETRO, &SKIN_DEF_GLASS };

const char* PAGE_NAMES[PG_COUNT] = { "In\xC3\xAD" "cio", "Biblioteca", "Gerenciador PKG", "DLC Manager", "Updates Manager", "Storage Manager", "Configura\xC3\xA7\xC3\xB5" "es" };
const char* PAGE_SUBS[PG_COUNT] = {
    "Vis\xC3\xA3o geral do seu console", "Seus jogos e aplicativos", "Pacotes encontrados no console e no USB",
    "Conte\xC3\xBA" "do adicional instalado por jogo", "Vers\xC3\xB5" "es instaladas e atualiza\xC3\xA7\xC3\xB5" "es",
    "Espa\xC3\xA7o livre no console e nos pendrives", "Interface, biblioteca e sobre",
};
const IconId PAGE_ICONS[PG_COUNT] = { IC_HOME, IC_GRID, IC_BOX, IC_PUZZLE, IC_REFRESH, IC_DRIVE, IC_GEAR };
const char* FAMILY_NAMES[FAM_COUNT] = { "Original Collection", "Retro Collection", "Home Console Collection", "Green Collection" };

static const char* MOTION_NAMES[] = { "Parado", "Suave", "Normal", "Intenso" };
static const char* SORT_NAMES[]   = { "Nome", "Title ID", "Mais recentes" };

const char* motion_name(int m) { return MOTION_NAMES[m & 3]; }
const char* sort_name(void) { return SORT_NAMES[G.set.sort]; }

SDL_Color hexc(uint32_t rgb, int a) { return rgba((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, a); }
SDL_Color skin_accent(int id) { return hexc(SKINS[id]->accents[G.set.opt[id].accent & 3], 255); }

float approach(float cur, float target, float speed)
{
    float k = G.dt * speed;
    if (k > 1) k = 1;
    if (motion() == 0) k = 1;   // sem animacao: vai direto
    return cur + (target - cur) * k;
}

// ---------------------------------------------------------------------------
// Configuracoes (texto simples em /data/JSLauncher/settings.txt)
// ---------------------------------------------------------------------------

static const char* settings_path(void)
{
    static char p[256];
    snprintf(p, sizeof(p), "%s/settings.txt", plat_data_dir());
    return p;
}

void settings_load(void)
{
    G.set.skin = SKIN_GLASS; G.set.preferred = -1; G.set.previous = -1; G.set.sort = SORT_BY_NAME;
    for (int i = 0; i < SKIN_COUNT; i++) {
        G.set.opt[i].accent = 0; G.set.opt[i].motion = 2; G.set.opt[i].size = 1;
        G.set.opt[i].extra = SKINS[i]->extra_default;
    }
    FILE* f = fopen(settings_path(), "r");
    if (!f) return;
    char line[96];
    bool v4 = false;
    while (fgets(line, sizeof(line), f)) {
        int v, id, a, m, s, e;
        if (!strncmp(line, "layout=4", 8)) v4 = true;
        if (sscanf(line, "skin=%d", &v) == 1 && v >= 0 && v < SKIN_COUNT) G.set.skin = v;
        if (sscanf(line, "preferred=%d", &v) == 1 && v >= -1 && v < SKIN_COUNT) G.set.preferred = v;
        if (sscanf(line, "previous=%d", &v) == 1 && v >= -1 && v < SKIN_COUNT) G.set.previous = v;
        if (sscanf(line, "sort=%d", &v) == 1 && v >= 0 && v < SORT_COUNT) G.set.sort = v;
        if (sscanf(line, "libmode=%d", &v) == 1) G.lib_mode = v ? 1 : 0;
        if (sscanf(line, "libfilter=%d", &v) == 1 && v >= 0 && v < LIB_FILTER_COUNT) G.lib_filter = v;
        if (sscanf(line, "opt%d=%d,%d,%d,%d", &id, &a, &m, &s, &e) == 5 && id >= 0 && id < SKIN_COUNT) {
            G.set.opt[id].accent = a & 3; G.set.opt[id].motion = m & 3;
            G.set.opt[id].size = s < 0 || s > 2 ? 1 : s; G.set.opt[id].extra = e ? 1 : 0;
        }
    }
    fclose(f);
    // versao 3.07: a nova interface Vision Glass vira a padrao uma vez (as outras continuam disponiveis)
    if (!v4) { G.set.previous = G.set.skin; G.set.skin = SKIN_GLASS; G.set.preferred = -1; }
    // a interface preferida abre sempre
    if (G.set.preferred >= 0) G.set.skin = G.set.preferred;
}

void settings_save(void)
{
    FILE* f = fopen(settings_path(), "w");
    if (!f) return;
    fprintf(f, "layout=4\nskin=%d\npreferred=%d\nprevious=%d\nsort=%d\nlibmode=%d\nlibfilter=%d\n", G.set.skin, G.set.preferred, G.set.previous, G.set.sort, G.lib_mode, G.lib_filter);
    for (int i = 0; i < SKIN_COUNT; i++) {
        SkinOpt* o = &G.set.opt[i];
        fprintf(f, "opt%d=%d,%d,%d,%d\n", i, o->accent, o->motion, o->size, o->extra);
    }
    fclose(f);
}

// ---------------------------------------------------------------------------
// Interfaces: usar, aplicar, previa e opcoes
// ---------------------------------------------------------------------------

void app_use_skin(int id)
{
    G.cur = id;
    G.area = (SDL_Rect){ 0, 0, 0, 0 };
    G.details = false;
    G.zone = 0; G.sel = 0; G.menu = 0; G.btn = 0; G.cat = 0; G.ax = 0; G.acat = 0; G.aitem = 0;
    memset(G.item, 0, sizeof(G.item));
    for (int i = 0; i < 64; i++) G.k[i] = 0;
    G.th = SKINS[id]->theme;
    G.th.accent = skin_accent(id);
    gfx_set_fonts(SKINS[id]->font_reg, SKINS[id]->font_bold);
    if (G.bg) gfx_img_free(G.bg);
    G.bg = NULL;
    SKINS[id]->enter();
    fx_init(SKINS[id]->fx, G.th.accent);
    fx_set_extra(G.set.opt[id].extra);
    G.layer_dirty = true;
    icons_reset();
}

void app_apply_skin(int id)
{
    if (id != G.set.skin) G.set.previous = G.set.skin;
    G.set.skin = id;
    G.preview = -1;
    settings_save();
    if (G.cur != id) app_use_skin(id);
}

void app_start_preview(int id)
{
    if (id == G.set.skin) return;
    G.preview = id;
    G.preview_until = G.now + 30000;
    G.banner_btn = 0;
    app_use_skin(id);
}

void app_end_preview(bool apply)
{
    if (G.preview < 0) return;
    int id = G.preview;
    G.preview = -1;
    static char msg[96];
    if (apply) {
        app_apply_skin(id);
        snprintf(msg, sizeof(msg), "Interface %s aplicada", SKINS[id]->name);
    } else {
        app_use_skin(G.set.skin);
        snprintf(msg, sizeof(msg), "Voltou para %s", SKINS[G.set.skin]->name);
    }
    app_toast(msg);
}

void app_set_option(int id, int field, int d)
{
    SkinOpt* o = &G.set.opt[id];
    if (field == 0) o->accent = (o->accent + d + 4) & 3;
    else if (field == 1) { o->motion += d; if (o->motion < 0) o->motion = 0; if (o->motion > 3) o->motion = 3; }
    else if (field == 2) { o->size += d; if (o->size < 0) o->size = 0; if (o->size > 2) o->size = 2; }
    else o->extra = !o->extra;
    settings_save();
    if (id == G.cur) {
        G.th.accent = skin_accent(id);
        if (field == 0) fx_init(SKINS[id]->fx, G.th.accent);
        fx_set_extra(o->extra);
        if (field == 3) { if (G.bg) gfx_img_free(G.bg); G.bg = NULL; SKINS[id]->enter(); }
        G.layer_dirty = true;
    }
}

// ---------------------------------------------------------------------------
// Apps
// ---------------------------------------------------------------------------

static int cmp_recent_idx(const void* a, const void* b)
{
    const AppEntry* x = &G.apps[*(const int*)a];
    const AppEntry* y = &G.apps[*(const int*)b];
    if (x->mtime != y->mtime) return x->mtime < y->mtime ? 1 : -1;
    return strcmp(x->title, y->title);
}

static bool is_installed(const char* id)
{
    for (int i = 0; i < G.count; i++) if (!strcmp(G.apps[i].title_id, id)) return true;
    return false;
}

void app_reload(void)
{
    G.count = apps_scan(G.apps, APP_MAX, SELF_TITLE_ID, plat_apps_root());
    apps_sort(G.apps, G.count, (SortMode)G.set.sort);
    for (int i = 0; i < G.count; i++) G.recent[i] = i;
    qsort(G.recent, (size_t)G.count, sizeof(int), cmp_recent_idx);
    if (G.lib_sel >= G.count) G.lib_sel = G.count ? G.count - 1 : 0;
    sysinfo_scan(plat_apps_root(), is_installed);
    for (int i = 0; i < PG_COUNT; i++) G.list_sel[i] = 0;
    icons_reset();
}

void app_cycle_sort(int d)
{
    G.set.sort = (G.set.sort + d + SORT_COUNT) % SORT_COUNT;
    app_reload();
    settings_save();
}

int recent_index(int i) { return (i >= 0 && i < G.count) ? G.recent[i] : -1; }
const AppEntry* recent_app(int i) { int k = recent_index(i); return k >= 0 ? &G.apps[k] : NULL; }

void app_launch(int idx)
{
    if (idx < 0 || idx >= G.count) return;
    static char msg[160];
    int rc = plat_launch(G.apps[idx].title_id);
    if (rc < 0) snprintf(msg, sizeof(msg), "N\xC3\xA3o foi poss\xC3\xADvel abrir %s (erro 0x%08X)", G.apps[idx].title, (unsigned)rc);
    else snprintf(msg, sizeof(msg), "Abrindo %s...", G.apps[idx].title);
    app_toast(msg);
}

void app_toast(const char* msg)
{
    snprintf(G.toast, sizeof(G.toast), "%s", msg);
    G.toast_until = G.now + 3500;
}

void app_go(Page p)
{
    if (p == G.page) return;
    G.page = p;
    G.layer_dirty = true;
    G.page_at = SDL_GetTicks();
    G.details = false;
    if (p == PG_LIBRARY) G.lib_zone = 0;
    anim_kick(450);
    if (p == PG_SETTINGS) { G.st_zone = 0; G.st_det = 0; }
}

// ---------------------------------------------------------------------------
// Icones (cache por app e tamanho; poucos carregamentos por quadro)
// ---------------------------------------------------------------------------

// Arte "de capa": o icone recortado na proporcao pedida e ampliado com suavidade.
// Fica em cache por app e proporcao (altura base de 540 px).
typedef struct { int idx, aw; bool used_slot; SDL_Surface* tex; uint32_t used; } Art;
#define ARTS 8
static Art g_art[ARTS];
static uint32_t g_art_frame;
static int g_art_loads;

typedef struct { int idx, size, rad; SDL_Surface* tex; uint32_t used; } Icon;
#define ICONS 64
static Icon g_icons[ICONS];
bool g_media_pending;   // algum icone/arte ficou para o proximo quadro
static int  g_loads;
static uint32_t g_icon_frame;

void icons_reset(void)
{
    for (int i = 0; i < ARTS; i++) {
        if (g_art[i].tex) gfx_img_free(g_art[i].tex);
        g_art[i].tex = NULL;
        g_art[i].used_slot = false;
    }
    for (int i = 0; i < ICONS; i++) {
        if (g_icons[i].tex) gfx_img_free(g_icons[i].tex);
        memset(&g_icons[i], 0, sizeof(Icon));
        g_icons[i].idx = -1;
    }
}

static void placeholder(int idx, int x, int y, int w, int h, int rad, int alpha)
{
    const AppEntry* a = &G.apps[idx];
    uint32_t hs = 0;
    for (const char* p = a->title_id; *p; p++) hs = hs * 31 + (unsigned char)*p;
    gfx_rrect(x, y, w, h, rad, rgba(40 + hs % 80, 60 + (hs >> 8) % 90, 110 + (hs >> 16) % 120, alpha));
    int m = w < h ? w : h;
    gfx_glow(x + w * 3 / 4, y + h / 4, m / 2, rgba(255, 255, 255, alpha / 5));
    char ini[4] = { 0 };
    int n = 0;
    for (const char* p = a->title; *p && n < 2; p++)
        if ((p == a->title || p[-1] == ' ') && ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')))
            ini[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
    gfx_text(F_DEJAVU_B, m / 3, ini[0] ? ini : "?", x + w / 2, y + h / 2 - m / 4, rgba(255, 255, 255, alpha), AL_CENTER, 0);
}

static Icon* icon_tex(int idx, int bucket, int rad)
{
    if (g_icon_frame != G.now) { g_icon_frame = G.now; g_loads = 0; }
    Icon* hit = NULL; int free_i = -1, old_i = 0;
    for (int i = 0; i < ICONS; i++) {
        Icon* e = &g_icons[i];
        if (e->idx == idx && e->size == bucket && e->rad == rad) { hit = e; break; }
        if (e->idx < 0) { if (free_i < 0) free_i = i; continue; }
        if (e->used < g_icons[old_i].used) old_i = i;
    }
    if (!hit) {
        if (g_loads >= 3) { g_media_pending = true; return NULL; }
        g_loads++;
        hit = &g_icons[free_i >= 0 ? free_i : old_i];
        if (hit->tex) gfx_img_free(hit->tex);
        hit->idx = idx; hit->size = bucket; hit->rad = rad;
        hit->tex = gfx_load_image(G.apps[idx].icon_path, bucket, bucket, rad);
    }
    hit->used = G.now;
    return hit;
}

void draw_app_icon(int idx, int x, int y, int size, int rad, int alpha)
{
    if (idx < 0 || idx >= G.count || size <= 0) return;
    int bucket = size <= 112 ? 112 : size <= 200 ? 200 : 320;
    Icon* e = icon_tex(idx, bucket, rad * bucket / size);
    if (e && e->tex) gfx_tex(e->tex, x, y, size, size, alpha);
    else placeholder(idx, x, y, size, size, rad, alpha);
}



void draw_app_art(int idx, int x, int y, int w, int h, int alpha)
{
    if (idx < 0 || idx >= G.count || w <= 0 || h <= 0) return;
    int bh = h < 300 ? 240 : 400;   // base menor = menos memoria (amplia suave)
    int aw = (int)((float)w / h * bh + 0.5f);
    aw = (aw + 15) / 16 * 16;               // agrupa proporcoes parecidas
    if (aw > 1920) aw = 1920;
    if (g_art_frame != G.now) { g_art_frame = G.now; g_art_loads = 0; }
    Art* hit = NULL; int free_i = -1, old_i = 0;
    for (int i = 0; i < ARTS; i++) {
        Art* e = &g_art[i];
        if (e->used_slot && e->idx == idx && e->aw == aw * 10000 + bh) { hit = e; break; }
        if (!e->used_slot) { if (free_i < 0) free_i = i; continue; }
        if (e->used < g_art[old_i].used) old_i = i;
    }
    if (!hit) {
        if (g_art_loads >= 1) { g_media_pending = true; placeholder(idx, x, y, w, h, 0, alpha); return; }
        g_art_loads++;
        hit = &g_art[free_i >= 0 ? free_i : old_i];
        if (hit->tex) gfx_img_free(hit->tex);
        hit->idx = idx; hit->aw = aw * 10000 + bh; hit->used_slot = true;   // guarda ate a falha
        hit->tex = gfx_load_cover(G.apps[idx].icon_path, aw, bh);
    }
    hit->used = G.now;
    if (!hit->tex) { placeholder(idx, x, y, w, h, 0, alpha); return; }
    gfx_tex(hit->tex, x, y, w, h, alpha);
}

// ---------------------------------------------------------------------------
// Pecas comuns
// ---------------------------------------------------------------------------

void draw_toast(void)
{
    if (!G.toast[0] || G.now > G.toast_until) return;
    int w = gfx_text_w(F_INTER, 26, G.toast) + 64;
    int x = (SCREEN_W - w) / 2, y = SCREEN_H - (G.preview >= 0 ? 260 : 170);
    gfx_rrect(x, y, w, 64, 32, rgba(12, 14, 22, 235));
    gfx_rrect_line(x, y, w, 64, 32, 2, with_a(G.th.accent, 170));
    gfx_text(F_INTER, 26, G.toast, SCREEN_W / 2, y + 16, rgba(240, 244, 255, 255), AL_CENTER, 0);
}

void draw_legend(int y, SDL_Color c, const char* text)
{
    gfx_text(FONT_REG, 24, text, SCREEN_W / 2, y, c, AL_CENTER, 0);
}

void draw_logo(int x, int cy, int w, int alpha)
{
    if (G.logo && G.logo_w) {
        int h = G.logo_h * w / G.logo_w;
        gfx_tex(G.logo, x, cy - h / 2, w, h, alpha);
    } else {
        gfx_text(F_DEJAVU_B, 34, "JS LAUNCHER", x, cy - 20, rgba(255, 255, 255, alpha), AL_LEFT, 0);
    }
}

// Faixa da pre-visualizacao (aplicar ou voltar; volta sozinha em 30 s)
void draw_banner(void)
{
    if (G.preview < 0) return;
    int left = (int)((G.preview_until > G.now ? G.preview_until - G.now : 0) / 1000) + 1;
    char t[96];
    snprintf(t, sizeof(t), "Pr\xC3\xA9-visualizando %s  \xC2\xB7  volta em %ds", SKINS[G.preview]->name, left);
    char back[64];
    snprintf(back, sizeof(back), "Voltar para %s", SKINS[G.set.skin]->name);
    int tw = gfx_text_w(F_INTER, 26, t), b1 = gfx_text_w(F_INTER_B, 24, "Aplicar") + 70, b2 = gfx_text_w(F_INTER_B, 24, back) + 50;
    int w = tw + b1 + b2 + 110, x = (SCREEN_W - w) / 2, y = SCREEN_H - 176;
    gfx_rrect(x, y, w, 84, 42, rgba(10, 12, 20, 240));
    gfx_rrect_line(x, y, w, 84, 42, 2, with_a(G.th.accent, 200));
    gfx_text(F_INTER, 26, t, x + 36, y + 26, rgba(240, 244, 255, 255), AL_LEFT, 0);
    int bx = x + 36 + tw + 24;
    for (int i = 0; i < 2; i++) {
        int bw = i ? b2 : b1;
        bool f = G.banner_btn == i;
        gfx_rrect(bx, y + 14, bw, 56, 28, i == 0 ? G.th.accent : rgba(255, 255, 255, f ? 70 : 28));
        if (f) gfx_rrect_line(bx - 5, y + 9, bw + 10, 66, 33, 3, rgba(255, 255, 255, 240));
        if (i == 0) gfx_icon(IC_CHECK, bx + 30, y + 42, 26, rgba(10, 12, 20, 255));
        gfx_text(F_INTER_B, 24, i ? back : "Aplicar", i ? bx + 25 : bx + 52, y + 27, i == 0 ? rgba(10, 12, 20, 255) : rgba(255, 255, 255, 255), AL_LEFT, 0);
        bx += bw + 16;
    }
}

// Miniaturas desenhadas de cada interface (como na central do preview)
void draw_skin_thumb(int id, int x, int y, int w, int h)
{
    SDL_Color a = skin_accent(id);
    #define RX(v) (x + (int)(w * (v)))
    #define RY(v) (y + (int)(h * (v)))
    #define RW(v) ((int)(w * (v)))
    #define RH(v) ((int)(h * (v)))
    switch (id) {
    case SKIN_VISION:
        gfx_rrect(x, y, w, h, 10, rgba(70, 58, 52, 255));
        gfx_glow(RX(.7f), RY(.3f), RW(.5f), rgba(255, 190, 140, 90));
        gfx_rrect(RX(.05f), RY(.25f), RW(.06f), RH(.5f), 6, rgba(255, 255, 255, 60));
        gfx_rrect(RX(.15f), RY(.08f), RW(.7f), RH(.1f), 6, rgba(255, 255, 255, 50));
        gfx_rrect(RX(.15f), RY(.24f), RW(.52f), RH(.68f), 8, rgba(255, 255, 255, 46));
        gfx_rrect(RX(.7f), RY(.24f), RW(.22f), RH(.68f), 8, rgba(255, 255, 255, 46));
        break;
    case SKIN_CLASSIC:
        gfx_rrect(x, y, w, h, 10, rgba(14, 18, 32, 255));
        gfx_rrect(RX(.03f), RY(.06f), RW(.2f), RH(.88f), 6, rgba(255, 255, 255, 30));
        for (int i = 0; i < 5; i++) gfx_rect(RX(.07f), RY(.2f + i * .13f), RW(.12f), RH(.05f), rgba(255, 255, 255, i == 0 ? 120 : 50));
        gfx_rrect(RX(.27f), RY(.1f), RW(.68f), RH(.4f), 6, with_a(a, 120));
        for (int i = 0; i < 6; i++) gfx_rrect(RX(.27f + i * .115f), RY(.62f), RW(.1f), RW(.1f), 3, rgba(255, 255, 255, 50));
        break;
    case SKIN_GLASS:
        gfx_rrect(x, y, w, h, 10, rgba(7, 10, 18, 255));
        gfx_glow(RX(.75f), RY(.2f), RW(.45f), rgba(22, 119, 255, 70));
        gfx_glow(RX(.2f), RY(.9f), RW(.4f), rgba(139, 124, 255, 50));
        gfx_rrect(RX(.03f), RY(.14f), RW(.08f), RH(.8f), 5, rgba(255, 255, 255, 26));
        gfx_rrect(RX(.15f), RY(.14f), RW(.6f), RH(.46f), 6, rgba(255, 255, 255, 24));
        gfx_rrect(RX(.18f), RY(.2f), RH(.34f), RH(.34f), 4, with_a(a, 150));
        gfx_rrect(RX(.78f), RY(.14f), RW(.19f), RH(.46f), 6, rgba(255, 255, 255, 20));
        for (int i = 0; i < 6; i++) gfx_rrect(RX(.15f + i * .14f), RY(.68f), RW(.11f), RW(.11f), 3, rgba(255, 255, 255, 40));
        break;
    case SKIN_RETRO:
        gfx_rrect(x, y, w, h, 10, rgba(3, 5, 16, 255));
        gfx_glow(RX(.5f), RY(.75f), RW(.5f), with_a(a, 70));
        retro_towers(x, y, w, h, w / 1920.f, 255);
        for (int i = 0; i < 5; i++) gfx_rect(RX(.06f), RY(.2f + i * .09f), RW(.13f), RH(.035f), rgba(200, 225, 255, i == 0 ? 200 : 70));
        for (int i = 0; i < 6; i++) gfx_rrect_line(RX(.06f + i * .15f), RY(.66f), RW(.12f), RW(.12f), 3, 1, rgba(200, 225, 255, 120));
        break;
    }
    #undef RX
    #undef RY
    #undef RW
    #undef RH
}

// Navegacao espacial: o item mais proximo na direcao pedida (ou -1).
int nav_pick(const SDL_Rect* r, int n, int cur, int dx, int dy)
{
    int best = -1;
    float best_d = 1e9f;
    float cx = r[cur].x + r[cur].w / 2.f, cy = r[cur].y + r[cur].h / 2.f;
    for (int i = 0; i < n; i++) {
        if (i == cur) continue;
        float x = r[i].x + r[i].w / 2.f, y = r[i].y + r[i].h / 2.f;
        float ddx = x - cx, ddy = y - cy;
        float along = dx ? ddx * dx : ddy * dy, across = dx ? ddy : ddx;
        if (along <= 4) continue;
        float d = along + (across < 0 ? -across : across) * 2.2f;
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

// ---------------------------------------------------------------------------
// Animacoes curtas, favoritos e filtros da biblioteca
// ---------------------------------------------------------------------------

uint32_t g_anim_until;
void anim_kick(uint32_t ms) { uint32_t t = SDL_GetTicks() + ms; if (t > g_anim_until) g_anim_until = t; }

static const char* fav_path(void) { static char p[256]; snprintf(p, sizeof(p), "%s/favorites.txt", plat_data_dir()); return p; }

void fav_load(void)
{
    G.fav_count = 0;
    FILE* f = fopen(fav_path(), "r");
    if (!f) return;
    char line[64];
    while (G.fav_count < 128 && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0]) snprintf(G.favs[G.fav_count++], APP_ID_LEN, "%s", line);
    }
    fclose(f);
}

bool fav_has(const char* id)
{
    for (int i = 0; i < G.fav_count; i++) if (!strcmp(G.favs[i], id)) return true;
    return false;
}

void fav_toggle(const char* id)
{
    for (int i = 0; i < G.fav_count; i++)
        if (!strcmp(G.favs[i], id)) { G.favs[i][0] = 0; memmove(G.favs[i], G.favs[i + 1], (size_t)(G.fav_count - i - 1) * APP_ID_LEN); G.fav_count--; goto save; }
    if (G.fav_count < 128) snprintf(G.favs[G.fav_count++], APP_ID_LEN, "%s", id);
save:;
    FILE* f = fopen(fav_path(), "w");
    if (!f) return;
    for (int i = 0; i < G.fav_count; i++) fprintf(f, "%s\n", G.favs[i]);
    fclose(f);
}

const char* LIB_FILTER_NAMES[] = { "Todos", "Favoritos", "Jogos", "Homebrew", "Com atualiza\xC3\xA7\xC3\xA3o", "Com DLC" };

// Jogos de loja tem Title ID de 4 letras padrao (CUSA, PLAS, PCAS...); o resto e homebrew.
bool app_is_game(const AppEntry* a)
{
    static const char* P[] = { "CUSA", "PLAS", "PCAS", "PCJS", "PLJS", "PLJM", "PCKS", "PLKS", "PCSE", "PCSB", "PCSG", "PCSF", "PCSA", "PCSH", NULL };
    for (int i = 0; P[i]; i++) if (!strncmp(a->title_id, P[i], 4)) return true;
    return false;
}

static int first_letter(const char* s)
{
    while (*s == ' ' || *s == '[' || *s == '(' || *s == '"') s++;
    unsigned char c = (unsigned char)*s;
    if (c >= 'a' && c <= 'z') return c - 'a' + 1;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 1;
    return 27;
}

int lib_view(int* out)
{
    int n = 0;
    for (int i = 0; i < G.count; i++) {
        const AppEntry* a = &G.apps[i];
        bool ok = true;
        switch (G.lib_filter) {
        case 1: ok = fav_has(a->title_id); break;
        case 2: ok = app_is_game(a); break;
        case 3: ok = !app_is_game(a); break;
        case 4: ok = a->has_patch; break;
        case 5: ok = a->dlc_count > 0; break;
        }
        if (ok && G.lib_letter && first_letter(a->title) != G.lib_letter) ok = false;
        if (ok) out[n++] = i;
    }
    return n;
}
