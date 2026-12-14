// Retro 2000: estilo dos consoles do comeco dos anos 2000 (homenagem, sem logos):
// fundo escuro com nevoa azul, torres de luz translucidas, estrelas vindo na direcao da tela
// e menu de texto com brilho. Embaixo, 6 capas quadradas dos mais recentes.
#include "jsl.h"

#include "mathx.h"
#include <stdio.h>

enum { Z_ROW, Z_BTN, Z_MENU };
#define ROW_MAX   24
#define ROW_X     120
#define ROW_Y     690
#define ROW_GAP   26
#define MENU_X    96
#define MENU_Y0   236
#define MENU_STEP 56

static const SDL_Color PALE = { 200, 225, 255, 255 };

static int row_n(void) { return G.count < ROW_MAX ? G.count : ROW_MAX; }
static int tile(void)
{
    int fit = (SCREEN_W - ROW_X * 2 - 5 * ROW_GAP) / 6;
    int want = (int)(250 * csz());
    return want < fit ? want : fit;
}

static unsigned rnd_next(unsigned* s) { *s = *s * 1103515245u + 12345u; return (*s >> 8) & 0xFFFF; }

// Torres de luz paradas (desenhadas uma vez na camada de fundo; tambem usadas na miniatura).
void retro_towers(int ox, int oy, int W, int H, float sc, int alpha)
{
    unsigned s = 20001;
    int hor = oy + (int)(H * 0.62f);
    const int N = 28;
    for (int i = 0; i < N; i++) {
        float r1 = rnd_next(&s) / 65535.f, r2 = rnd_next(&s) / 65535.f;
        float z = 1.f - 0.8f * i / (float)(N - 1);          // longe primeiro
        float near = 1.f - z;
        int tw = (int)((12 + 46 * near) * sc); if (tw < 2) tw = 2;
        int th = (int)((110 + 430 * r2) * (0.45f + near) * sc);
        int x = ox + (int)(r1 * W) - tw / 2;
        int base = hor + (int)(near * H * 0.22f);
        int al = (int)((14 + 34 * near) * alpha / 255);
        SDL_Color c = rgba(150, 200, 255, 255);
        for (int b = 0; b < 10; b++) {                       // mais clara no topo
            int y0 = base - th + th * b / 10;
            gfx_rect(x, y0, tw, th / 10 + 1, with_a(c, al * (10 - b) / 10 + al / 3));
        }
        gfx_rect(x, base - th, tw, 2, with_a(c, al * 4 > 255 ? 255 : al * 4));   // topo brilhante
        gfx_rect(x + tw / 2 - 1, base - th, 2, th, with_a(c, al));              // fio de luz no meio
        int rh = th / 3;                                                          // reflexo no chao
        for (int b = 0; b < 5; b++)
            gfx_rect(x, base + rh * b / 5, tw, rh / 5 + 1, with_a(c, al * (5 - b) / 12));
    }
    // linha do horizonte
    gfx_rect(ox, hor + (int)(H * 0.11f), W, 1, rgba(150, 200, 255, 40 * alpha / 255));
}

static void enter(void)
{
    G.bg = gfx_make_bg(rgba(2, 3, 10, 255), rgba(6, 12, 34, 255), rgba(40, 90, 210, 110), 960, 820, 1200);
    G.zone = Z_ROW;
}

static void input(uint32_t b)
{
    int n = row_n();
    switch (G.zone) {
    case Z_ROW:
        if (b & BTN_RIGHT && G.sel + 1 < n) G.sel++;
        if (b & BTN_LEFT) { if (G.sel > 0) G.sel--; else { G.zone = Z_MENU; G.menu = PG_COUNT - 1; } }
        if (b & BTN_UP && n) { G.zone = Z_BTN; G.btn = 0; }
        if (b & BTN_CROSS) app_launch(recent_index(G.sel));
        break;
    case Z_BTN:
        if (b & BTN_RIGHT && G.btn < 1) G.btn = 1;
        if (b & BTN_LEFT) { if (G.btn) G.btn = 0; else { G.zone = Z_MENU; G.menu = 0; } }
        if (b & BTN_DOWN) G.zone = Z_ROW;
        if (b & BTN_CROSS) { if (G.btn == 0) app_launch(recent_index(G.sel)); else app_go(PG_LIBRARY); }
        break;
    case Z_MENU:
        if (b & BTN_DOWN) { if (G.menu < PG_COUNT - 1) G.menu++; else G.zone = Z_ROW; }
        if (b & BTN_UP && G.menu > 0) G.menu--;
        if (b & BTN_RIGHT) G.zone = n ? Z_BTN : Z_ROW;
        if (b & BTN_CROSS) { if (G.menu == 0) G.zone = Z_BTN; else app_go((Page)G.menu); }
        break;
    }
}

static void draw_static(void)
{
    if (opt()->extra) retro_towers(0, 0, SCREEN_W, SCREEN_H, 1.f, G.page == PG_HOME ? 255 : 150);
    // faixa de nevoa e linhas finas do topo
    gfx_glow(SCREEN_W / 2, SCREEN_H + 120, 900, with_a(G.th.accent, 50));
    draw_logo(MENU_X, 92, 230, 235);
    gfx_rect(MENU_X, 140, SCREEN_W - MENU_X * 2, 1, rgba(150, 200, 255, 50));
    gfx_rect(MENU_X, 1004, SCREEN_W - MENU_X * 2, 1, rgba(150, 200, 255, 40));
    if (G.page == PG_HOME) {
        gfx_rrect(560, 186, 1264, 440, 8, rgba(10, 20, 50, 120));
        gfx_rrect_line(560, 186, 1264, 440, 8, 1, rgba(150, 200, 255, 70));
    } else {
        gfx_rrect(500, 160, 1324, 830, 8, rgba(10, 20, 50, 110));
        gfx_rrect_line(500, 160, 1324, 830, 8, 1, rgba(150, 200, 255, 60));
    }
}

// losango de luz que gira devagar ao lado do item escolhido
static void gem(int cx, int cy, int r, SDL_Color c)
{
    int hw = (int)(jfabs(jcos(G.t * 1.8f)) * r * 0.8f) + 2;   // gira em torno do eixo vertical
    gfx_glow(cx, cy, r * 3, with_a(c, 80));
    gfx_tri(cx, cy - r, cx - hw, cy, cx + hw, cy, with_a(c, 230));
    gfx_tri(cx, cy + r, cx - hw, cy, cx + hw, cy, with_a(c, 150));
}

static void draw_menu(void)
{
    for (int i = 0; i < PG_COUNT; i++) {
        int y = MENU_Y0 + i * MENU_STEP;
        bool active = (int)G.page == i;
        bool f = G.page == PG_HOME && G.zone == Z_MENU && G.menu == i;
        const char* name = i == 0 ? "In\xC3\xAD" "cio" : PAGE_NAMES[i];
        if (f || active) gem(MENU_X + 12, y + 20, f ? 13 : 9, f ? rgba(255, 255, 255, 255) : G.th.accent);
        if (f) gfx_glow(MENU_X + 160, y + 20, 200, with_a(G.th.accent, 60));
        gfx_text(f || active ? FONT_BOLD : FONT_REG, 28, name, MENU_X + 40, y + 4,
                 f ? rgba(255, 255, 255, 255) : active ? PALE : rgba(150, 180, 230, 170), AL_LEFT, 380);
    }
}

static void draw_top(void)
{
    gfx_text(FONT_REG, 46, G.clock, SCREEN_W - MENU_X, 62, rgba(220, 235, 255, 255), AL_RIGHT, 0);
    gfx_text(FONT_REG, 22, G.date, SCREEN_W - MENU_X - 150, 82, rgba(150, 180, 230, 200), AL_RIGHT, 0);
    gfx_circle(SCREEN_W - MENU_X - 310, 94, 6, G.jb_ok ? rgba(110, 230, 170, 255) : rgba(255, 120, 110, 255));
    gfx_text(FONT_REG, 22, G.jb_ok ? "GoldHEN" : "sem GoldHEN", SCREEN_W - MENU_X - 330, 82, rgba(150, 180, 230, 200), AL_RIGHT, 0);
    if (G.page != PG_HOME) gfx_text(FONT_REG, 30, PAGE_NAMES[G.page], 380, 76, PALE, AL_LEFT, 0);
}

static void draw_home(void)
{
    const AppEntry* a = recent_app(G.sel);
    int ai = recent_index(G.sel);
    SDL_Color acc = G.th.accent;
    if (a) {
        gfx_glow(760, 406, 260, with_a(acc, 70));
        draw_app_icon(ai, 604, 230, 352, 10, 255);
        gfx_rrect_line(600, 226, 360, 360, 12, 1, rgba(200, 225, 255, 120));
        gfx_text(FONT_REG, 22, G.sel == 0 ? "\xC3\x9ALTIMO JOGADO" : "SELECIONADO", 1010, 236, with_a(acc, 255), AL_LEFT, 0);
        gfx_text_wrap(FONT_BOLD, 50, a->title, 1006, 268, 780, 60, rgba(255, 255, 255, 255), 2);
        char sub[96];
        snprintf(sub, sizeof(sub), "%s  \xC2\xB7  vers\xC3\xA3o %s", a->title_id, (a->version[0] && a->version[0] != '?') ? a->version : "-");
        gfx_text(FONT_REG, 24, sub, 1010, 404, PALE, AL_LEFT, 780);
        const char* L[2] = { "Iniciar", "Biblioteca" };
        for (int i = 0; i < 2; i++) {
            int x = 1010 + i * 260, y = 486, w = 236;
            bool f = G.zone == Z_BTN && G.btn == i;
            gfx_rrect(x, y, w, 64, 6, f ? with_a(acc, 200) : rgba(120, 170, 255, 30));
            gfx_rrect_line(x, y, w, 64, 6, f ? 2 : 1, f ? rgba(255, 255, 255, 255) : rgba(150, 200, 255, 110));
            if (f) gfx_glow(x + w / 2, y + 32, 170, with_a(acc, 90));
            gfx_icon(i == 0 ? IC_PLAY : IC_GRID, x + 44, y + 32, 24, rgba(255, 255, 255, 255));
            gfx_text(FONT_BOLD, 26, L[i], x + 72, y + 16, rgba(255, 255, 255, 255), AL_LEFT, 0);
        }
    } else {
        gfx_text(FONT_BOLD, 40, G.jb_ok ? "Nenhum app instalado" : "GoldHEN n\xC3\xA3o encontrado", 610, 320, rgba(255, 255, 255, 255), AL_LEFT, 0);
        gfx_text(FONT_REG, 24, "Pressione \xE2\x96\xB3 para procurar de novo", 612, 386, PALE, AL_LEFT, 0);
    }

    // 6 capas quadradas
    int T = tile(), n = row_n();
    gfx_text(FONT_REG, 22, "RECENTES", ROW_X, ROW_Y - 44, with_a(acc, 255), AL_LEFT, 0);
    float target = (float)((G.sel - 5 > 0 ? G.sel - 5 : 0) * (T + ROW_GAP));
    G.ax = approach(G.ax, target, 10);
    for (int i = 0; i < n; i++) {
        int x = ROW_X + i * (T + ROW_GAP) - (int)G.ax;
        if (x < ROW_X - 4 || x + T > SCREEN_W - ROW_X + 4) continue;   // so capas inteiras
        bool f = G.zone == Z_ROW && G.sel == i;
        G.k[i] = approach(G.k[i], f ? 1.f : 0.f, 14);
        int g = (int)(G.k[i] * 8);
        float bob = f ? jsin(G.t * 2.4f) * 3.f : 0;
        int y = ROW_Y - g + (int)bob;
        if (G.k[i] > 0.05f) {
            gfx_glow(x + T / 2, y + T / 2, T, with_a(acc, (int)(120 * G.k[i])));
            gfx_rrect_line(x - g - 5, y - 5, T + g * 2 + 10, T + g * 2 + 10, 10, 2, rgba(255, 255, 255, (int)(255 * G.k[i])));
        }
        draw_app_icon(recent_index(i), x - g, y, T + g * 2, 6, f ? 255 : 215);
        gfx_text(f ? FONT_BOLD : FONT_REG, 19, recent_app(i)->title, x, ROW_Y + T + 18,
                 f ? rgba(255, 255, 255, 255) : rgba(150, 180, 230, 190), AL_LEFT, T);
    }
}

static void draw(void)
{
    trace("Retro: estrelas");
    if (motion() > 0) fx_draw_fast(motion());
    trace("Retro: menu");
    draw_menu();
    draw_top();
    trace("Retro: in\xC3\xAD" "cio");
    if (G.page == PG_HOME) draw_home();
    else page_draw();
    draw_legend(1022, rgba(150, 180, 230, 200),
                "\xE2\x9C\x95 Selecionar    \xE2\x97\x8B Voltar    L1/R1 Telas    \xE2\x96\xB3 Atualizar    OPTIONS Configura\xC3\xA7\xC3\xB5" "es");
}

const Skin SKIN_DEF_RETRO = {
    "Retr\xC3\xB4 2000", "Torres de luz e estrelas",
    "Inspirado nos consoles do come\xC3\xA7o dos anos 2000: fundo escuro, torres de luz, estrelas em movimento, menu de texto e 6 capas recentes.",
    FAM_RETRO, { 0x6FA8FF, 0x8FE3FF, 0xB9A6FF, 0x7CF2D0 },
    "Torres de luz", "Mostra as torres ao fundo", 1, F_DEJAVU, F_DEJAVU_B,
    { { 111, 168, 255, 255 }, { 255, 255, 255, 255 }, { 160, 188, 232, 255 },
      { 120, 170, 255, 18 }, { 150, 200, 255, 50 }, { 150, 200, 255, 60 }, 8, 6 },
    FX_STARS, enter, input, draw_static, draw, { 520, 180, 1284, 790 },
};
