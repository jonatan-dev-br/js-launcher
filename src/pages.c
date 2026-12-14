// Paginas compartilhadas por todas as interfaces: Biblioteca e Configuracoes
// (com a central INTERFACE). Cada interface define onde elas aparecem (page_area).
#include "jsl.h"

#include <stdio.h>
#include <string.h>
#include "mathx.h"

#define LIB_TILE 232
#define LIB_GAP  30
#define LIB_NAME 34

enum { TAB_INTERFACE, TAB_LIBRARY, TAB_ABOUT, TAB_COUNT };
enum { Z_TABS, Z_CARDS, Z_DETAIL, Z_LIBROWS };
// itens do painel de detalhes
enum { D_PREVIEW, D_APPLY, D_PREFER, D_RESTORE, D_ACCENT, D_MOTION, D_SIZE, D_EXTRA, D_COUNT };

static SDL_Rect A;   // area da pagina

// ---------------------------------------------------------------------------
// Biblioteca
// ---------------------------------------------------------------------------

// Layout: cabecalho, barra de ferramentas (pesquisa, filtro, ordem, modo) e, embaixo,
// a grade/lista a esquerda e a previa do jogo escolhido a direita.
#define LIB_HEAD  96
#define LIB_BAR   56
#define LIB_TOP   (LIB_HEAD + LIB_BAR + 24)
#define PREV_W    400
#define LIST_H    100

static int g_view[APP_MAX], g_nview;

static int lib_gw(void) { return A.w - PREV_W - 28; }
static int lib_cols(void)
{
    int c = (lib_gw() + LIB_GAP) / (LIB_TILE + LIB_GAP);
    return c < 2 ? 2 : c;
}
static int lib_tile(void)
{
    int c = lib_cols();
    int t = (lib_gw() - (c - 1) * LIB_GAP) / c;
    int th = (A.h - LIB_TOP) / 2 - LIB_NAME - LIB_GAP;      // sempre 2 fileiras inteiras
    return t < th ? t : th;
}
static int lib_left(void) { int c = lib_cols(), t = lib_tile(); return (lib_gw() - (c * (t + LIB_GAP) - LIB_GAP)) / 2; }
static int lib_sel_app(void) { return (G.lib_sel >= 0 && G.lib_sel < g_nview) ? g_view[G.lib_sel] : -1; }

static const char* letter_name(int l)
{
    static char s[8];
    if (l == 0) return "Tudo";
    if (l == 27) return "0-9 / outros";
    s[0] = (char)('A' + l - 1); s[1] = 0;
    return s;
}

static void lib_refresh(void)
{
    g_nview = lib_view(g_view);
    if (G.lib_sel >= g_nview) G.lib_sel = g_nview ? g_nview - 1 : 0;
    if (G.lib_sel < 0) G.lib_sel = 0;
}

static void lib_input(uint32_t b)
{
    lib_refresh();
    static char msg[160];
    if (G.lib_zone == 2) {                       // escolhendo a letra
        if (b & BTN_RIGHT) G.lib_pick = (G.lib_pick + 1) % 28;
        if (b & BTN_LEFT) G.lib_pick = (G.lib_pick + 27) % 28;
        if (b & BTN_DOWN) G.lib_pick = (G.lib_pick + 7) % 28;
        if (b & BTN_UP) G.lib_pick = (G.lib_pick + 21) % 28;
        if (b & BTN_CROSS) { G.lib_letter = G.lib_pick; G.lib_sel = 0; G.lib_zone = 0; lib_refresh();
            snprintf(msg, sizeof(msg), "Pesquisa: %s  \xC2\xB7  %d resultado%s", letter_name(G.lib_letter), g_nview, g_nview == 1 ? "" : "s"); app_toast(msg); }
        if (b & BTN_CIRCLE) G.lib_zone = 1;
        return;
    }
    if (G.lib_zone == 1) {                       // barra de ferramentas
        if (b & BTN_RIGHT && G.lib_tool < 3) G.lib_tool++;
        if (b & BTN_LEFT && G.lib_tool > 0) G.lib_tool--;
        if (b & BTN_DOWN) G.lib_zone = 0;
        if (b & BTN_CIRCLE) { G.lib_zone = 0; return; }
        if (b & BTN_CROSS) {
            switch (G.lib_tool) {
            case 0: G.lib_zone = 2; G.lib_pick = G.lib_letter; break;
            case 1: G.lib_filter = (G.lib_filter + 1) % LIB_FILTER_COUNT; G.lib_sel = 0; settings_save(); break;
            case 2: app_cycle_sort(1); G.lib_sel = 0; break;
            case 3: G.lib_mode ^= 1; settings_save(); break;
            }
        }
        if (b & BTN_SQUARE && G.lib_letter) { G.lib_letter = 0; G.lib_sel = 0; app_toast("Pesquisa limpa"); }
        return;
    }
    int cols = G.lib_mode ? 1 : lib_cols();
    if (b & BTN_RIGHT && !G.lib_mode && G.lib_sel + 1 < g_nview && (G.lib_sel + 1) % cols) G.lib_sel++;
    if (b & BTN_LEFT && !G.lib_mode && G.lib_sel % cols) G.lib_sel--;
    if (b & BTN_DOWN) { if (G.lib_sel + cols < g_nview) G.lib_sel += cols; else if (G.lib_sel / cols < (g_nview - 1) / cols) G.lib_sel = g_nview - 1; }
    if (b & BTN_UP) { if (G.lib_sel - cols >= 0) G.lib_sel -= cols; else G.lib_zone = 1; }
    if (b & BTN_CROSS && lib_sel_app() >= 0) app_launch(lib_sel_app());
    if (b & BTN_SQUARE && lib_sel_app() >= 0) {
        AppEntry* a = &G.apps[lib_sel_app()];
        fav_toggle(a->title_id);
        snprintf(msg, sizeof(msg), fav_has(a->title_id) ? "\xE2\x98\x85 %s adicionado aos favoritos" : "%s removido dos favoritos", a->title);
        app_toast(msg);
        lib_refresh();
    }
    if (b & BTN_CIRCLE) app_go(PG_HOME);
}

static void chip(int x, int y, const char* label, const char* value, IconId ic, bool focus, int* out_w)
{
    const Theme* th = theme();
    char s[96];
    snprintf(s, sizeof(s), "%s%s%s", label, value ? ": " : "", value ? value : "");
    int w = gfx_text_w(FONT_BOLD, 22, s) + 76;
    gfx_rrect(x, y, w, LIB_BAR - 6, (LIB_BAR - 6) / 2, focus ? with_a(th->accent, 70) : th->panel);
    gfx_rrect_line(x, y, w, LIB_BAR - 6, (LIB_BAR - 6) / 2, focus ? 2 : 1, focus ? th->accent : th->line);
    gfx_icon(ic, x + 30, y + (LIB_BAR - 6) / 2, 22, focus ? th->text : th->muted);
    gfx_text(focus ? FONT_BOLD : FONT_REG, 22, s, x + 52, y + 12, focus ? th->text : th->muted, AL_LEFT, 0);
    *out_w = w;
}

static void draw_star(int cx, int cy, int r, SDL_Color c)
{
    // estrela de 5 pontas feita de triangulos
    int px[10], py[10];
    for (int i = 0; i < 10; i++) {
        float an = -1.5708f + i * 0.6283f, rr = i % 2 ? r * 0.45f : (float)r;
        px[i] = cx + (int)(jcos(an) * rr); py[i] = cy + (int)(jsin(an) * rr);
    }
    for (int i = 0; i < 10; i++) gfx_tri(cx, cy, px[i], py[i], px[(i + 1) % 10], py[(i + 1) % 10], c);
}

static void lib_preview(int x, int y, int w, int h)
{
    const Theme* th = theme();
    gfx_rrect(x, y, w, h, th->radius, th->panel);
    gfx_rrect_line(x, y, w, h, th->radius, 1, th->line);
    int ai = lib_sel_app();
    if (ai < 0) return;
    AppEntry* a = &G.apps[ai];
    int cs = w - 80; if (cs > h - 300) cs = h - 300; if (cs < 120) cs = 120;
    int cxp = x + (w - cs) / 2;
    gfx_glow(x + w / 2, y + 36 + cs / 2, cs * 3 / 4, with_a(th->accent, 60));
    draw_app_icon(ai, cxp, y + 36, cs, th->tile_radius, 255);
    if (fav_has(a->title_id)) draw_star(cxp + cs - 26, y + 62, 16, rgba(255, 214, 102, 255));
    int ty = y + 56 + cs;
    int used = gfx_text_wrap(FONT_BOLD, 30, a->title, x + 28, ty, w - 56, 36, th->text, 2) / 36;
    ty += (used > 0 ? used : 1) * 36 + 10;
    char line[96];
    const char* L[4]; char v[4][64];
    L[0] = "Title ID";   snprintf(v[0], 64, "%s", a->title_id);
    L[1] = "Vers\xC3\xA3o";  snprintf(v[1], 64, "%s", strcmp(a->version, "?") && a->version[0] ? a->version : "desconhecida");
    L[2] = "Atualiza\xC3\xA7\xC3\xA3o"; snprintf(v[2], 64, "%s", a->has_patch ? "instalada" : "nenhuma");
    L[3] = "DLC";        snprintf(v[3], 64, "%d", a->dlc_count);
    for (int i = 0; i < 4 && ty + 34 < y + h - 56; i++) {
        gfx_text(FONT_REG, 21, L[i], x + 28, ty, th->muted, AL_LEFT, 0);
        gfx_text(FONT_BOLD, 21, v[i], x + w - 28, ty, th->text, AL_RIGHT, w / 2);
        ty += 34;
    }
    snprintf(line, sizeof(line), "\xE2\x9C\x95 Iniciar    \xE2\x96\xA1 %s", fav_has(a->title_id) ? "Desfavoritar" : "Favoritar");
    gfx_text(FONT_REG, 20, line, x + w / 2, y + h - 42, th->muted, AL_CENTER, 0);
}

static void draw_library(void)
{
    const Theme* th = theme();
    lib_refresh();
    char sub[200];
    snprintf(sub, sizeof(sub), "%d de %d %s  \xC2\xB7  %d favoritos", g_nview, G.count, G.count == 1 ? "app" : "apps", G.fav_count);
    gfx_text(FONT_BOLD, 44, "Biblioteca", A.x + 8, A.y + 6, th->text, AL_LEFT, 0);
    gfx_text(FONT_REG, 23, sub, A.x + 10, A.y + 62, th->muted, AL_LEFT, 0);

    // barra de ferramentas
    int bx = A.x + 8, by = A.y + LIB_HEAD, w;
    bool tb = G.lib_zone >= 1;
    chip(bx, by, "Pesquisar", letter_name(G.lib_letter), IC_SEARCH, tb && G.lib_tool == 0, &w); bx += w + 14;
    chip(bx, by, "Filtro", LIB_FILTER_NAMES[G.lib_filter], IC_FILTER, tb && G.lib_tool == 1, &w); bx += w + 14;
    chip(bx, by, "Ordem", sort_name(), IC_SORT, tb && G.lib_tool == 2, &w); bx += w + 14;
    chip(bx, by, G.lib_mode ? "Lista" : "Grade", NULL, G.lib_mode ? IC_LIST : IC_GRID, tb && G.lib_tool == 3, &w);

    int top = A.y + LIB_TOP, gw = lib_gw();
    lib_preview(A.x + A.w - PREV_W, top, PREV_W, A.h - LIB_TOP);

    if (g_nview == 0) {
        const char* msg = G.count == 0 ? (G.jb_ok ? "Nenhum app encontrado em /user/app" : "GoldHEN n\xC3\xA3o encontrado: sem acesso \xC3\xA0 lista de apps")
                                        : "Nada encontrado com esse filtro ou pesquisa.";
        gfx_text_wrap(FONT_REG, 28, msg, A.x + 20, top + 120, gw - 40, 38, th->muted, 3);
    } else if (G.lib_mode == 0) {
        int cols = lib_cols(), t = lib_tile(), row_h = t + LIB_NAME + LIB_GAP;
        int vis = (A.h - LIB_TOP) / row_h; if (vis < 1) vis = 1;
        static int top_row;
        int sel_row = G.lib_sel / cols;
        if (sel_row < top_row) top_row = sel_row;
        if (sel_row >= top_row + vis) top_row = sel_row - vis + 1;
        G.lib_scroll = approach(G.lib_scroll, (float)top_row, 12);
        int first = (int)G.lib_scroll, bottom = A.y + A.h;
        for (int r = first; r <= first + vis + 1; r++)
            for (int c = 0; c < cols; c++) {
                int v = r * cols + c;
                if (v >= g_nview) break;
                int i = g_view[v];
                int x = A.x + lib_left() + c * (t + LIB_GAP), y = top + 10 + (int)((r - G.lib_scroll) * row_h);
                if (y < top || y + t + LIB_NAME > bottom) continue;   // sem recorte do SDL
                bool sel = v == G.lib_sel && G.lib_zone == 0;
                G.k[v & 63] = approach(G.k[v & 63], sel ? 1.f : 0.f, 16);
                int g = (int)(G.k[v & 63] * 8);
                if (sel || G.k[v & 63] > 0.05f) {
                    gfx_glow(x + t / 2, y + t / 2 + 10, t, with_a(th->accent, (int)(80 * G.k[v & 63])));
                    gfx_rrect_line(x - g - 6, y - g - 6, t + g * 2 + 12, t + g * 2 + 12, th->tile_radius + 6, 3, with_a(th->accent, (int)(255 * G.k[v & 63])));
                }
                draw_app_icon(i, x - g, y - g, t + g * 2, th->tile_radius, 255);
                if (fav_has(G.apps[i].title_id)) draw_star(x - g + t + g * 2 - 22, y - g + 22, 12, rgba(255, 214, 102, 255));
                gfx_text(sel ? FONT_BOLD : FONT_REG, 20, G.apps[i].title, x + t / 2, y + t + g + 10,
                         sel ? th->text : th->muted, AL_CENTER, t + 10);
            }
    } else {
        int vis = (A.h - LIB_TOP) / LIST_H; if (vis < 1) vis = 1;
        static int top_row;
        if (G.lib_sel < top_row) top_row = G.lib_sel;
        if (G.lib_sel >= top_row + vis) top_row = G.lib_sel - vis + 1;
        G.lib_scroll = approach(G.lib_scroll, (float)top_row, 12);
        for (int v = (int)G.lib_scroll; v < g_nview && v <= (int)G.lib_scroll + vis; v++) {
            int y = top + (int)((v - G.lib_scroll) * LIST_H);
            if (y < top - 2 || y + LIST_H > A.y + A.h + 4) continue;
            int i = g_view[v];
            AppEntry* a = &G.apps[i];
            bool f = v == G.lib_sel && G.lib_zone == 0;
            int x = A.x, h = LIST_H - 12;
            gfx_rrect(x, y, gw, h, 16, f ? th->sel : th->panel);
            if (f) gfx_rrect_line(x, y, gw, h, 16, 2, th->accent);
            draw_app_icon(i, x + 12, y + 10, h - 20, 10, 255);
            int tx = x + h + 10;
            gfx_text(FONT_BOLD, 25, a->title, tx, y + 14, th->text, AL_LEFT, gw - (tx - x) - 220);
            char s2[120];
            snprintf(s2, sizeof(s2), "%s%s%s%s%s", a->title_id, strcmp(a->version, "?") && a->version[0] ? "  \xC2\xB7  v" : "", strcmp(a->version, "?") ? a->version : "",
                     a->has_patch ? "  \xC2\xB7  atualizado" : "", a->dlc_count ? "  \xC2\xB7  DLC" : "");
            gfx_text(FONT_REG, 19, s2, tx + 2, y + 50, th->muted, AL_LEFT, gw - (tx - x) - 220);
            if (fav_has(a->title_id)) draw_star(x + gw - 40, y + h / 2, 14, rgba(255, 214, 102, 255));
            const char* tag = app_is_game(a) ? "Jogo" : "Homebrew";
            int tw = gfx_text_w(FONT_BOLD, 17, tag) + 26;
            gfx_rrect(x + gw - 76 - tw, y + h / 2 - 15, tw, 30, 15, with_a(th->accent, 50));
            gfx_text(FONT_BOLD, 17, tag, x + gw - 76 - tw / 2, y + h / 2 - 10, th->text, AL_CENTER, 0);
        }
    }

    // letras da pesquisa (por cima, como uma folha)
    if (G.lib_zone == 2) {
        int pw = 7 * 92 + 40, ph = 4 * 72 + 110, px = A.x + 8, py = A.y + LIB_HEAD + LIB_BAR + 4;
        gfx_rrect(px, py, pw, ph, 22, rgba(14, 18, 30, 245));
        gfx_rrect_line(px, py, pw, ph, 22, 1, th->line);
        gfx_text(FONT_BOLD, 24, "Pesquisar pela primeira letra", px + 24, py + 20, th->text, AL_LEFT, 0);
        for (int l = 0; l < 28; l++) {
            int cx2 = px + 20 + (l % 7) * 92, cy2 = py + 66 + (l / 7) * 72;
            bool f = l == G.lib_pick, cur = l == G.lib_letter;
            gfx_rrect(cx2, cy2, 84, 60, 14, f ? th->accent : cur ? with_a(th->accent, 60) : th->panel);
            const char* nm = l == 0 ? "Tudo" : l == 27 ? "0-9" : letter_name(l);
            gfx_text(FONT_BOLD, l == 0 || l == 27 ? 20 : 26, nm, cx2 + 42, cy2 + (l == 0 || l == 27 ? 18 : 14), f ? rgba(255, 255, 255, 255) : th->text, AL_CENTER, 0);
        }
    }
}

// ---------------------------------------------------------------------------
// Configuracoes: layout
// ---------------------------------------------------------------------------

#define TAB_W   230
#define HEAD_H  100
#define DET_W   390

static int cx(void) { return A.x + TAB_W + 30; }
static int cw(void) { return A.w - TAB_W - 30; }
static int grid_w(void) { return cw() - DET_W - 24; }
#define CARD_COLS (SKIN_COUNT < 3 ? SKIN_COUNT : 3)
static int card_w(void) { return (grid_w() - (CARD_COLS - 1) * 16) / CARD_COLS; }
static int thumb_h(void) { return SKIN_COUNT < 3 ? card_w() * 9 / 16 : card_w() / 2; }
static int card_h(void) { return thumb_h() + 58; }
static SDL_Rect card_rect(int i)
{
    SDL_Rect r = { cx() + (i % CARD_COLS) * (card_w() + 16), A.y + HEAD_H + (i / CARD_COLS) * (card_h() + 14), card_w(), card_h() };
    return r;
}
static int det_x(void) { return cx() + grid_w() + 24; }

// linhas do painel de detalhes (y relativo ao topo do painel)
static int det_row_y(int row) { return 302 + row * 50; }
static int det_row_of(int d) { return d < 4 ? d / 2 : d - 2; }

static void det_rect(int d, SDL_Rect* r)
{
    int x = det_x() + 20, w = DET_W - 40, y = A.y + HEAD_H + det_row_y(det_row_of(d));
    if (d < 4) { r->x = x + (d % 2) * (w / 2 + 5); r->w = w / 2 - 5; }
    else { r->x = x; r->w = w; }
    r->y = y; r->h = 44;
}

// ---------------------------------------------------------------------------
// Configuracoes: controle
// ---------------------------------------------------------------------------

static void det_action(int d, int dir)
{
    int id = G.ic_sel;
    static char msg[96];
    switch (d) {
    case D_PREVIEW:
        if (dir == 0) { if (id == G.set.skin) app_toast("Esta j\xC3\xA1 \xC3\xA9 a interface em uso"); else app_start_preview(id); }
        break;
    case D_APPLY:
        if (dir == 0) {
            if (id == G.set.skin) { app_toast("Esta j\xC3\xA1 \xC3\xA9 a interface em uso"); break; }
            app_apply_skin(id);
            snprintf(msg, sizeof(msg), "Interface %s aplicada", SKINS[id]->name);
            app_toast(msg);
        }
        break;
    case D_PREFER:
        if (dir == 0) {
            bool on = G.set.preferred != id;
            G.set.preferred = on ? id : -1;
            settings_save();
            snprintf(msg, sizeof(msg), on ? "%s definida como preferida" : "Preferida removida", SKINS[id]->name);
            app_toast(msg);
        }
        break;
    case D_RESTORE:
        if (dir == 0) {
            if (G.set.previous < 0) { app_toast("Nenhuma interface anterior"); break; }
            int p = G.set.previous;
            app_apply_skin(p);
            snprintf(msg, sizeof(msg), "Interface %s restaurada", SKINS[p]->name);
            app_toast(msg);
        }
        break;
    case D_ACCENT: app_set_option(id, 0, dir ? dir : 1); break;
    case D_MOTION: app_set_option(id, 1, dir ? dir : 1); break;
    case D_SIZE:   app_set_option(id, 2, dir ? dir : 1); break;
    case D_EXTRA:  app_set_option(id, 3, 0); break;
    }
}

static void pulse_card(void) { SDL_Rect r = card_rect(G.ic_sel); fx_pulse(r.x + r.w / 2, r.y + thumb_h() / 2 + 8); }
static void pulse_det(void) { SDL_Rect r; det_rect(G.st_det, &r); fx_pulse(r.x + r.w / 2, r.y + r.h / 2); }

static void settings_input(uint32_t b)
{
    if (b & BTN_CIRCLE) {
        if (G.st_zone == Z_TABS) app_go(PG_HOME);
        else G.st_zone = G.st_zone == Z_DETAIL ? Z_CARDS : Z_TABS;
        return;
    }
    switch (G.st_zone) {
    case Z_TABS:
        if (b & BTN_DOWN && G.st_tab + 1 < TAB_COUNT) G.st_tab++;
        if (b & BTN_UP && G.st_tab > 0) G.st_tab--;
        if (b & (BTN_RIGHT | BTN_CROSS)) {
            if (G.st_tab == TAB_INTERFACE) { G.st_zone = Z_CARDS; pulse_card(); }
            else if (G.st_tab == TAB_LIBRARY) { G.st_zone = Z_LIBROWS; G.st_det = 0; }
        }
        break;
    case Z_CARDS: {
        int old = G.ic_sel;
        if (b & BTN_RIGHT) { if (G.ic_sel % CARD_COLS < CARD_COLS - 1 && G.ic_sel + 1 < SKIN_COUNT) G.ic_sel++; else { G.st_zone = Z_DETAIL; G.st_det = D_PREVIEW; pulse_det(); } }
        if (b & BTN_LEFT) { if (G.ic_sel % CARD_COLS > 0) G.ic_sel--; else G.st_zone = Z_TABS; }
        if (b & BTN_DOWN && G.ic_sel + CARD_COLS < SKIN_COUNT) G.ic_sel += CARD_COLS;
        if (b & BTN_UP && G.ic_sel >= CARD_COLS) G.ic_sel -= CARD_COLS;
        if (b & BTN_CROSS) det_action(D_PREVIEW, 0);   // como no preview: ✕ no cartao = pre-visualizar
        if (old != G.ic_sel) pulse_card();
        break;
    }
    case Z_DETAIL: {
        int d = G.st_det, row = det_row_of(d), old = d;
        if (b & BTN_DOWN) { if (d < 2) d += 2; else if (d < D_COUNT - 1) d = d < 4 ? 4 : d + 1; }
        if (b & BTN_UP) { if (d >= 5) d--; else if (d == 4) d = 2; else if (d >= 2) d -= 2; }
        if (row < 2) {
            if (b & BTN_RIGHT && d % 2 == 0) d++;
            if (b & BTN_LEFT) { if (d % 2 == 1) d--; else { G.st_zone = Z_CARDS; break; } }
        } else {
            if (b & BTN_RIGHT) det_action(d, 1);
            if (b & BTN_LEFT) det_action(d, -1);
        }
        if (b & BTN_CROSS) det_action(d, 0);
        G.st_det = d;
        if (old != d) pulse_det();
        break;
    }
    case Z_LIBROWS:
        if (b & BTN_DOWN && G.st_det < 1) G.st_det++;
        if (b & BTN_UP && G.st_det > 0) G.st_det--;
        if (b & BTN_LEFT && G.st_det == 0) app_cycle_sort(-1);
        else if (b & BTN_LEFT) G.st_zone = Z_TABS;
        if (b & BTN_RIGHT && G.st_det == 0) app_cycle_sort(1);
        if (b & BTN_CROSS) { if (G.st_det == 0) app_cycle_sort(1); else { app_reload(); app_toast("Lista de apps atualizada"); } }
        break;
    }
}

// ---------------------------------------------------------------------------
// Configuracoes: desenho
// ---------------------------------------------------------------------------

static void pill(SDL_Rect r, const char* label, IconId ic, bool focus, bool primary, bool disabled)
{
    const Theme* th = theme();
    SDL_Color bg = primary ? th->accent : th->sel;
    if (disabled) bg = with_a(th->panel, 120);
    gfx_rrect(r.x, r.y, r.w, r.h, r.h / 2, bg);
    if (focus) gfx_rrect_line(r.x - 4, r.y - 4, r.w + 8, r.h + 8, r.h / 2 + 4, 3, rgba(255, 255, 255, 240));
    SDL_Color tc = primary && !disabled ? rgba(10, 12, 20, 255) : with_a(th->text, disabled ? 120 : 255);
    int tw = gfx_text_w(FONT_BOLD, 19, label);
    int x0 = r.x + (r.w - tw - 30) / 2;
    gfx_icon(ic, x0 + 10, r.y + r.h / 2, 20, tc);
    gfx_text(FONT_BOLD, 19, label, x0 + 30, r.y + 10, tc, AL_LEFT, r.w - 40);
}

static void option_row(SDL_Rect r, const char* label, const char* value, bool focus)
{
    const Theme* th = theme();
    if (focus) { gfx_rrect(r.x - 8, r.y - 2, r.w + 16, r.h + 4, 10, th->sel); gfx_rrect_line(r.x - 8, r.y - 2, r.w + 16, r.h + 4, 10, 2, th->accent); }
    gfx_text(FONT_REG, 20, label, r.x + 4, r.y + 10, th->text, AL_LEFT, 0);
    if (value) {
        int vw = gfx_text(FONT_BOLD, 20, value, r.x + r.w - 30, r.y + 10, focus ? th->accent : th->text, AL_RIGHT, 0);
        SDL_Color ac = focus ? th->accent : th->muted;
        int vx = r.x + r.w - 14;
        gfx_tri(vx - 6, r.y + 14, vx - 6, r.y + 32, vx + 4, r.y + 23, ac);
        gfx_tri(vx - 30 - vw - 8, r.y + 14, vx - 30 - vw - 8, r.y + 32, vx - 30 - vw - 18, r.y + 23, ac);
    }
}

static void draw_interface_tab(void)
{
    const Theme* th = theme();
    for (int i = 0; i < SKIN_COUNT; i++) {
        SDL_Rect r = card_rect(i);
        bool f = G.st_zone == Z_CARDS && G.ic_sel == i, chosen = G.ic_sel == i;
        if (f) gfx_glow(r.x + r.w / 2, r.y + r.h / 2, r.w * 3 / 4, with_a(th->accent, 70));
        gfx_rrect(r.x, r.y, r.w, r.h, 14, chosen ? with_a(th->accent, 50) : th->panel);
        gfx_rrect_line(r.x, r.y, r.w, r.h, 14, f ? 3 : 1, f ? rgba(255, 255, 255, 240) : chosen ? th->accent : th->line);
        draw_skin_thumb(i, r.x + 8, r.y + 8, r.w - 16, thumb_h());
        gfx_text(FONT_BOLD, 24, SKINS[i]->name, r.x + 12, r.y + thumb_h() + 16, th->text, AL_LEFT, r.w - 24);
        int bx = r.x + r.w - 12;
        if (G.set.skin == i) {
            int w = gfx_text_w(F_INTER_B, 14, "EM USO") + 18;
            gfx_rrect(bx - w, r.y + thumb_h() + 18, w, 24, 12, rgba(90, 220, 140, 255));
            gfx_text(F_INTER_B, 14, "EM USO", bx - w + 9, r.y + thumb_h() + 21, rgba(8, 30, 14, 255), AL_LEFT, 0);
            bx -= w + 6;
        }
        if (G.set.preferred == i) {
            int w = 26;
            gfx_rrect(bx - w, r.y + thumb_h() + 18, w, 24, 12, rgba(255, 211, 107, 255));
            gfx_icon(IC_STAR, bx - w / 2, r.y + thumb_h() + 30, 16, rgba(60, 40, 0, 255));
        }
    }

    // painel de detalhes
    int id = G.ic_sel, x = det_x(), y = A.y + HEAD_H;
    const Skin* s = SKINS[id];
    SkinOpt* o = &G.set.opt[id];
    gfx_rrect(x, y, DET_W, A.h - HEAD_H, 18, th->panel);
    gfx_rrect_line(x, y, DET_W, A.h - HEAD_H, 18, 1, th->line);
    draw_skin_thumb(id, x + 20, y + 20, DET_W - 40, 150);
    gfx_text(FONT_BOLD, 15, "INTERFACE ORIGINAL", x + 22, y + 184, th->muted, AL_LEFT, 0);
    gfx_text(FONT_BOLD, 30, s->name, x + 20, y + 204, th->text, AL_LEFT, DET_W - 40);
    gfx_text_wrap(FONT_REG, 17, s->description, x + 22, y + 244, DET_W - 44, 22, th->muted, 2);

    bool dz = G.st_zone == Z_DETAIL;
    SDL_Rect r;
    bool applied = G.set.skin == id;
    det_rect(D_PREVIEW, &r); pill(r, "Pr\xC3\xA9via", IC_PLAY, dz && G.st_det == D_PREVIEW, false, applied);
    det_rect(D_APPLY, &r);   pill(r, applied ? "Em uso" : "Aplicar", IC_CHECK, dz && G.st_det == D_APPLY, !applied, applied);
    det_rect(D_PREFER, &r);  pill(r, G.set.preferred == id ? "Preferida" : "Preferir", IC_STAR, dz && G.st_det == D_PREFER, G.set.preferred == id, false);
    char rest[48];
    snprintf(rest, sizeof(rest), "%s", G.set.previous >= 0 ? SKINS[G.set.previous]->name : "Anterior");
    det_rect(D_RESTORE, &r); pill(r, rest, IC_REFRESH, dz && G.st_det == D_RESTORE, false, G.set.previous < 0);

    det_rect(D_ACCENT, &r);
    option_row(r, "Cor de destaque", NULL, dz && G.st_det == D_ACCENT);
    for (int i = 0; i < 4; i++) {
        int sx = r.x + r.w - 26 - (3 - i) * 40, sy = r.y + r.h / 2;
        if (o->accent == i) gfx_circle(sx, sy, 17, rgba(255, 255, 255, 255));
        gfx_circle(sx, sy, 14, hexc(s->accents[i], 255));
    }
    det_rect(D_MOTION, &r); option_row(r, "Movimento", JSL_STATIC_BG ? "Est\xC3\xA1tico" : motion_name(o->motion), dz && G.st_det == D_MOTION);
    static const char* SZ[3] = { "P", "M", "G" };
    det_rect(D_SIZE, &r); option_row(r, "Tamanho das capas", SZ[o->size], dz && G.st_det == D_SIZE);
    det_rect(D_EXTRA, &r); option_row(r, s->extra_label, NULL, dz && G.st_det == D_EXTRA);
    int tx = r.x + r.w - 70, ty = r.y + 8;
    gfx_rrect(tx, ty, 60, 30, 15, o->extra ? th->accent : rgba(255, 255, 255, 50));
    gfx_circle(o->extra ? tx + 45 : tx + 15, ty + 15, 12, rgba(255, 255, 255, 255));
}

static void draw_library_tab(void)
{
    const Theme* th = theme();
    const char* L[2] = { "Ordenar biblioteca", "Atualizar lista de apps" };
    const char* H[2] = { "Como a Biblioteca e a tela inicial organizam os apps", "Procura de novo os jogos e apps instalados" };
    for (int i = 0; i < 2; i++) {
        int x = cx(), y = A.y + HEAD_H + i * 104, w = cw();
        bool f = G.st_zone == Z_LIBROWS && G.st_det == i;
        gfx_rrect(x, y, w, 88, th->radius, f ? th->sel : th->panel);
        if (f) gfx_rrect_line(x, y, w, 88, th->radius, 3, th->accent);
        gfx_text(FONT_BOLD, 28, L[i], x + 30, y + 12, th->text, AL_LEFT, 0);
        gfx_text(FONT_REG, 20, H[i], x + 32, y + 52, th->muted, AL_LEFT, 0);
        SDL_Rect r = { x + 30, y + 22, w - 60, 44 };
        if (i == 0) {
            int vw = gfx_text(FONT_BOLD, 26, sort_name(), r.x + r.w - 30, y + 28, f ? th->accent : th->text, AL_RIGHT, 0);
            SDL_Color ac = f ? th->accent : th->muted;
            int vx = r.x + r.w - 14;
            gfx_tri(vx - 6, y + 32, vx - 6, y + 56, vx + 6, y + 44, ac);
            gfx_tri(vx - 30 - vw - 8, y + 32, vx - 30 - vw - 8, y + 56, vx - 30 - vw - 20, y + 44, ac);
        } else {
            gfx_text(FONT_REG, 24, "\xE2\x9C\x95 Atualizar", r.x + r.w, y + 30, f ? th->accent : th->muted, AL_RIGHT, 0);
        }
    }
}

static void draw_about_tab(void)
{
    const Theme* th = theme();
    int x = cx(), y = A.y + HEAD_H;
    gfx_rrect(x, y, cw(), 300, th->radius, th->panel);
    draw_logo(x + 30, y + 60, 420, 255);
    char l[160];
    snprintf(l, sizeof(l), "Vers\xC3\xA3o %s  \xC2\xB7  %d apps  \xC2\xB7  GoldHEN %s  \xC2\xB7  Interface %s", JSL_VERSION, G.count,
             G.jb_ok ? "ativo" : "n\xC3\xA3o encontrado", SKINS[G.set.skin]->name);
    gfx_text(FONT_REG, 24, l, x + 32, y + 120, th->text, AL_LEFT, cw() - 60);
    gfx_text_wrap(FONT_REG, 20, "Launcher homebrew com as interfaces Vision e Cl\xC3\xA1ssico, sem logotipos ou marcas registradas. "
                  "Configura\xC3\xA7\xC3\xB5" "es salvas em /data/JSLauncher. Fonte DejaVu. PNG lido com stb_image (dom\xC3\xAD" "nio p\xC3\xBA" "blico).",
                  x + 32, y + 170, cw() - 64, 28, th->muted, 4);
}

static void draw_settings(void)
{
    const Theme* th = theme();
    gfx_text(FONT_BOLD, 44, "Configura\xC3\xA7\xC3\xB5" "es", A.x + 20, A.y + 6, th->text, AL_LEFT, 0);
    char sub[160];
    if (G.st_tab == TAB_INTERFACE)
        snprintf(sub, sizeof(sub), "Em uso: %s  \xC2\xB7  Preferida: %s  \xC2\xB7  \xE2\x9C\x95 no cart\xC3\xA3o pr\xC3\xA9-visualiza", SKINS[G.set.skin]->name,
                 G.set.preferred >= 0 ? SKINS[G.set.preferred]->name : "\xE2\x80\x94");
    else snprintf(sub, sizeof(sub), "Biblioteca e informa\xC3\xA7\xC3\xB5" "es do launcher  \xC2\xB7  \xE2\x97\x8B Voltar");
    gfx_text(FONT_REG, 22, sub, A.x + 22, A.y + 62, th->muted, AL_LEFT, A.w - 40);

    static const char* TN[TAB_COUNT] = { "Interface", "Biblioteca", "Sobre" };
    static const IconId TI[TAB_COUNT] = { IC_PALETTE, IC_GRID, IC_INFO };
    for (int i = 0; i < TAB_COUNT; i++) {
        int x = A.x, y = A.y + HEAD_H + i * 70;
        bool on = G.st_tab == i, f = G.st_zone == Z_TABS && on;
        gfx_rrect(x, y, TAB_W, 58, th->radius > 20 ? 20 : th->radius, on ? th->sel : th->panel);
        if (f) gfx_rrect_line(x - 4, y - 4, TAB_W + 8, 66, 22, 3, rgba(255, 255, 255, 240));
        if (on) gfx_rect(x, y + 12, 4, 34, th->accent);
        gfx_icon(TI[i], x + 34, y + 29, 26, on ? th->accent : th->muted);
        gfx_text(FONT_BOLD, 22, TN[i], x + 62, y + 15, on ? th->text : th->muted, AL_LEFT, 0);
    }
    if (G.st_tab == TAB_INTERFACE) draw_interface_tab();
    else if (G.st_tab == TAB_LIBRARY) draw_library_tab();
    else draw_about_tab();
}


// ---------------------------------------------------------------------------
// Gerenciadores: PKG, DLC, Updates e Storage (dados reais do console)
// ---------------------------------------------------------------------------

#define ROW_H 112

static int app_by_id(const char* id)
{
    for (int i = 0; i < G.count; i++) if (!strcmp(G.apps[i].title_id, id)) return i;
    return -1;
}

static int list_count(Page p)
{
    if (p == PG_PKG) return g_pkg_count;
    if (p == PG_DLC) return g_dlc_count;
    if (p == PG_UPDATES) return G.count;
    if (p == PG_STORAGE) return g_drive_count;
    return 0;
}

static void list_input(uint32_t b)
{
    Page p = G.page;
    int n = list_count(p), *sel = &G.list_sel[p], old = *sel;
    if (b & BTN_DOWN && *sel + 1 < n) (*sel)++;
    if (b & BTN_UP && *sel > 0) (*sel)--;
    if (b & BTN_CIRCLE) { app_go(PG_HOME); return; }
    if (b & BTN_CROSS && n) {
        static char msg[200];
        if (p == PG_PKG) {
            PkgFile* k = &g_pkgs[*sel];
            snprintf(msg, sizeof(msg), "%s: instale pelo Package Installer do GoldHEN (%s)", k->kind, k->path);
            app_toast(msg);
        } else if (p == PG_DLC) {
            int a = app_by_id(g_dlcs[*sel].title_id);
            if (a >= 0) app_launch(a);
        } else if (p == PG_UPDATES) {
            app_launch(*sel);
        }
    }
    if (old != *sel) fx_pulse(A.x + 60, A.y + 130 + (int)((*sel - G.list_scroll[p]) * ROW_H) + ROW_H / 2);
}

static void draw_row(int y, bool f, int app_idx, IconId ic, const char* title, const char* sub, const char* badge, SDL_Color bc)
{
    const Theme* th = theme();
    int x = A.x + 10, w = A.w - 20, h = ROW_H - 12;
    gfx_rrect(x, y, w, h, th->radius > 18 ? 18 : th->radius, f ? th->sel : th->panel);
    if (f) gfx_rrect_line(x, y, w, h, th->radius > 18 ? 18 : th->radius, 3, th->accent);
    if (app_idx >= 0) draw_app_icon(app_idx, x + 14, y + 10, h - 20, 10, 255);
    else { gfx_rrect(x + 14, y + 10, h - 20, h - 20, 12, with_a(th->accent, 50)); gfx_icon(ic, x + 14 + (h - 20) / 2, y + h / 2, (h - 20) / 2, th->accent); }
    int tx = x + h + 16, bw = 0;
    if (badge && badge[0]) {
        bw = gfx_text_w(FONT_BOLD, 18, badge) + 28;
        gfx_rrect(x + w - bw - 20, y + h / 2 - 16, bw, 32, 16, bc);
        gfx_text(FONT_BOLD, 18, badge, x + w - bw - 6, y + h / 2 - 11, rgba(10, 14, 24, 255), AL_LEFT, 0);
    }
    gfx_text(FONT_BOLD, 26, title, tx, y + 12, th->text, AL_LEFT, w - (tx - x) - bw - 40);
    gfx_text(FONT_REG, 19, sub, tx + 2, y + 50, th->muted, AL_LEFT, w - (tx - x) - bw - 40);
}

static void draw_manager(void)
{
    const Theme* th = theme();
    Page p = G.page;
    int n = list_count(p);
    char head[200];
    if (p == PG_PKG) snprintf(head, sizeof(head), "%d %s  \xC2\xB7  /data/pkg, /data/packages e USB (raiz ou pasta pkg)", n, n == 1 ? "pacote encontrado" : "pacotes encontrados");
    else if (p == PG_DLC) snprintf(head, sizeof(head), "%d %s em /user/addcont", n, n == 1 ? "conte\xC3\xBA" "do adicional" : "conte\xC3\xBA" "dos adicionais");
    else if (p == PG_UPDATES) {
        int pt = 0;
        for (int i = 0; i < G.count; i++) pt += G.apps[i].has_patch;
        snprintf(head, sizeof(head), "%d apps  \xC2\xB7  %d com atualiza\xC3\xA7\xC3\xA3o instalada", G.count, pt);
    } else snprintf(head, sizeof(head), "%d %s  \xC2\xB7  lido direto do sistema de arquivos", n, n == 1 ? "unidade" : "unidades");
    gfx_text(FONT_BOLD, 44, PAGE_NAMES[p], A.x + 20, A.y + 6, th->text, AL_LEFT, 0);
    gfx_text(FONT_REG, 22, head, A.x + 22, A.y + 64, th->muted, AL_LEFT, A.w - 360);
    gfx_text(FONT_REG, 22, "\xE2\x96\xB3 Procurar de novo    \xE2\x97\x8B Voltar", A.x + A.w - 20, A.y + 66, th->muted, AL_RIGHT, 0);

    if (n == 0) {
        const char* msg = p == PG_PKG ? "Nenhum PKG encontrado. Coloque arquivos .pkg em /data/pkg ou na raiz do pendrive e pressione \xE2\x96\xB3."
                        : p == PG_DLC ? "Nenhum conte\xC3\xBA" "do adicional instalado."
                        : p == PG_STORAGE ? "N\xC3\xA3o foi poss\xC3\xADvel ler o armazenamento."
                        : "Nenhum app instalado.";
        gfx_text_wrap(FONT_REG, 28, msg, A.x + 40, A.y + A.h / 2 - 40, A.w - 80, 38, th->muted, 3);
        return;
    }
    int vis = (A.h - 130) / ROW_H;
    if (vis < 1) vis = 1;
    static int top[PG_COUNT];
    int sel = G.list_sel[p];
    if (sel < top[p]) top[p] = sel;
    if (sel >= top[p] + vis) top[p] = sel - vis + 1;
    G.list_scroll[p] = approach(G.list_scroll[p], (float)top[p], 12);
    for (int i = (int)G.list_scroll[p]; i < n && i <= (int)G.list_scroll[p] + vis; i++) {
        int y = A.y + 130 + (int)((i - G.list_scroll[p]) * ROW_H);
        if (y < A.y + 124 || y + ROW_H > A.y + 130 + vis * ROW_H) continue;   // sem recorte do SDL
        bool f = i == sel;
        char sub[200];
        if (p == PG_PKG) {
            PkgFile* k = &g_pkgs[i];
            snprintf(sub, sizeof(sub), "%s%s%s  \xC2\xB7  %s  \xC2\xB7  %s", k->kind, k->version[0] ? "  \xC2\xB7  v" : "", k->version, fmt_size(k->size), k->file);
            draw_row(y, f, k->installed ? app_by_id(k->title_id) : -1, IC_BOX, k->title, sub,
                     k->installed ? "Instalado" : "N\xC3\xA3o instalado", k->installed ? rgba(90, 220, 140, 255) : rgba(255, 196, 90, 255));
        } else if (p == PG_DLC) {
            DlcItem* d = &g_dlcs[i];
            int a = app_by_id(d->title_id);
            snprintf(sub, sizeof(sub), "%s  \xC2\xB7  %s  \xC2\xB7  %s", a >= 0 ? G.apps[a].title : d->title_id, d->title_id, d->label);
            draw_row(y, f, a, IC_PUZZLE, d->name, sub, "Instalado", rgba(90, 220, 140, 255));
        } else if (p == PG_STORAGE) {
            Drive* d = &g_drives[i];
            if (d->ok) {
                long long used = d->total - d->free;
                int pct = d->total > 0 ? (int)(used * 100 / d->total) : 0;
                char fr[32]; snprintf(fr, sizeof(fr), "%s", fmt_size(d->free));
                snprintf(sub, sizeof(sub), "%s  \xC2\xB7  %s livres de %s  \xC2\xB7  %d%% em uso", d->path, fr, fmt_size(d->total), pct);
                draw_row(y, f, -1, IC_DRIVE, d->name, sub, pct > 90 ? "Quase cheio" : "OK", pct > 90 ? rgba(255, 150, 110, 255) : rgba(90, 220, 140, 255));
                // barra de uso
                int bx2 = A.x + 10 + ROW_H - 12 + 18, bw2 = A.w - 20 - (ROW_H - 12) - 220;
                gfx_rrect(bx2, y + ROW_H - 30, bw2, 8, 4, rgba(255, 255, 255, 30));
                gfx_rrect(bx2, y + ROW_H - 30, bw2 * pct / 100 + 1, 8, 4, pct > 90 ? rgba(255, 150, 110, 255) : theme()->accent);
            } else {
                snprintf(sub, sizeof(sub), "%s  \xC2\xB7  o sistema n\xC3\xA3o informou o espa\xC3\xA7o desta unidade", d->path);
                draw_row(y, f, -1, IC_DRIVE, d->name, sub, "Indispon\xC3\xADvel", rgba(170, 180, 210, 255));
            }
        } else {
            AppEntry* a = &G.apps[i];
            snprintf(sub, sizeof(sub), "%s  \xC2\xB7  vers\xC3\xA3o instalada %s%s", a->title_id, strcmp(a->version, "?") ? a->version : "desconhecida",
                     a->dlc_count ? "  \xC2\xB7  com DLC" : "");
            draw_row(y, f, i, IC_REFRESH, a->title, sub, a->has_patch ? "Atualizado" : "Vers\xC3\xA3o base",
                     a->has_patch ? rgba(90, 220, 140, 255) : rgba(170, 180, 210, 255));
        }
    }
}

// ---------------------------------------------------------------------------

static void set_area(void) { A = G.area.w ? G.area : skin()->page_area; }

bool pages_input(uint32_t b)
{
    set_area();
    if (G.page == PG_LIBRARY) { lib_input(b); return true; }
    if (G.page == PG_SETTINGS) { settings_input(b); return true; }
    if (G.page != PG_HOME) { list_input(b); return true; }
    return false;
}

void page_draw(void)
{
    set_area();
    A.y += G.page_dy;
    // fonte pixelada fica larga demais para as paginas: usa a Inter (titulos continuam no estilo)
    bool pixel = skin()->font_reg == F_PIXEL;
    if (pixel) gfx_set_fonts(F_INTER, F_INTER_B);
    if (G.page == PG_LIBRARY) draw_library();
    else if (G.page == PG_SETTINGS) draw_settings();
    else if (G.page != PG_HOME) draw_manager();
    if (pixel) gfx_set_fonts(skin()->font_reg, skin()->font_bold);
}
