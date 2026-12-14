// Classico: menu lateral fixo, cabecalho da pagina, cartao "continue jogando" e fileira de recentes.
#include "jsl.h"

#include <stdio.h>

enum { Z_ROW, Z_BTN, Z_MENU };
#define ROW_MAX 20
#define CARD_W  ((int)(400 * csz()))
#define CARD_H  ((int)(225 * csz()))

#define MENU_Y0   210
#define MENU_STEP 80

static int side_w(void) { return opt()->extra ? 116 : 300; }
static int main_x(void) { return side_w() + 120; }
static int row_n(void) { return G.count < ROW_MAX ? G.count : ROW_MAX; }

static void enter(void)
{
    G.bg = gfx_make_bg(rgba(16, 20, 36, 255), rgba(8, 10, 18, 255), rgba(60, 90, 170, 120), 1200, 200, 1300);
    G.zone = Z_ROW;
}

static void input(uint32_t b)
{
    int n = row_n();
    switch (G.zone) {
    case Z_ROW:
        if (b & BTN_RIGHT && G.sel + 1 < n) { G.sel++; fx_pulse(main_x() + 200, 790); }
        if (b & BTN_LEFT) { if (G.sel > 0) { G.sel--; fx_pulse(main_x() + 200, 790); } else { G.zone = Z_MENU; G.menu = 0; } }
        if (b & BTN_UP && n) { G.zone = Z_BTN; G.btn = 0; fx_pulse(main_x() + 130, 520); }
        if (b & BTN_CROSS) app_launch(recent_index(G.sel));
        break;
    case Z_BTN:
        if (b & BTN_RIGHT && G.btn < 1) G.btn = 1;
        if (b & BTN_LEFT) { if (G.btn) G.btn = 0; else { G.zone = Z_MENU; G.menu = 0; } }
        if (b & BTN_DOWN) G.zone = Z_ROW;
        if (b & BTN_CROSS) { if (G.btn == 0) app_launch(recent_index(G.sel)); else app_go(PG_LIBRARY); }
        break;
    case Z_MENU:
        if (b & BTN_DOWN && G.menu < PG_COUNT - 1) { G.menu++; fx_pulse(150, MENU_Y0 + 31 + G.menu * MENU_STEP); }
        if (b & BTN_UP && G.menu > 0) { G.menu--; fx_pulse(150, MENU_Y0 + 31 + G.menu * MENU_STEP); }
        if (b & BTN_RIGHT) G.zone = Z_ROW;
        if (b & BTN_CROSS) { if (G.menu == 0) G.zone = Z_ROW; else app_go((Page)G.menu); }
        break;
    }
}

static void draw_static(void)
{
    int sw = side_w();
    gfx_rrect(60, 48, sw, 984, 30, rgba(255, 255, 255, 14));
    gfx_rrect_line(60, 48, sw, 984, 30, 1, rgba(255, 255, 255, 30));
    if (opt()->extra) {
        gfx_rrect(84, 76, 68, 68, 18, G.th.accent);
        gfx_text(F_INTER_B, 26, "JS", 118, 92, rgba(10, 14, 30, 255), AL_CENTER, 0);
    } else {
        draw_logo(90, 110, 240, 255);
        gfx_text(F_INTER, 18, "PS4 \xC2\xB7 Game Launcher", 92, 140, rgba(170, 180, 210, 220), AL_LEFT, 0);
    }
    gfx_rect(84, 920, sw - 48, 1, rgba(255, 255, 255, 30));
    gfx_circle(110, 976, 26, G.th.accent);
    gfx_text(F_INTER_B, 20, "J1", 110, 963, rgba(10, 14, 30, 255), AL_CENTER, 0);
    if (!opt()->extra) {
        char s[48];
        snprintf(s, sizeof(s), "%d jogos e apps", G.count);
        gfx_text(F_INTER_B, 22, "Jogador 1", 150, 952, rgba(255, 255, 255, 255), AL_LEFT, 0);
        gfx_text(F_INTER, 18, s, 150, 980, rgba(170, 180, 210, 230), AL_LEFT, 0);
    }
    if (G.page == PG_HOME) {
        int mx = main_x(), w = SCREEN_W - mx - 60;
        gfx_rrect(mx + w - 400, 170, 400, 420, 26, rgba(255, 255, 255, 14));
        gfx_rrect_line(mx + w - 400, 170, 400, 420, 26, 1, rgba(255, 255, 255, 30));
    }
}

static void draw_menu(void)
{
    bool compact = opt()->extra;
    for (int i = 0; i < PG_COUNT; i++) {
        int y = MENU_Y0 + i * MENU_STEP, x = 80, w = side_w() - 40;
        bool active = (int)G.page == i, f = G.page == PG_HOME && G.zone == Z_MENU && G.menu == i;
        if (active) { gfx_rrect(x, y, w, 62, 16, with_a(G.th.accent, 60)); gfx_rect(x, y + 14, 4, 34, G.th.accent); }
        if (f) gfx_rrect_line(x - 4, y - 4, w + 8, 70, 20, 3, rgba(255, 255, 255, 240));
        gfx_icon(PAGE_ICONS[i], compact ? x + w / 2 : x + 38, y + 31, 30, active || f ? rgba(255, 255, 255, 255) : rgba(170, 180, 210, 230));
        if (!compact) gfx_text(FONT_REG, 21, i == 0 ? "Dashboard" : PAGE_NAMES[i], x + 72, y + 16, active || f ? rgba(255, 255, 255, 255) : rgba(190, 198, 222, 235), AL_LEFT, 0);
    }
}

static void draw_header(void)
{
    int mx = main_x();
    gfx_text(FONT_BOLD, 56, PAGE_NAMES[G.page], mx, 44, rgba(255, 255, 255, 255), AL_LEFT, 0);
    gfx_text(FONT_REG, 24, PAGE_SUBS[G.page], mx + 2, 112, rgba(170, 180, 210, 230), AL_LEFT, 0);
    gfx_icon(IC_PAD, SCREEN_W - 260, 86, 34, rgba(220, 226, 240, 230));
    gfx_circle(SCREEN_W - 214, 86, 7, G.jb_ok ? rgba(90, 220, 140, 255) : rgba(255, 120, 110, 255));
    gfx_text(FONT_BOLD, 40, G.clock, SCREEN_W - 64, 62, rgba(255, 255, 255, 255), AL_RIGHT, 0);
}

static void draw_home(void)
{
    int mx = main_x(), w = SCREEN_W - mx - 60, hw = w - 430;
    const AppEntry* a = recent_app(G.sel);
    int ai = recent_index(G.sel);
    SDL_Color acc = G.th.accent;

    // cartao principal com a arte do app
    if (a) {
        draw_app_art(ai, mx, 170, hw, 420, 255);
        for (int i = 0; i < 12; i++) gfx_rect(mx + hw * i / 24, 170, hw / 24 + 1, 420, rgba(8, 10, 22, 200 - i * 14));
        gfx_rect(mx, 450, hw, 140, rgba(8, 10, 22, 90));
        gfx_rrect_line(mx, 170, hw, 420, 26, 2, rgba(255, 255, 255, 40));
        PlatTime t; plat_time(&t);
        const char* greet = t.hour < 12 ? "BOM DIA, JOGADOR 1" : t.hour < 18 ? "BOA TARDE, JOGADOR 1" : "BOA NOITE, JOGADOR 1";
        gfx_text(F_INTER_B, 20, greet, mx + 48, 246, rgba(220, 226, 244, 220), AL_LEFT, 0);
        gfx_text(FONT_REG, 28, "Continue de onde parou", mx + 48, 282, rgba(235, 238, 250, 235), AL_LEFT, 0);
        gfx_text(FONT_BOLD, 64, a->title, mx + 44, 320, rgba(255, 255, 255, 255), AL_LEFT, hw - 90);
        gfx_text(FONT_REG, 24, a->title_id, mx + 48, 400, rgba(200, 208, 230, 230), AL_LEFT, 0);
        const char* L[2] = { "Iniciar", "Biblioteca" };
        int bx = mx + 48;
        for (int i = 0; i < 2; i++) {
            int bw = gfx_text_w(FONT_BOLD, 26, L[i]) + 96;
            bool f = G.zone == Z_BTN && G.btn == i;
            gfx_rrect(bx, 470, bw, 70, 35, i == 0 ? acc : rgba(255, 255, 255, f ? 70 : 34));
            if (f) { gfx_glow(bx + bw / 2, 505, 150, with_a(acc, 100)); gfx_rrect_line(bx - 6, 464, bw + 12, 82, 41, 3, rgba(255, 255, 255, 240)); }
            gfx_icon(i == 0 ? IC_PLAY : IC_GRID, bx + 42, 505, 26, i == 0 ? rgba(8, 12, 28, 255) : rgba(255, 255, 255, 255));
            gfx_text(FONT_BOLD, 26, L[i], bx + 66, 488, i == 0 ? rgba(8, 12, 28, 255) : rgba(255, 255, 255, 255), AL_LEFT, 0);
            bx += bw + 18;
        }
    } else {
        gfx_rrect(mx, 170, hw, 420, 26, rgba(255, 255, 255, 14));
        gfx_text(FONT_BOLD, 44, G.jb_ok ? "Nenhum app instalado" : "GoldHEN n\xC3\xA3o encontrado", mx + 48, 300, rgba(255, 255, 255, 255), AL_LEFT, 0);
    }

    // cartao lateral: este console
    int sx = mx + w - 400;
    gfx_text(F_INTER_B, 18, "ESTE CONSOLE", sx + 32, 206, rgba(200, 208, 230, 220), AL_LEFT, 0);
    gfx_text(FONT_BOLD, 88, G.clock, sx + 28, 236, rgba(255, 255, 255, 255), AL_LEFT, 0);
    gfx_text(FONT_REG, 24, G.date, sx + 32, 346, rgba(200, 208, 230, 220), AL_LEFT, 0);
    char s[64];
    snprintf(s, sizeof(s), "%d jogos e apps", G.count);
    gfx_icon(IC_APPS, sx + 46, 432, 28, acc);
    gfx_text(FONT_REG, 24, s, sx + 76, 418, rgba(235, 238, 250, 255), AL_LEFT, 0);
    gfx_circle(sx + 46, 488, 9, G.jb_ok ? rgba(90, 220, 140, 255) : rgba(255, 120, 110, 255));
    gfx_text(FONT_REG, 24, G.jb_ok ? "GoldHEN ativo" : "GoldHEN ausente", sx + 76, 474, rgba(235, 238, 250, 255), AL_LEFT, 0);
    snprintf(s, sizeof(s), "Ordem: %s", sort_name());
    gfx_icon(IC_SORT, sx + 46, 544, 28, acc);
    gfx_text(FONT_REG, 24, s, sx + 76, 530, rgba(235, 238, 250, 255), AL_LEFT, 0);

    // recentes
    gfx_text(F_INTER_B, 18, "SEU TEMPO", mx + 4, 626, rgba(200, 208, 230, 220), AL_LEFT, 0);
    gfx_text(FONT_BOLD, 34, "Mais recentes", mx, 650, rgba(255, 255, 255, 255), AL_LEFT, 0);
    int n = row_n(), gap = 24, ry = 712;
    int tile = (w - 5 * gap) / 6;                      // 6 capas quadradas cabem inteiras
    int want = (int)(220 * csz()); if (want < tile) tile = want;
    float target = (float)((G.sel - 5 > 0 ? G.sel - 5 : 0) * (tile + gap));
    G.ax = approach(G.ax, target, 10);
    for (int i = 0; i < n; i++) {
        int x = mx + i * (tile + gap) - (int)G.ax;
        if (x < mx - 4 || x + tile > SCREEN_W - 40) continue;   // so capas inteiras (sem recorte do SDL)
        bool f = G.zone == Z_ROW && G.sel == i;
        G.k[i] = approach(G.k[i], f ? 1.f : 0.f, 14);
        int g = (int)(G.k[i] * 8);
        if (G.k[i] > 0.05f) {
            gfx_glow(x + tile / 2, ry + tile / 2, tile, with_a(acc, (int)(100 * G.k[i])));
            gfx_rrect(x - g - 5, ry - g - 5, tile + g * 2 + 10, tile + g * 2 + 10, 24, rgba(255, 255, 255, (int)(240 * G.k[i])));
        }
        draw_app_icon(recent_index(i), x - g, ry - g, tile + g * 2, 20, 255);
        gfx_text(f ? FONT_BOLD : FONT_REG, 20, recent_app(i)->title, x + 2, ry + tile + 16,
                 f ? rgba(255, 255, 255, 255) : rgba(190, 198, 222, 220), AL_LEFT, tile - 4);
    }
}

static void draw(void)
{
    trace("Cl\xC3\xA1ssico: efeitos");
    if (motion() > 0) fx_draw_fast(motion());
    trace("Cl\xC3\xA1ssico: menu");
    draw_menu();
    trace("Cl\xC3\xA1ssico: cabe\xC3\xA7" "alho");
    draw_header();
    trace("Cl\xC3\xA1ssico: in\xC3\xAD" "cio");
    if (G.page == PG_HOME) draw_home();
    else page_draw();
    // pulsos desativados (ficavam como circulos pontilhados sobre as capas)
    draw_legend(1036, rgba(190, 198, 222, 200),
                "\xE2\x9C\x95 Selecionar    \xE2\x97\x8B Voltar    L1/R1 Telas    \xE2\x96\xB3 Atualizar    OPTIONS Configura\xC3\xA7\xC3\xB5" "es");
}

const Skin SKIN_DEF_CLASSIC = {
    "Cl\xC3\xA1ssico", "Menu lateral fixo",
    "Menu lateral sempre vis\xC3\xADvel, cart\xC3\xA3o para continuar jogando e fileira dos mais recentes.",
    FAM_ORIGINAL, { 0x5B8CFF, 0x41D1C4, 0xFF8A5B, 0xB07CFF },
    "Menu compacto", "S\xC3\xB3 \xC3\xAD" "cones, mais espa\xC3\xA7o", 0, F_DEJAVU, F_DEJAVU_B,
    { { 91, 140, 255, 255 }, { 255, 255, 255, 255 }, { 176, 186, 214, 255 },
      { 255, 255, 255, 16 }, { 255, 255, 255, 36 }, { 255, 255, 255, 40 }, 18, 18 },
    FX_CALM, enter, input, draw_static, draw, { 420, 170, 1440, 830 },
};
