// JS LAUNCHER 2.0 - launcher para PS4 (homebrew, OpenOrbis + SDL2)
// Quatro interfaces (Vision, Cross Bar, Home Cards, Blades) sobre o mesmo nucleo.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "jsl.h"

#define FRAME_MS 33   // ~30 quadros por segundo (renderer por software)

static void update_clock(void)
{
    PlatTime t;
    plat_time(&t);
    snprintf(G.clock, sizeof(G.clock), "%02d:%02d", t.hour, t.minute);
    snprintf(G.date, sizeof(G.date), "%02d/%02d/%04d", t.day, t.month, t.year);
}

static void handle(uint32_t b)
{
    // durante a previa, a faixa de baixo tem a palavra final
    if (G.preview >= 0) {
        if (b & BTN_LEFT) G.banner_btn = 0;
        if (b & BTN_RIGHT) G.banner_btn = 1;
        if (b & BTN_CROSS) app_end_preview(G.banner_btn == 0);
        if (b & BTN_CIRCLE) app_end_preview(false);
        return;
    }
    // botoes que valem em qualquer interface
    if (b & BTN_L1) { app_go((Page)((G.page + PG_COUNT - 1) % PG_COUNT)); return; }
    if (b & BTN_R1) { app_go((Page)((G.page + 1) % PG_COUNT)); return; }
    if (b & BTN_OPTIONS) { app_go(G.page == PG_SETTINGS ? PG_HOME : PG_SETTINGS); return; }
    if (b & BTN_TRIANGLE) {
        if (!G.jb_ok) G.jb_ok = plat_jailbreak();
        app_reload();
        app_toast(G.jb_ok ? "Lista de apps atualizada" : "GoldHEN n\xC3\xA3o encontrado");
        return;
    }
    if (G.page != PG_HOME) { pages_input(b); return; }
    skin()->input(b);
}

// ---------------------------------------------------------------------------
// Abertura com diagnostico: tela de progresso + log + modo seguro
// ---------------------------------------------------------------------------

static FILE* g_log;
static SDL_Window* g_win;
static bool  g_fonts_ok;

static void blog(const char* msg)
{
    if (!g_log) {
        char p[256];
        snprintf(p, sizeof(p), "%s/log.txt", plat_data_dir());
        g_log = fopen(p, "w");
    }
    printf("[JS LAUNCHER] %s\n", msg);
    if (g_log) { fprintf(g_log, "%u ms: %s\n", SDL_GetTicks(), msg); fflush(g_log); }
}

// Tela de carregamento com a etapa atual (desenho proprio + entrega para a TV).
static void boot_step(int step, int total, const char* msg)
{
    blog(msg);
    if (!gfx_backbuffer()) return;
    gfx_target(NULL);
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, rgba(8, 10, 20, 255));
    gfx_rect(560, 640, 800, 10, rgba(40, 46, 70, 255));
    gfx_rect(560, 640, 800 * step / total, 10, rgba(90, 150, 255, 255));
    if (g_fonts_ok) {
        gfx_set_fonts(F_DEJAVU, F_DEJAVU_B);
        if (G.logo) draw_logo(960 - 260, 520, 520, 255);
        else gfx_text(F_DEJAVU_B, 60, "JS LAUNCHER", 960, 480, rgba(255, 255, 255, 255), AL_CENTER, 0);
        gfx_text(F_DEJAVU, 26, msg, 960, 680, rgba(200, 210, 235, 255), AL_CENTER, 0);
    }
    gfx_present(g_win);
    plat_hide_splash();
}

// Durante o primeiro desenho: mostra o pedaco atual numa faixa no topo da tela.
static void trace_show(const char* what)
{
    blog(what);
    gfx_rect(0, 0, SCREEN_W, 70, rgba(120, 20, 30, 255));
    gfx_text(F_DEJAVU_B, 30, what, 40, 16, rgba(255, 255, 255, 255), AL_LEFT, 0);
    gfx_present(g_win);
}

static const char* boot_mark_path(void)
{
    static char p[256];
    snprintf(p, sizeof(p), "%s/boot.txt", plat_data_dir());
    return p;
}

// true se a abertura anterior nao chegou ao fim (travou ou fechou no meio)
static bool previous_boot_failed(void)
{
    char buf[16] = { 0 };
    FILE* f = fopen(boot_mark_path(), "r");
    if (!f) return false;
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    (void)n;
    return strncmp(buf, "starting", 8) == 0;
}

static void boot_mark(const char* s)
{
    FILE* f = fopen(boot_mark_path(), "w");
    if (f) { fputs(s, f); fclose(f); }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool plat_ok = plat_init();

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("[JS LAUNCHER] SDL: %s\n", SDL_GetError());
        plat_hide_splash();
        for (;;) SDL_Delay(1000);
    }
    // Do SDL so usamos: janela, superficie da tela e envio para a TV (igual a 1.01).
    g_win = SDL_CreateWindow("JS LAUNCHER", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SCREEN_W, SCREEN_H, 0);
    if (!g_win || !SDL_GetWindowSurface(g_win)) { blog("ERRO: sem janela"); plat_hide_splash(); for (;;) SDL_Delay(1000); }
    const int STEPS = 12;

    bool safe = previous_boot_failed();
    boot_mark("starting");

    // So a DejaVu (testada no console); os outros "slots" de fonte apontam para ela.
    static const char* FONT_FILES[F_COUNT] = {
        "DejaVuSans.ttf", "DejaVuSans-Bold.ttf", "Inter-Regular.ttf", "Inter-SemiBold.ttf", "Inter-Bold.ttf",
        "DejaVuSans.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans.ttf",
    };
    char font_paths[F_COUNT][256];
    const char* fp[F_COUNT];
    for (int i = 0; i < F_COUNT; i++) {
        char rel[96];
        snprintf(rel, sizeof(rel), "assets/fonts/%s", FONT_FILES[i]);
        snprintf(font_paths[i], sizeof(font_paths[i]), "%s", plat_asset(rel));
        fp[i] = font_paths[i];
    }
    if (!gfx_init(fp)) { blog("ERRO: fontes/memoria"); plat_hide_splash(); for (;;) SDL_Delay(1000); }
    g_fonts_ok = true;
    boot_step(1, STEPS, "Iniciando");
    if (safe) blog("modo seguro: a abertura anterior nao terminou");
    {
        SDL_Surface* scr = SDL_GetWindowSurface(g_win);
        char m[96];
        snprintf(m, sizeof(m), "tela %dx%d formato %s", scr->w, scr->h, SDL_GetPixelFormatName(scr->format->format));
        blog(m);
    }

    boot_step(2, STEPS, "Carregando logotipo");
    G.logo = gfx_load_fit_w(plat_asset("assets/images/logo.png"), 420, &G.logo_h);
    G.logo_w = G.logo ? 420 : 0;

    boot_step(3, STEPS, "Preparando camada de fundo");
    SDL_Surface* layer = gfx_img_new(SCREEN_W, SCREEN_H);
    if (!layer) blog("sem camada de fundo (memoria)");

    boot_step(4, STEPS, "Lendo configura\xC3\xA7\xC3\xB5" "es");
    settings_load();
    fav_load();
    G.preview = -1;
    if (safe) G.set.skin = SKIN_VISION;

    boot_step(5, STEPS, "Liberando acesso aos apps (GoldHEN)");
    G.jb_ok = plat_jailbreak();
    blog(G.jb_ok ? "GoldHEN ok" : "GoldHEN ausente");

    boot_step(6, STEPS, "Procurando jogos e apps instalados");
    app_reload();
    {
        char m[64];
        snprintf(m, sizeof(m), "%d apps encontrados", G.count);
        blog(m);
    }

    boot_step(7, STEPS, "Montando a interface");
    G.ic_sel = G.set.skin;
    app_use_skin(G.set.skin);
    if (safe) app_toast("Modo seguro: a \xC3\xBAltima abertura n\xC3\xA3o terminou");
    else if (!plat_ok) app_toast("Controle n\xC3\xA3o encontrado");
    else if (!G.jb_ok) app_toast("GoldHEN n\xC3\xA3o encontrado: ative-o e pressione \xE2\x96\xB3");

    {
        int n = G.count < 8 ? G.count : 8;
        for (int i = 0; i < n; i++) {
            char m[160];
            snprintf(m, sizeof(m), "Carregando \xC3\xAD" "cone %d de %d: %s", i + 1, n, G.apps[recent_index(i)].title);
            boot_step(8, STEPS, m);
            G.now++;
            gfx_target(layer);                      // desenha fora da tela so para carregar
            draw_app_icon(recent_index(i), 0, 0, 190, 24, 255);
            gfx_target(NULL);
        }
    }
    boot_step(9, STEPS, "Rel\xC3\xB3gio do sistema");
    update_clock();

    boot_step(10, STEPS, "Desenhando o fundo");
    gfx_target(layer);
    gfx_tex(G.bg, 0, 0, SCREEN_W, SCREEN_H, 255);
    fx_draw_slow(motion());
    skin()->draw_static();
    gfx_target(NULL);
    G.layer_dirty = false;

    boot_step(11, STEPS, "Desenhando a interface");
    gfx_set_fonts(skin()->font_reg, skin()->font_bold);
    if (layer) gfx_copy_full(layer);
    g_trace_fn = trace_show;
    skin()->draw();
    g_trace_fn = NULL;
    boot_step(12, STEPS, "Abrindo");
    gfx_set_fonts(skin()->font_reg, skin()->font_bold);   // a tela de carregamento usa DejaVu
    blog("desenhando o primeiro quadro");

    uint32_t last = SDL_GetTicks(), frame = 0, clock_at = 0, drawn_at = 0;
    bool splash_hidden = false, dirty = true;
    int last_skin = G.cur;
    Page last_page = G.page;
    for (;;) {
        uint32_t now = SDL_GetTicks();
        G.dt = (now - last) / 1000.f;
        if (G.dt > 0.1f) G.dt = 0.1f;
        last = now;
        G.now = now;
        G.t += G.dt;
        if (now - clock_at > 5000 || !clock_at) { update_clock(); clock_at = now ? now : 1; dirty = true; }

        uint32_t b = plat_buttons(now);
        if (b) { handle(b); dirty = true; anim_kick(260); }
        if (G.preview >= 0) { dirty = true; if (G.now > G.preview_until) app_end_preview(false); }
        if (G.toast[0] && now < G.toast_until + 100) dirty = true;
        if (G.cur != last_skin || G.page != last_page) { G.layer_dirty = true; last_skin = G.cur; last_page = G.page; }
        // como na 1.01: so redesenha quando algo muda (e de vez em quando, por garantia);
        // com movimento ligado, redesenha todo quadro (so as particulas mexem; o fundo e a camada parada)
        if (now - drawn_at > 1000 || motion() > 0 || now < g_anim_until) dirty = true;

        if (dirty || G.layer_dirty) {
            g_media_pending = false;
            gfx_frame();
            if (G.layer_dirty && layer) {
                gfx_target(layer);
                gfx_tex(G.bg, 0, 0, SCREEN_W, SCREEN_H, 255);
                fx_draw_slow(motion());
                skin()->draw_static();
                gfx_target(NULL);
                G.layer_dirty = false;
            }
            if (layer) gfx_copy_full(layer);
            else {
                gfx_tex(G.bg, 0, 0, SCREEN_W, SCREEN_H, 255);
                fx_draw_slow(motion());
                skin()->draw_static();
            }
            skin()->draw();
            draw_banner();
            draw_toast();
            gfx_present(g_win);
            drawn_at = now;

            // protecao: se o console nao der conta da animacao, desliga e avisa
            static uint32_t slow_sum, slow_n;
            if (motion() > 0) {
                slow_sum += SDL_GetTicks() - now;
                if (++slow_n == 60) {
                    char m[96];
                    snprintf(m, sizeof(m), "animacao: %u ms por quadro", slow_sum / 60);
                    blog(m);
                    if (slow_sum / 60 > 70) {
                        g_motion_off = true;
                        app_toast("Anima\xC3\xA7\xC3\xA3o desligada: o console ficou lento");
                        blog("animacao desligada (lento)");
                    }
                    slow_sum = slow_n = 0;
                }
            }
            // icones ainda carregando pedem mais um quadro
            dirty = g_media_pending;
            g_media_pending = false;
            if (!splash_hidden) { blog("primeiro quadro ok"); splash_hidden = true; }
        }
        if (frame == 90) { boot_mark("ok"); blog("abertura concluida"); }
        if (!plat_after_frame(g_win, ++frame)) break;
        uint32_t spent = SDL_GetTicks() - now;
        if (spent < FRAME_MS) SDL_Delay(FRAME_MS - spent);
    }
    return 0;
}
