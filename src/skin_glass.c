// Vision Glass: interface premium inspirada em vidro fosco (estilo visionOS) com a navegacao
// de um console moderno. Barra lateral de vidro, destaque grande com a capa e fundo
// desfocado da propria arte, painel compacto de informacoes e 6 capas recentes.
#include "jsl.h"
#include "sysinfo.h"

#include "mathx.h"
#include <stdio.h>
#include <string.h>

enum { Z_ROW, Z_BTN, Z_SIDE };
#define ROW_MAX   24
#define SAFE      48
#define TOP_Y     140          // inicio do conteudo
#define SIDE_X    SAFE
#define SIDE_Y    TOP_Y
#define SIDE_H    (CMD_Y - 18 - TOP_Y)
#define SIDE_STEP 90
#define HERO_H    500
#define INFO_W    340
#define ROW_LABEL (TOP_Y + HERO_H + 22)
#define ROW_Y     (TOP_Y + HERO_H + 66)
#define ROW_GAP   28
#define CMD_Y     972
#define CMD_H     50

// paleta
#define C_BG       rgba(7, 10, 18, 255)
#define C_GLACIAL  rgba(102, 191, 255, 255)
#define C_ELECTRIC rgba(22, 119, 255, 255)
#define C_WHITE    rgba(245, 248, 255, 255)
#define C_GRAPHITE rgba(21, 27, 41, 255)
#define C_PURPLE   rgba(139, 124, 255, 255)
#define C_MUTED    rgba(160, 172, 198, 255)

// itens da barra lateral (Interface Studio abre direto a central de interfaces)
#define SIDE_N 8
#define STUDIO -2
static const int   SIDE_PAGE[SIDE_N] = { PG_HOME, PG_LIBRARY, PG_PKG, PG_DLC, PG_UPDATES, PG_STORAGE, STUDIO, PG_SETTINGS };
static const char* SIDE_NAME[SIDE_N] = { "In\xC3\xAD" "cio", "Biblioteca", "PKG Manager", "DLC Manager", "Updates", "Storage", "Interface Studio", "Configura\xC3\xA7\xC3\xB5" "es" };
static const IconId SIDE_ICON[SIDE_N] = { IC_HOME, IC_GRID, IC_BOX, IC_PUZZLE, IC_REFRESH, IC_DRIVE, IC_SPARK, IC_GEAR };

static bool compact(void) { return opt()->extra != 0; }
static int side_w(void) { return compact() ? 96 : 292; }
static int cx0(void) { return SIDE_X + side_w() + 40; }
static int cw(void) { return SCREEN_W - SAFE - cx0(); }
static int hero_w(void) { return cw() - INFO_W - 24; }
static int row_n(void) { return G.count < ROW_MAX ? G.count : ROW_MAX; }
static int tile(void)
{
    int fit = (cw() - 5 * ROW_GAP) / 6;
    int want = (int)(200 * csz());
    return want < fit ? want : fit;
}

// ---------------------------------------------------------------------------
// vidro
// ---------------------------------------------------------------------------

static void shadow(int x, int y, int w, int h, int r)
{
    for (int i = 3; i >= 1; i--) gfx_rrect(x - i * 3, y + i * 4, w + i * 6, h + i * 3, r + i * 3, rgba(0, 0, 0, 16));
}

static void glass(int x, int y, int w, int h, int r, int fill)
{
    shadow(x, y, w, h, r);
    gfx_blur_rect(x, y, w, h, 14);                                  // vidro fosco sobre o fundo
    gfx_rrect(x, y, w, h, r, rgba(21, 27, 41, fill));
    for (int b = 0; b < 8; b++)                                     // gradiente discreto de cima
        gfx_rect(x + 2, y + r + b * (h / 3 - r) / 8, w - 4, (h / 3 - r) / 8 + 1, rgba(255, 255, 255, 7 - b));
    gfx_rrect_line(x, y, w, h, r, 1, rgba(255, 255, 255, 30));
    gfx_rect(x + r, y + 1, w - r * 2, 1, rgba(255, 255, 255, 46)); // reflexo da borda de cima
}

// ---------------------------------------------------------------------------
// fundo desfocado do destaque (feito com a propria arte do jogo)
// ---------------------------------------------------------------------------

static SDL_Surface* g_hero_bg;
static int g_hero_for = -1, g_hero_age, g_hero_w;

static void hero_backdrop(int ai, int w, int h)
{
    int sw = w / 2, sh = h / 2;
    if (!g_hero_bg || g_hero_w != w) {
        if (g_hero_bg) gfx_img_free(g_hero_bg);
        g_hero_bg = gfx_img_new(sw, sh);
        g_hero_w = w; g_hero_for = -1;
        if (!g_hero_bg) return;
    }
    if (ai != g_hero_for) { g_hero_for = ai; g_hero_age = 0; }
    if (g_hero_age > 24) return;                      // pronto: so refaz se a arte ainda carregava
    g_hero_age++;
    bool pending = g_media_pending;
    gfx_target(g_hero_bg);
    gfx_rect(0, 0, sw, sh, C_BG);
    draw_app_art(ai, -sw / 8, -sh / 8, sw + sw / 4, sh + sh / 4, 255);
    gfx_blur_rect(0, 0, sw, sh, 12);
    gfx_rect(0, 0, sw, sh, rgba(7, 10, 18, 150));                  // escurece para o texto
    for (int i = 0; i < 10; i++)                                     // mais escuro a direita
        gfx_rect(sw * 4 / 10 + i * sw / 16, 0, sw / 16 + 1, sh, rgba(7, 10, 18, 8 + i * 8));
    gfx_target(NULL);
    // cantos arredondados: zera o alfa fora do raio
    int r = 14;
    for (int y = 0; y < r; y++)
        for (int x = 0; x < r; x++) {
            int dx = r - x, dy = r - y;
            if (dx * dx + dy * dy <= r * r) continue;
            uint32_t* p0 = (uint32_t*)((uint8_t*)g_hero_bg->pixels + (size_t)y * g_hero_bg->pitch);
            uint32_t* p1 = (uint32_t*)((uint8_t*)g_hero_bg->pixels + (size_t)(sh - 1 - y) * g_hero_bg->pitch);
            p0[x] = p0[sw - 1 - x] = p1[x] = p1[sw - 1 - x] = 0;
        }
    if (g_media_pending && !pending) g_hero_age = 0;   // a arte ainda nao chegou: tenta de novo
}

// ---------------------------------------------------------------------------
// interface
// ---------------------------------------------------------------------------

static void enter(void)
{
    G.bg = gfx_make_bg(rgba(7, 10, 18, 255), rgba(9, 13, 26, 255), rgba(22, 119, 255, 70), 1560, 80, 1150);
    G.zone = Z_ROW;
    g_hero_for = -1;
    G.area = (SDL_Rect){ cx0(), TOP_Y, cw(), CMD_Y - 26 - TOP_Y };
}

static void side_go(int i)
{
    int p = SIDE_PAGE[i];
    if (p == STUDIO) { app_go(PG_SETTINGS); G.st_tab = 0; G.st_zone = 1; return; }
    if (p == PG_HOME) { G.zone = Z_BTN; G.btn = 0; return; }
    app_go((Page)p);
}

static void input(uint32_t b)
{
    int n = row_n();
    G.area = (SDL_Rect){ cx0(), TOP_Y, cw(), CMD_Y - 26 - TOP_Y };
    if (G.details) {                                  // painel de detalhes aberto
        int ai = recent_index(G.sel);
        if (b & BTN_RIGHT && G.det_btn < 2) G.det_btn++;
        if (b & BTN_LEFT && G.det_btn > 0) G.det_btn--;
        if (b & BTN_CIRCLE) G.details = false;
        if (b & BTN_CROSS && ai >= 0) {
            if (G.det_btn == 0) app_launch(ai);
            else if (G.det_btn == 1) { fav_toggle(G.apps[ai].title_id); app_toast(fav_has(G.apps[ai].title_id) ? "Adicionado aos favoritos" : "Removido dos favoritos"); }
            else G.details = false;
        }
        return;
    }
    switch (G.zone) {
    case Z_ROW:
        if (b & BTN_RIGHT && G.sel + 1 < n) G.sel++;
        if (b & BTN_LEFT) { if (G.sel > 0) G.sel--; else { G.zone = Z_SIDE; G.menu = 0; } }
        if (b & BTN_UP && n) { G.zone = Z_BTN; G.btn = 0; }
        if (b & BTN_CROSS) app_launch(recent_index(G.sel));
        if (b & BTN_SQUARE && n) { const AppEntry* a = recent_app(G.sel); fav_toggle(a->title_id); app_toast(fav_has(a->title_id) ? "Adicionado aos favoritos" : "Removido dos favoritos"); }
        break;
    case Z_BTN:
        if (b & BTN_RIGHT && G.btn < 2) G.btn++;
        if (b & BTN_LEFT) { if (G.btn > 0) G.btn--; else { G.zone = Z_SIDE; G.menu = 0; } }
        if (b & BTN_DOWN) G.zone = Z_ROW;
        if (b & BTN_CROSS) {
            if (G.btn == 0) app_launch(recent_index(G.sel));
            else if (G.btn == 1) { G.details = true; G.det_btn = 0; anim_kick(300); }
            else app_go(PG_LIBRARY);
        }
        break;
    case Z_SIDE:
        if (b & BTN_DOWN && G.menu < SIDE_N - 1) G.menu++;
        if (b & BTN_UP && G.menu > 0) G.menu--;
        if (b & BTN_RIGHT) G.zone = n ? Z_BTN : Z_ROW;
        if (b & BTN_CROSS) side_go(G.menu);
        break;
    }
}

static void draw_static(void)
{
    G.area = (SDL_Rect){ cx0(), TOP_Y, cw(), CMD_Y - 26 - TOP_Y };
    // luzes ambiente (azul eletrico em cima, roxo sutil embaixo)
    gfx_glow(260, 1040, 640, rgba(139, 124, 255, 34));
    gfx_glow(cx0() + cw() / 2, 560, 760, rgba(102, 191, 255, 14));

    draw_logo(SAFE + 8, 84, 250, 255);
    glass(SIDE_X, SIDE_Y, side_w(), SIDE_H, 28, 150);
    if (G.page == PG_HOME) {
        glass(cx0() + hero_w() + 24, TOP_Y, INFO_W, HERO_H, 28, 150);
        shadow(cx0(), TOP_Y, hero_w(), HERO_H, 28);
    } else {
        glass(cx0() - 20, TOP_Y - 4, cw() + 20, CMD_Y - 22 - TOP_Y + 4, 28, 120);
    }
    // barra de comandos
    gfx_blur_rect(cx0(), CMD_Y, cw(), CMD_H, 10);
}

static void draw_side(void)
{
    int w = side_w();
    for (int i = 0; i < SIDE_N; i++) {
        int x = SIDE_X + 12, y = SIDE_Y + 24 + i * SIDE_STEP, iw = w - 24, ih = 70;
        int p = SIDE_PAGE[i];
        bool active = p == STUDIO ? (G.page == PG_SETTINGS && G.st_tab == 0) : p == PG_SETTINGS ? (G.page == PG_SETTINGS && G.st_tab != 0) : (int)G.page == p;
        bool f = G.page == PG_HOME && !G.details && G.zone == Z_SIDE && G.menu == i;
        if (active) {
            gfx_rrect(x, y, iw, ih, 20, rgba(22, 119, 255, 56));
            gfx_rect(x - 6, y + 20, 3, ih - 40, C_GLACIAL);
        }
        if (f) {
            gfx_glow(x + iw / 2, y + ih / 2, iw, rgba(102, 191, 255, 34));
            gfx_rrect_line(x, y, iw, ih, 20, 2, C_GLACIAL);
        }
        SDL_Color c = active || f ? C_WHITE : C_MUTED;
        int ix = compact() ? x + iw / 2 : x + 40;
        gfx_icon(SIDE_ICON[i], ix, y + ih / 2, 30, c);
        if (!compact()) gfx_text(active || f ? FONT_BOLD : FONT_REG, 26, SIDE_NAME[i], x + 78, y + 22, c, AL_LEFT, iw - 90);
    }
    if (!compact()) gfx_text(FONT_REG, 19, "JS LAUNCHER v" JSL_VERSION, SIDE_X + w / 2, SIDE_Y + SIDE_H - 44, rgba(160, 172, 198, 150), AL_CENTER, 0);
}

static void draw_top(void)
{
    const char* sec = G.page == PG_SETTINGS && G.st_tab == 0 ? "Interface Studio" : PAGE_NAMES[G.page];
    gfx_rect(SAFE + 280, 66, 1, 38, rgba(255, 255, 255, 40));
    gfx_text(FONT_REG, 30, sec, SAFE + 304, 68, rgba(245, 248, 255, 230), AL_LEFT, 0);

    int rx = SCREEN_W - SAFE;
    gfx_text(FONT_BOLD, 40, G.clock, rx, 60, C_WHITE, AL_RIGHT, 0);
    int cwid = gfx_text_w(FONT_BOLD, 40, G.clock);
    gfx_text(FONT_REG, 23, G.date, rx - cwid - 24, 74, C_MUTED, AL_RIGHT, 0);
    int dx = rx - cwid - 24 - gfx_text_w(FONT_REG, 23, G.date) - 40;
    // indicadores discretos
    float pul = motion() > 0 ? 0.65f + 0.35f * jsin(G.t * 2.2f) : 1.f;
    SDL_Color dot = G.jb_ok ? rgba(110, 231, 183, (int)(255 * pul)) : rgba(255, 128, 110, 255);
    const char* jb = G.jb_ok ? "GoldHEN" : "Sem GoldHEN";
    int jw = gfx_text_w(FONT_REG, 22, jb);
    gfx_rrect(dx - jw - 44, 66, jw + 44, 40, 20, rgba(255, 255, 255, 14));
    gfx_circle(dx - jw - 24, 86, 6, dot);
    gfx_text(FONT_REG, 22, jb, dx - 12, 75, C_MUTED, AL_RIGHT, 0);
    gfx_icon(IC_PAD, dx - jw - 84, 86, 32, C_MUTED);
}

static void keycap(int* x, int y, const char* glyph, const char* label)
{
    int gw = gfx_text_w(FONT_BOLD, 19, glyph);
    int kw = gw + 22 < 34 ? 34 : gw + 22;
    gfx_rrect(*x, y + 8, kw, 34, 17, rgba(255, 255, 255, 30));
    gfx_text(FONT_BOLD, 19, glyph, *x + kw / 2, y + 15, C_WHITE, AL_CENTER, 0);
    gfx_text(FONT_REG, 22, label, *x + kw + 10, y + 13, rgba(200, 210, 232, 235), AL_LEFT, 0);
    *x += kw + 10 + gfx_text_w(FONT_REG, 22, label) + 30;
}

static void draw_commands(void)
{
    const char* K[6]; const char* L[6]; int n = 0;
    #define ADD(k, l) do { K[n] = k; L[n] = l; n++; } while (0)
    const char* X = "\xE2\x9C\x95", *O = "\xE2\x97\x8B", *T = "\xE2\x96\xB3", *S = "\xE2\x96\xA1";
    if (G.page == PG_HOME && G.details) { ADD(X, "Confirmar"); ADD(O, "Fechar"); }
    else if (G.page == PG_HOME) {
        ADD(X, G.zone == Z_SIDE ? "Abrir" : "Selecionar");
        if (G.zone == Z_ROW) ADD(S, "Favoritar");
        ADD("L1 R1", "Telas"); ADD(T, "Atualizar"); ADD("OPTIONS", "Configura\xC3\xA7\xC3\xB5" "es");
    } else if (G.page == PG_LIBRARY) {
        if (G.lib_zone == 0) { ADD(X, "Iniciar"); ADD(S, "Favoritar"); ADD("\xE2\x86\x91", "Ferramentas"); }
        else if (G.lib_zone == 1) { ADD(X, "Alterar"); ADD(S, "Limpar pesquisa"); }
        else ADD(X, "Pesquisar");
        ADD(O, "Voltar"); ADD("L1 R1", "Telas");
    } else {
        ADD(X, "Selecionar"); ADD(O, "Voltar"); ADD("L1 R1", "Telas"); ADD(T, "Atualizar");
    }
    #undef ADD
    int total = 0;
    for (int i = 0; i < n; i++) {
        int gw = gfx_text_w(FONT_BOLD, 19, K[i]); int kw = gw + 22 < 34 ? 34 : gw + 22;
        total += kw + 10 + gfx_text_w(FONT_REG, 22, L[i]) + 30;
    }
    total += 10;
    int x = cx0() + (cw() - total) / 2;
    gfx_rrect(x - 8, CMD_Y, total + 6, CMD_H, CMD_H / 2, rgba(21, 27, 41, 170));
    gfx_rrect_line(x - 8, CMD_Y, total + 6, CMD_H, CMD_H / 2, 1, rgba(255, 255, 255, 26));
    x += 12;
    for (int i = 0; i < n; i++) keycap(&x, CMD_Y, K[i], L[i]);
}

static int button_w(const char* label) { return gfx_text_w(FONT_BOLD, 26, label) + 92; }

static void button(int x, int y, int w, const char* label, IconId ic, bool primary, bool focus)
{
    int h = 64;
    if (focus) gfx_glow(x + w / 2, y + h / 2, w * 2 / 3, rgba(102, 191, 255, 50));
    if (primary) gfx_rrect(x, y, w, h, h / 2, focus ? rgba(56, 145, 255, 255) : C_ELECTRIC);
    else gfx_rrect(x, y, w, h, h / 2, rgba(255, 255, 255, focus ? 46 : 22));
    gfx_rrect_line(x, y, w, h, h / 2, focus ? 2 : 1, focus ? C_GLACIAL : rgba(255, 255, 255, 36));
    int tw = gfx_text_w(FONT_BOLD, 26, label);
    int sx = x + (w - tw - 40) / 2;
    gfx_icon(ic, sx + 12, y + h / 2, 24, C_WHITE);
    gfx_text(FONT_BOLD, 26, label, sx + 38, y + 18, C_WHITE, AL_LEFT, 0);
}

static void chip(int x, int y, const char* s, SDL_Color c, int* w)
{
    int tw = gfx_text_w(FONT_BOLD, 18, s);
    gfx_rrect(x, y, tw + 28, 32, 16, with_a(c, 46));
    gfx_text(FONT_BOLD, 18, s, x + 14, y + 7, c, AL_LEFT, 0);
    *w = tw + 28;
}

static void draw_home(void)
{
    int x0 = cx0(), hw = hero_w();
    const AppEntry* a = recent_app(G.sel);
    int ai = recent_index(G.sel);
    SDL_Color acc = theme()->accent;

    // destaque
    if (a) {
        hero_backdrop(ai, hw, HERO_H);
        if (g_hero_bg) gfx_tex(g_hero_bg, x0, TOP_Y, hw, HERO_H, 255);
    } else gfx_rrect(x0, TOP_Y, hw, HERO_H, 28, rgba(21, 27, 41, 160));
    gfx_rrect_line(x0, TOP_Y, hw, HERO_H, 28, 1, rgba(255, 255, 255, 34));
    gfx_rect(x0 + 28, TOP_Y + 1, hw - 56, 1, rgba(255, 255, 255, 56));

    if (a) {
        int cs = HERO_H - 100, cx = x0 + 50, cy = TOP_Y + 50;
        gfx_glow(cx + cs / 2, cy + cs / 2 + 20, cs * 3 / 4, rgba(0, 0, 0, 90));
        gfx_glow(cx + cs / 2, cy + cs / 2, cs * 2 / 3, with_a(acc, 40));
        draw_app_icon(ai, cx, cy, cs, 22, 255);
        gfx_rrect_line(cx, cy, cs, cs, 22, 1, rgba(255, 255, 255, 40));

        int tx = cx + cs + 48, tw = x0 + hw - 40 - tx, w;
        int chx = tx;
        chip(chx, cy + 4, a->has_patch ? "ATUALIZADO" : "INSTALADO", a->has_patch ? rgba(110, 231, 183, 255) : C_GLACIAL, &w); chx += w + 10;
        chip(chx, cy + 4, app_is_game(a) ? "JOGO" : "HOMEBREW", rgba(200, 190, 255, 255), &w); chx += w + 10;
        if (fav_has(a->title_id)) chip(chx, cy + 4, "\xE2\x98\x85 FAVORITO", rgba(255, 214, 102, 255), &w);
        int lines = gfx_text_wrap(FONT_BOLD, 60, a->title, tx, cy + 56, tw, 60, C_WHITE, 2) / 60;
        int y = cy + 56 + (lines > 0 ? lines : 1) * 60 + 12;
        gfx_text(FONT_REG, 26, a->title_id, tx, y, C_GLACIAL, AL_LEFT, 0);
        y += 44;
        char info[128];
        snprintf(info, sizeof(info), "Vers\xC3\xA3o %s  \xC2\xB7  %s  \xC2\xB7  %d DLC",
                 strcmp(a->version, "?") && a->version[0] ? a->version : "?", a->has_patch ? "Atualiza\xC3\xA7\xC3\xA3o instalada" : "Vers\xC3\xA3o base", a->dlc_count);
        gfx_text(FONT_REG, 24, info, tx, y, C_MUTED, AL_LEFT, tw);

        const char* L[3] = { "Iniciar", "Detalhes", "Biblioteca" };
        IconId I[3] = { IC_PLAY, IC_INFO, IC_GRID };
        int bx = tx, by = cy + cs - 64;
        for (int i = 0; i < 3; i++) {
            int bw = button_w(L[i]) + (i == 0 ? 30 : 0);
            button(bx, by, bw, L[i], I[i], i == 0, !G.details && G.zone == Z_BTN && G.btn == i);
            bx += bw + 14;
        }
    } else {
        gfx_text(FONT_BOLD, 46, G.jb_ok ? "Nenhum app instalado" : "GoldHEN n\xC3\xA3o encontrado", x0 + 56, TOP_Y + 180, C_WHITE, AL_LEFT, 0);
        gfx_text(FONT_REG, 26, "Ative o GoldHEN e pressione \xE2\x96\xB3 para procurar os apps", x0 + 58, TOP_Y + 250, C_MUTED, AL_LEFT, 0);
    }

    // painel de informacoes
    int ix = x0 + hw + 24, iy = TOP_Y;
    gfx_text(FONT_BOLD, 20, "VIS\xC3\x83O GERAL", ix + 32, iy + 30, C_MUTED, AL_LEFT, 0);
    char v[4][64], s2[4][64];
    snprintf(v[0], 64, "%d", G.count);
    snprintf(s2[0], 64, "jogos e apps  \xC2\xB7  %d favoritos", G.fav_count);
    if (g_drive_count > 0 && g_drives[0].ok) { snprintf(v[1], 64, "%s", fmt_size(g_drives[0].free)); snprintf(s2[1], 64, "livres de %s", fmt_size(g_drives[0].total)); }
    else { snprintf(v[1], 64, "Indispon\xC3\xADvel"); snprintf(s2[1], 64, "armazenamento interno"); }
    snprintf(v[2], 64, "%s", SKINS[G.cur]->name); snprintf(s2[2], 64, "interface em uso");
    snprintf(v[3], 64, "%s", G.jb_ok ? "GoldHEN ativo" : "Sem GoldHEN"); snprintf(s2[3], 64, "status do sistema");
    IconId ic[4] = { IC_APPS, IC_DRIVE, IC_PALETTE, IC_CHECK };
    SDL_Color icc[4] = { C_GLACIAL, C_GLACIAL, C_PURPLE, G.jb_ok ? rgba(110, 231, 183, 255) : rgba(255, 128, 110, 255) };
    for (int i = 0; i < 4; i++) {
        int y = iy + 76 + i * 104;
        if (i) gfx_rect(ix + 32, y - 14, INFO_W - 64, 1, rgba(255, 255, 255, 22));
        gfx_rrect(ix + 32, y + 4, 52, 52, 16, with_a(icc[i], 34));
        gfx_icon(ic[i], ix + 58, y + 30, 26, icc[i]);
        gfx_text(FONT_BOLD, 29, v[i], ix + 100, y + 2, C_WHITE, AL_LEFT, INFO_W - 120);
        gfx_text(FONT_REG, 20, s2[i], ix + 101, y + 40, C_MUTED, AL_LEFT, INFO_W - 120);
    }

    // recentes: 6 capas quadradas
    int T = tile(), n = row_n();
    gfx_text(FONT_BOLD, 28, "Continue jogando", x0 + 4, ROW_LABEL, C_WHITE, AL_LEFT, 0);
    char cnt[48];
    snprintf(cnt, sizeof(cnt), "%d de %d recentes", n < 6 ? n : 6, G.count);
    gfx_text(FONT_REG, 21, cnt, x0 + cw() - 4, ROW_LABEL + 6, C_MUTED, AL_RIGHT, 0);
    float target = (float)((G.sel - 5 > 0 ? G.sel - 5 : 0) * (T + ROW_GAP));
    G.ax = approach(G.ax, target, 10);
    for (int i = 0; i < n; i++) {
        int x = x0 + i * (T + ROW_GAP) - (int)G.ax;
        if (x < x0 - 4 || x + T > x0 + cw() + 4) continue;     // so capas inteiras (sem recorte do SDL)
        bool f = !G.details && G.zone == Z_ROW && G.sel == i;
        G.k[i] = approach(G.k[i], f ? 1.f : 0.f, 14);
        int lift = (int)(G.k[i] * 10), g = (int)(G.k[i] * 6);
        int y = ROW_Y - lift;
        gfx_rrect(x + 6, ROW_Y + 10, T - 12, T, 20, rgba(0, 0, 0, 40 + (int)(40 * G.k[i])));   // sombra (profundidade)
        if (G.k[i] > 0.05f) {
            gfx_glow(x + T / 2, y + T / 2, T, rgba(102, 191, 255, (int)(60 * G.k[i])));
            gfx_rrect_line(x - g - 6, y - g - 6, T + g * 2 + 12, T + g * 2 + 12, 26, 3, rgba(102, 191, 255, (int)(255 * G.k[i])));
        }
        draw_app_icon(recent_index(i), x - g, y - g, T + g * 2, 20, 255);
        if (fav_has(recent_app(i)->title_id)) gfx_icon(IC_STAR, x - g + T + g * 2 - 24, y - g + 24, 22, rgba(255, 214, 102, 255));
        gfx_text(f ? FONT_BOLD : FONT_REG, 21, recent_app(i)->title, x, ROW_Y + T + 16,
                 f ? C_WHITE : rgba(160, 172, 198, 220), AL_LEFT, T);
    }
}

static void draw_details(void)
{
    int ai = recent_index(G.sel);
    if (ai < 0) { G.details = false; return; }
    AppEntry* a = &G.apps[ai];
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, rgba(3, 5, 10, 170));
    int w = 1180, h = 620, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2 - 20;
    shadow(x, y, w, h, 32);
    gfx_rrect(x, y, w, h, 32, rgba(21, 27, 41, 245));
    gfx_rrect_line(x, y, w, h, 32, 1, rgba(255, 255, 255, 40));
    gfx_rect(x + 32, y + 1, w - 64, 1, rgba(255, 255, 255, 60));
    int cs = 420;
    gfx_glow(x + 50 + cs / 2, y + 50 + cs / 2, cs * 3 / 4, with_a(theme()->accent, 50));
    draw_app_icon(ai, x + 50, y + 50, cs, 22, 255);
    int tx = x + 50 + cs + 50, tw = w - (tx - x) - 50;
    gfx_text(FONT_BOLD, 20, "DETALHES", tx, y + 56, C_GLACIAL, AL_LEFT, 0);
    int lines = gfx_text_wrap(FONT_BOLD, 46, a->title, tx, y + 86, tw, 50, C_WHITE, 2) / 50;
    int ry = y + 96 + (lines > 0 ? lines : 1) * 50;
    const char* L[6] = { "Title ID", "Vers\xC3\xA3o", "Atualiza\xC3\xA7\xC3\xA3o", "DLC", "Tipo", "Favorito" };
    char V[6][64];
    snprintf(V[0], 64, "%s", a->title_id);
    snprintf(V[1], 64, "%s", strcmp(a->version, "?") && a->version[0] ? a->version : "desconhecida");
    snprintf(V[2], 64, "%s", a->has_patch ? "instalada" : "nenhuma");
    snprintf(V[3], 64, "%d instalado%s", a->dlc_count, a->dlc_count == 1 ? "" : "s");
    snprintf(V[4], 64, "%s", app_is_game(a) ? "Jogo" : "Homebrew");
    snprintf(V[5], 64, "%s", fav_has(a->title_id) ? "Sim" : "N\xC3\xA3o");
    for (int i = 0; i < 6; i++) {
        int yy = ry + i * 44;
        if (yy + 40 > y + h - 110) break;
        gfx_text(FONT_REG, 23, L[i], tx, yy, C_MUTED, AL_LEFT, 0);
        gfx_text(FONT_BOLD, 23, V[i], tx + tw, yy, C_WHITE, AL_RIGHT, tw / 2);
        gfx_rect(tx, yy + 36, tw, 1, rgba(255, 255, 255, 18));
    }
    const char* B[3] = { "Iniciar", fav_has(a->title_id) ? "Desfavoritar" : "Favoritar", "Fechar" };
    IconId I[3] = { IC_PLAY, IC_STAR, IC_BACK };
    int bx = tx;
    for (int i = 0; i < 3; i++) { int bw = button_w(B[i]); button(bx, y + h - 50 - 64, bw, B[i], I[i], i == 0, G.det_btn == i); bx += bw + 14; }
}

static void draw(void)
{
    G.area = (SDL_Rect){ cx0(), TOP_Y, cw(), CMD_Y - 26 - TOP_Y };
    // transicao de pagina: desliza 28 px e aparece
    float k = (SDL_GetTicks() - G.page_at) / 320.f;
    if (k > 1 || motion() == 0) k = 1;
    float e = 1 - (1 - k) * (1 - k);
    G.page_dy = (int)((1 - e) * 28);

    trace("Glass: efeitos");
    if (motion() > 0) fx_draw_fast(motion());
    draw_side();
    draw_top();
    if (G.page == PG_HOME) draw_home();
    else page_draw();
    if (k < 1)   // aparece suave por cima do fundo
        gfx_rect(cx0() - 20, TOP_Y - 4, cw() + 20, CMD_Y - 22 - TOP_Y + 4, rgba(7, 10, 18, (int)((1 - e) * 200)));
    G.page_dy = 0;
    draw_commands();
    if (G.page == PG_HOME && G.details) draw_details();
}

const Skin SKIN_DEF_GLASS = {
    "Vision Glass", "Vidro fosco premium",
    "Pain\xC3\xA9is de vidro fosco, barra lateral elegante, destaque grande com a capa e fundo desfocado.",
    FAM_ORIGINAL, { 0x66BFFF, 0x1677FF, 0x8B7CFF, 0x7FE0C2 },
    "Barra compacta", "S\xC3\xB3 \xC3\xAD" "cones na barra lateral", 0, F_INTER, F_INTER_B,
    { { 102, 191, 255, 255 }, { 245, 248, 255, 255 }, { 160, 172, 198, 255 },
      { 255, 255, 255, 14 }, { 255, 255, 255, 34 }, { 102, 191, 255, 34 }, 24, 18 },
    FX_CALM, enter, input, draw_static, draw, { 380, 140, 1492, 806 },
};
