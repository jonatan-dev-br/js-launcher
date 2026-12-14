// Vision: janelas de vidro flutuantes, dock lateral e brilhos quentes ao fundo.
#include "jsl.h"

#include "mathx.h"
#include <stdio.h>

enum { Z_ROW, Z_BTN, Z_DOCK };
#define ROW_MAX   24
#define TILE      ((int)(236 * csz()))
#define TILE_GAP  26

#define DOCK_Y0   250
#define DOCK_STEP 92

static int row_count(void) { return G.count < ROW_MAX ? G.count : ROW_MAX; }

static void glass(int x, int y, int w, int h, int rad)
{
    gfx_rrect(x, y, w, h, rad, rgba(255, 255, 255, 20));
    gfx_rrect_line(x, y, w, h, rad, 2, rgba(255, 255, 255, 38));
}

static void enter(void)
{
    G.bg = gfx_make_bg(rgba(18, 20, 32, 255), rgba(40, 33, 36, 255), rgba(120, 92, 74, 150), 1250, 260, 1300);
    G.zone = Z_ROW;
}

static void pulse_row(void) { fx_pulse(204 + G.sel * (TILE + TILE_GAP) - (int)G.ax + TILE / 2, 700 + TILE / 2); }

static void input(uint32_t b)
{
    int n = row_count();
    switch (G.zone) {
    case Z_ROW:
        if (b & BTN_RIGHT && G.sel + 1 < n) { G.sel++; pulse_row(); }
        if (b & BTN_LEFT) { if (G.sel > 0) { G.sel--; pulse_row(); } else { G.zone = Z_DOCK; G.menu = 0; fx_pulse(108, DOCK_Y0); } }
        if (b & BTN_UP && n) { G.zone = Z_BTN; G.btn = 0; fx_pulse(740, 506); }
        if (b & BTN_CROSS) app_launch(recent_index(G.sel));
        break;
    case Z_BTN:
        if (b & BTN_RIGHT && G.btn < 1) { G.btn = 1; fx_pulse(990, 506); }
        if (b & BTN_LEFT) { if (G.btn > 0) { G.btn = 0; fx_pulse(740, 506); } else { G.zone = Z_DOCK; G.menu = 0; } }
        if (b & BTN_DOWN) { G.zone = Z_ROW; pulse_row(); }
        if (b & BTN_CROSS) { if (G.btn == 0) app_launch(recent_index(G.sel)); else app_go(PG_LIBRARY); }
        break;
    case Z_DOCK:
        if (b & BTN_DOWN && G.menu < PG_COUNT - 1) { G.menu++; fx_pulse(108, DOCK_Y0 + G.menu * DOCK_STEP); }
        if (b & BTN_UP && G.menu > 0) { G.menu--; fx_pulse(108, DOCK_Y0 + G.menu * DOCK_STEP); }
        if (b & BTN_RIGHT) G.zone = Z_ROW;
        if (b & BTN_CROSS) { if (G.menu == 0) G.zone = Z_ROW; else app_go((Page)G.menu); }
        break;
    }
}

static void draw_dock(void)
{
    for (int i = 0; i < PG_COUNT; i++) {
        int cy = DOCK_Y0 + i * DOCK_STEP;
        bool active = (int)G.page == i;
        bool focus = G.page == PG_HOME && G.zone == Z_DOCK && G.menu == i;
        if (active) gfx_circle(108, cy, 40, rgba(255, 255, 255, 46));
        if (focus) {
            gfx_glow(108, cy, 80, with_a(theme()->accent, 120));
            gfx_rrect_line(64, cy - 44, 88, 88, 44, 3, rgba(255, 255, 255, 230));
            int w = gfx_text_w(FONT_BOLD, 24, PAGE_NAMES[i]) + 36;
            gfx_rrect(176, cy - 26, w, 52, 26, rgba(16, 18, 28, 225));
            gfx_text(FONT_BOLD, 24, PAGE_NAMES[i], 194, cy - 15, rgba(255, 255, 255, 255), AL_LEFT, 0);
        }
        gfx_icon(PAGE_ICONS[i], 108, cy, 42, rgba(255, 255, 255, active || focus ? 255 : 170));
    }
}

static void draw_topbar(void)
{
    gfx_text(FONT_REG, 28, PAGE_NAMES[G.page], 586, 70, rgba(230, 232, 240, 230), AL_LEFT, 0);
    gfx_text(FONT_BOLD, 34, G.clock, 1680, 64, rgba(255, 255, 255, 255), AL_RIGHT, 0);
}

static void draw_home(void)
{
    const AppEntry* hero = recent_app(G.sel);
    int hero_idx = recent_index(G.sel);
    SDL_Color acc = theme()->accent;

    if (hero) {
        trace("Vision: brilho do destaque");
        gfx_glow(416, 388, 300, with_a(acc, 70));
        trace("Vision: \xC3\xAD" "cone grande");
        draw_app_icon(hero_idx, 236, 208, 360, 32, 255);
        trace("Vision: textos do destaque");
        gfx_text(FONT_REG, 22, G.sel == 0 ? "MAIS RECENTE" : "SELECIONADO", 636, 230, rgba(200, 206, 226, 200), AL_LEFT, 0);
        gfx_text(FONT_BOLD, 54, hero->title, 632, 262, rgba(255, 255, 255, 255), AL_LEFT, 600);
        char sub[64];
        snprintf(sub, sizeof(sub), "%s  ·  instalado", hero->title_id);
        gfx_text(FONT_REG, 26, sub, 636, 336, rgba(200, 206, 226, 220), AL_LEFT, 0);

        trace("Vision: bot\xC3\xB5" "es");
        const char* lbl[2] = { "Iniciar", "Biblioteca" };
        for (int i = 0; i < 2; i++) {
            int x = 636 + i * 250, y = 470, w = 230;
            bool f = G.zone == Z_BTN && G.btn == i;
            if (i == 0) gfx_rrect(x, y, w, 72, 36, f ? theme()->accent : with_a(acc, 210));
            else gfx_rrect(x, y, w, 72, 36, rgba(255, 255, 255, f ? 70 : 34));
            if (f) { gfx_glow(x + w / 2, y + 36, 160, with_a(acc, 110)); gfx_rrect_line(x - 6, y - 6, w + 12, 84, 42, 3, rgba(255, 255, 255, 240)); }
            gfx_icon(i == 0 ? IC_PLAY : IC_GRID, x + 52, y + 36, 30, rgba(255, 255, 255, 255));
            gfx_text(FONT_BOLD, 28, lbl[i], x + 80, y + 18, rgba(255, 255, 255, 255), AL_LEFT, 0);
        }
    } else {
        gfx_text(FONT_BOLD, 44, G.jb_ok ? "Nenhum app instalado" : "GoldHEN n\xC3\xA3o encontrado", 240, 300, rgba(255, 255, 255, 255), AL_LEFT, 0);
        gfx_text(FONT_REG, 26, "Ative o GoldHEN e pressione \xE2\x96\xB3 para procurar os apps", 242, 370, rgba(200, 206, 226, 220), AL_LEFT, 0);
    }

    trace("Vision: painel central");
    if (!opt()->extra) goto row;
    gfx_text(FONT_BOLD, 22, "CENTRAL", 1326, 204, rgba(255, 255, 255, 230), AL_LEFT, 0);
    gfx_text(FONT_BOLD, 96, G.clock, 1322, 240, rgba(255, 255, 255, 255), AL_LEFT, 0);
    gfx_text(FONT_REG, 26, G.date, 1328, 360, rgba(200, 206, 226, 220), AL_LEFT, 0);
    char line[64];
    snprintf(line, sizeof(line), "%d apps instalados", G.count);
    gfx_icon(IC_APPS, 1342, 452, 30, with_a(acc, 255));
    gfx_text(FONT_REG, 26, line, 1372, 436, rgba(235, 238, 248, 255), AL_LEFT, 0);
    gfx_icon(IC_PALETTE, 1342, 512, 30, with_a(acc, 255));
    gfx_text(FONT_REG, 26, "Interface Vision", 1372, 496, rgba(235, 238, 248, 255), AL_LEFT, 0);
    gfx_circle(1342, 568, 9, G.jb_ok ? rgba(90, 220, 140, 255) : rgba(255, 120, 110, 255));
    gfx_text(FONT_REG, 26, G.jb_ok ? "GoldHEN ativo" : "GoldHEN ausente", 1372, 552, rgba(235, 238, 248, 255), AL_LEFT, 0);

    // fileira de recentes
row:
    trace("Vision: fileira de recentes");
    gfx_text(FONT_BOLD, 34, "Recentes", 204, 640, rgba(255, 255, 255, 255), AL_LEFT, 0);
    int n = row_count();
    float target = (float)((G.sel - 3 > 0 ? G.sel - 3 : 0) * (TILE + TILE_GAP));
    G.ax = approach(G.ax, target, 10);
    for (int i = 0; i < n; i++) {
        int x = 204 + i * (TILE + TILE_GAP) - (int)G.ax;
        if (x < 180 || x + TILE > 1740) continue;   // so cartoes inteiros (sem recorte do SDL)
        bool f = G.zone == Z_ROW && G.sel == i;
        G.k[i] = approach(G.k[i], f ? 1.f : 0.f, 14);
        int g = (int)(G.k[i] * 14);
        float bob = f ? jsin(G.t * 3.f) * 3.f : 0;
        int y = 704 - g + (int)bob;
        if (G.k[i] > 0.05f) {
            gfx_glow(x + TILE / 2, y + TILE / 2, TILE, with_a(acc, (int)(110 * G.k[i])));
            gfx_rrect(x - g - 6, y - 6, TILE + g * 2 + 12, TILE + g * 2 + 12, 34, rgba(255, 255, 255, (int)(235 * G.k[i])));
        }
        { static char tm[64]; snprintf(tm, sizeof(tm), "Vision: recente %d", i + 1); trace(tm); }
        draw_app_icon(recent_index(i), x - g, y, TILE + g * 2, 28, 255);
    }
    if (hero) gfx_text(FONT_REG, 24, hero->title, 204, 704 + TILE + 30, rgba(220, 224, 236, 230), AL_LEFT, 900);
}

static void draw_static(void)
{
    glass(56, DOCK_Y0 - 64, 104, PG_COUNT * DOCK_STEP + 40, 52);
    glass(200, 44, 1520, 88, 44);
    draw_logo(236, 88, 300, 255);
    gfx_rect(560, 66, 2, 44, rgba(255, 255, 255, 40));
    if (G.page == PG_HOME) { glass(200, 168, opt()->extra ? 1060 : 1520, 440, 40); if (opt()->extra) glass(1290, 168, 430, 440, 40); }
    else glass(200, 168, 1520, 800, 40);
}

static void draw(void)
{
    trace("Vision: efeitos");
    if (motion() > 0) fx_draw_fast(motion());
    trace("Vision: dock");
    draw_dock();
    trace("Vision: barra do topo");
    draw_topbar();
    trace("Vision: in\xC3\xAD" "cio");
    if (G.page == PG_HOME) draw_home();
    else {
        page_draw();
    }
    trace("Vision: pulsos");
    // pulsos desativados (ficavam como circulos pontilhados sobre as capas)
    trace("Vision: legenda");
    draw_legend(1012, rgba(220, 224, 236, 190),
                "\xE2\x9C\x95 Selecionar    \xE2\x97\x8B Voltar    L1/R1 Telas    \xE2\x96\xB3 Atualizar    OPTIONS Configura\xC3\xA7\xC3\xB5" "es");
}

const Skin SKIN_DEF_VISION = {
    "Vision", "Janelas de vidro flutuantes",
    "Pain\xC3\xA9is de vidro sobre um ambiente quente, dock lateral e painel central com rel\xC3\xB3gio e status.",
    FAM_ORIGINAL, { 0x78A8FF, 0xFFB86B, 0x7FE0C2, 0xE08CFF },
    "Painel central", "Mostra rel\xC3\xB3gio e status ao lado", 1, F_DEJAVU, F_DEJAVU_B,
    { { 120, 168, 255, 255 }, { 255, 255, 255, 255 }, { 196, 202, 222, 255 },
      { 255, 255, 255, 18 }, { 255, 255, 255, 40 }, { 255, 255, 255, 44 }, 26, 24 },
    FX_ORBS, enter, input, draw_static, draw, { 232, 196, 1456, 760 },
};
