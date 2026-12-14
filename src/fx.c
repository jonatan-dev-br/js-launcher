#include "fx.h"
#include "gfx.h"

#include "mathx.h"

extern void (*g_trace_fn)(const char*);
#define FXTRACE(s) do { if (g_trace_fn) g_trace_fn(s); } while (0)
#include <stdlib.h>

#define MAXP 140

typedef struct { float x, y, vx, vy, r, a, ph, d; } P;

static FxMode    g_mode;
static SDL_Color g_acc;
static P         g_p[MAXP];
static int       g_n;
static P         g_s[MAXP];   // segundo grupo (faiscas/poeira)
static int       g_ns;
static float     g_t;
static int       g_extra = 1;

void fx_set_extra(int on) { g_extra = on; }

typedef struct { float x, y, t; float ang[16]; float spd[16]; } Pulse;
static Pulse g_pulse[6];
static int   g_np;

static float rnd(float a, float b) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
static float Math_rand_bool(void) { return rand() % 3 == 0 ? 1.f : 0.f; }

void fx_init(FxMode mode, SDL_Color accent)
{
    g_mode = mode; g_acc = accent; g_t = 0; g_np = 0;
    srand(12345);
    switch (mode) {
    case FX_ORBS:
        g_n = 5;
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), rnd(-14, 14), rnd(-10, 10), rnd(240, 340), rnd(22, 38), rnd(0, 6), 0 };
        g_ns = 60;
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), 0, rnd(-18, -6), rnd(1.5f, 3), rnd(60, 150), rnd(0, 6), rnd(0.3f, 1) };
        break;
    case FX_WAVES:
        g_n = 0;
        g_ns = 80;
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ rnd(0, SCREEN_W), rnd(-130, 130), rnd(20, 60), 0, rnd(1.2f, 2.6f), 0, rnd(0, 6), 0 };
        break;
    case FX_BOKEH:
        g_n = 22;
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), 0, rnd(-36, -10), rnd(26, 110), 0, rnd(0, 6), rnd(0.3f, 1) };
        g_ns = 60;
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), 0, rnd(-90, -30), 2, 0, rnd(0, 6), 0 };
        break;
    case FX_CALM:
        g_n = 3;
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), rnd(-10, 10), rnd(-8, 8), rnd(300, 420), rnd(14, 24), 0, 0 };
        g_ns = 50;
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), 0, rnd(-16, -5), rnd(1.5f, 3), rnd(60, 140), rnd(0, 6), rnd(0.3f, 1) };
        break;
    case FX_POLY:
        g_n = 12;   // poliedros: x,y posicao | vx,vy | r tamanho | a,ph rotacoes | d profundidade
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), rnd(-16, 16), rnd(-12, 12), rnd(60, 170), rnd(0, 6), rnd(0, 6), rnd(0.3f, 1) };
        g_ns = 0;
        break;
    case FX_STARS:
        g_n = 140;  // estrelas em 3D: x,y em -1..1, d = profundidade
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(-1, 1), rnd(-1, 1), 0, 0, 0, 0, 0, rnd(0.02f, 1) };
        g_ns = 9;   // torres de luz
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ -1 + i * 0.25f + rnd(0, 0.1f), 0, 0, 0, rnd(0.4f, 1), 0, 0, rnd(0.3f, 1) };
        break;
    case FX_SQUARES:
        g_n = 30;
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), rnd(-0.08f, 0.08f), rnd(-30, -8), rnd(30, 150), rnd(-0.3f, 0.3f), Math_rand_bool(), rnd(0.3f, 1) };
        g_ns = 0;
        break;
    case FX_FLOW:
        g_n = MAXP;
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, SCREEN_W), rnd(SCREEN_H * 0.25f, SCREEN_H), 0, 0, 0, rnd(0, 1), 0, 0 };
        g_ns = 0;
        break;
    case FX_GRID:
        g_n = 90;   // faiscas em orbita do orbe
        for (int i = 0; i < g_n; i++)
            g_p[i] = (P){ rnd(0, 6.283f), rnd(-1, 1), rnd(0.2f, 0.9f), 0, rnd(170, 330), rnd(0, 1), 0, 0 };
        g_ns = 50;  // tracos subindo
        for (int i = 0; i < g_ns; i++)
            g_s[i] = (P){ rnd(0, SCREEN_W), rnd(0, SCREEN_H), 0, rnd(-140, -40), rnd(10, 40), 0, 0, 0 };
        break;
    }
}

int fx_layer_every(void) { return g_mode == FX_ORBS || g_mode == FX_CALM ? 6 : g_mode == FX_BOKEH ? 4 : g_mode == FX_SQUARES ? 3 : g_mode == FX_WAVES || g_mode == FX_GRID ? 2 : 30; }

void fx_pulse(int x, int y)
{
    if (g_np == 6) {
        for (int i = 1; i < 6; i++) g_pulse[i - 1] = g_pulse[i];
        g_np = 5;
    }
    Pulse* p = &g_pulse[g_np++];
    p->x = (float)x; p->y = (float)y; p->t = 0;
    for (int i = 0; i < 16; i++) { p->ang[i] = rnd(0, 6.283f); p->spd[i] = rnd(140, 360); }
}

void fx_update(float dt, int level)
{
    if (level <= 0) dt = 0;
    float sp = level == 1 ? 0.5f : level == 3 ? 1.6f : 1.f;
    float d = dt * sp;
    g_t += d;
    for (int i = 0; i < g_np; i++) g_pulse[i].t += dt;
    while (g_np > 0 && g_pulse[0].t > 0.7f) {
        for (int i = 1; i < g_np; i++) g_pulse[i - 1] = g_pulse[i];
        g_np--;
    }
    switch (g_mode) {
    case FX_ORBS:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->x += p->vx * d; p->y += p->vy * d;
            if (p->x < -300 || p->x > SCREEN_W + 300) p->vx = -p->vx;
            if (p->y < -300 || p->y > SCREEN_H + 300) p->vy = -p->vy;
        }
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            p->y += p->vy * d;
            if (p->y < -10) { p->y = SCREEN_H + 10; p->x = rnd(0, SCREEN_W); }
        }
        break;
    case FX_WAVES:
        for (int i = 0; i < g_ns; i++) {
            g_s[i].x += g_s[i].vx * d;
            if (g_s[i].x > SCREEN_W + 10) g_s[i].x = -10;
        }
        break;
    case FX_BOKEH:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->y += p->vy * d;
            if (p->y < -p->r) { p->y = SCREEN_H + p->r; p->x = rnd(0, SCREEN_W); }
        }
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            p->y += p->vy * d;
            if (p->y < -5) { p->y = SCREEN_H + 5; p->x = rnd(0, SCREEN_W); }
        }
        break;
    case FX_CALM:
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            p->y += p->vy * d;
            if (p->y < -10) { p->y = SCREEN_H + 10; p->x = rnd(0, SCREEN_W); }
        }
        break;
    case FX_POLY:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->x += p->vx * d; p->y += p->vy * d;
            p->a += 0.35f * d * (i % 2 ? 1 : -1); p->ph += 0.42f * d;
            if (p->x < -220) p->x = SCREEN_W + 220;
            if (p->x > SCREEN_W + 220) p->x = -220;
            if (p->y < -220) p->y = SCREEN_H + 220;
            if (p->y > SCREEN_H + 220) p->y = -220;
        }
        break;
    case FX_STARS:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->d -= 0.075f * d;
            if (p->d <= 0.02f) { p->d = 1; p->x = rnd(-1, 1); p->y = rnd(-1, 1); }
        }
        for (int i = 0; i < g_ns; i++) {
            g_s[i].d -= 0.018f * d;
            if (g_s[i].d < 0.15f) g_s[i].d = 1;
        }
        break;
    case FX_SQUARES:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->y += p->vy * d; p->a += p->vx * d;
            if (p->y < -p->r) { p->y = SCREEN_H + p->r; p->x = rnd(0, SCREEN_W); }
        }
        break;
    case FX_FLOW:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            float ang = jsin(p->x * 0.0021f + g_t * 0.15f) * 1.3f + jcos(p->y * 0.0033f - g_t * 0.1f) * 1.1f;
            p->vx = jcos(ang) * 70 + 30; p->vy = jsin(ang) * 50;
            p->x += p->vx * d; p->y += p->vy * d;
            p->a += d * 0.12f;
            if (p->a > 1 || p->x > SCREEN_W + 10 || p->y < 0 || p->y > SCREEN_H) {
                p->x = rnd(-50, SCREEN_W * 0.6f); p->y = rnd(SCREEN_H * 0.25f, SCREEN_H); p->a = 0;
            }
        }
        break;
    case FX_GRID:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            p->x += p->vx * d;
            p->a += d * 0.25f;
            if (p->a > 1) { p->a = 0; p->r = rnd(170, 330); }
        }
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            p->y += p->vy * d;
            if (p->y < -p->r) { p->y = SCREEN_H + p->r; p->x = rnd(0, SCREEN_W); }
        }
        break;
    }
}

static float wave_y(int i, float x)
{
    float base = 560 + i * 26, amp = 70 + i * 22;
    float f1 = 0.0011f + i * 0.00017f, f2 = 0.0027f - i * 0.0002f, s = 0.22f + i * 0.07f;
    return base + jsin(x * f1 + g_t * s) * amp + jsin(x * f2 - g_t * s * 1.6f) * amp * 0.35f;
}

static float level_k(int level) { return level <= 0 ? 0.6f : level == 1 ? 0.75f : level == 3 ? 1.25f : 1.f; }

void fx_draw_slow(int level)
{
    float k = level_k(level);
    SDL_Color a = g_acc;
    switch (g_mode) {
    case FX_ORBS:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            SDL_Color c = i % 2 ? a : rgba(255, 170, 110, 255);
            gfx_glow((int)p->x, (int)p->y, (int)p->r, with_a(c, (int)(p->a * k)));
        }
        break;
    case FX_WAVES:
        for (int i = 4; i >= 0; i--) {
            int band = i < 2 ? 1 : 10 + i * 6;
            int alpha = i < 2 ? (int)(150 * k) : (int)(9 * k);
            int prevx = -20, prevy = (int)wave_y(i, -20);
            for (int x = 4; x <= SCREEN_W + 24; x += 24) {
                int y = (int)wave_y(i, (float)x);
                if (band == 1) gfx_line(prevx, prevy, x, y, 2 - i, rgba(255, 255, 255, alpha));
                else
                    for (int o = -band; o <= band; o += 4)
                        gfx_line(prevx, prevy + o, x, y + o, 1, rgba(255, 255, 255, alpha));
                prevx = x; prevy = y;
            }
        }
        {
            float gx = jfmod(g_t * 260.f, SCREEN_W + 600.f) - 300.f;
            gfx_glow((int)gx, (int)wave_y(0, gx), 220, rgba(255, 255, 255, (int)(60 * k)));
        }
        break;
    case FX_BOKEH:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            int x = (int)(p->x + jsin(g_t * 0.4f + p->ph) * 30);
            gfx_glow(x, (int)p->y, (int)p->r, with_a(a, (int)((22 + 30 * p->d) * k)));
        }
        break;
    case FX_CALM:
        for (int i = 0; i < g_n; i++)
            gfx_glow((int)g_p[i].x, (int)g_p[i].y, (int)g_p[i].r, with_a(a, (int)(g_p[i].a * k)));
        break;
    case FX_SQUARES: {
        // faixa de luz diagonal que atravessa a tela
        float q = jfmod(g_t * 0.12f, 1.6f) - 0.3f;
        gfx_glow((int)(SCREEN_W * q), SCREEN_H / 2, 520, with_a(a, (int)(26 * k)));
        break;
    }
    case FX_POLY: case FX_STARS: case FX_FLOW:
        break;
    case FX_GRID: {
        if (!g_extra) { gfx_glow(SCREEN_W - 210, 90, 320, with_a(a, (int)(60 * k))); break; }
        int hor = 640, vx = SCREEN_W / 2 + 120;
        for (int i = -18; i <= 18; i++) {
            int al = (int)((50 + 40 * k) * (1.f - abs(i) / 20.f));
            gfx_line(vx + i * 22, hor, vx + i * 300, SCREEN_H + 40, 1, with_a(a, al));
        }
        float off = jfmod(g_t * 0.6f, 1.f);
        for (int j = 0; j < 14; j++) {
            float z = (j + off) / 14.f;
            int y = hor + (int)((SCREEN_H + 40 - hor) * z * z);
            gfx_line(0, y, SCREEN_W, y, 1, with_a(a, (int)((20 + 110 * z) * k)));
        }
        for (int i = 0; i < 4; i++) gfx_line(0, hor - 2 + i, SCREEN_W, hor - 2 + i, 1, with_a(a, (int)(30 * k)));
        float pulse = 0.5f + 0.5f * jsin(g_t * 2.2f);
        gfx_glow(SCREEN_W - 210, 90, (int)(300 + 40 * pulse), with_a(a, (int)(60 * k)));
        break;
    }
    }
}

void fx_draw_fast(int level)
{
    float k = level_k(level);
    SDL_Color a = g_acc;
    switch (g_mode) {
    case FX_ORBS:
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            float s1 = jsin(g_t * 2 + p->ph), s2 = jsin(g_t * 0.6f + p->ph);
            int al = (int)(p->a * (0.5f + 0.5f * s1) * k);
            gfx_circle((int)(p->x + s2 * 14), (int)p->y, (int)p->r, rgba(255, 240, 220, al < 0 ? 0 : al > 255 ? 255 : al));
        }
        break;
    case FX_WAVES:
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            int al = (int)((60 + 140 * jfabs(jsin(g_t * 1.5f + p->ph))) * k);
            gfx_circle((int)p->x, (int)(wave_y(2, p->x) + p->y), (int)p->r, rgba(255, 255, 255, al > 255 ? 255 : al));
        }
        break;
    case FX_CALM:
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            int al = (int)(p->a * (0.5f + 0.5f * jsin(g_t * 2 + p->ph)) * k);
            gfx_circle((int)(p->x + jsin(g_t * 0.6f + p->ph) * 12), (int)p->y, (int)p->r, with_a(a, al > 255 ? 255 : al));
        }
        break;
    case FX_POLY: {
        static const float V[3][8][3] = {
            { {-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1} },
            { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} },
            { {0,-1.2f,0},{-1,0.8f,-1},{1,0.8f,-1},{1,0.8f,1},{-1,0.8f,1} },
        };
        static const int E[3][12][2] = {
            { {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7} },
            { {0,2},{0,3},{0,4},{0,5},{1,2},{1,3},{1,4},{1,5},{2,4},{4,3},{3,5},{5,2} },
            { {0,1},{0,2},{0,3},{0,4},{1,2},{2,3},{3,4},{4,1},{0,1},{0,1},{0,1},{0,1} },
        };
        static const int NV[3] = { 8, 6, 5 };
        SDL_Color c = rgba(205, 208, 216, 255);
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            int sh = i % 3;
            float sa = jsin(p->a), ca = jcos(p->a), sb = jsin(p->ph), cb = jcos(p->ph);
            int px[8], py[8];
            for (int v = 0; v < NV[sh]; v++) {
                float x = V[sh][v][0], y = V[sh][v][1], z = V[sh][v][2];
                float y1 = y * ca - z * sa, z1 = y * sa + z * ca;
                float x2 = x * cb + z1 * sb, z2 = -x * sb + z1 * cb;
                float pr = 3.f / (3.f + z2);
                px[v] = (int)(p->x + x2 * p->r * pr); py[v] = (int)(p->y + y1 * p->r * pr);
            }
            int al = (int)((24 + 50 * k) * p->d);
            for (int e = 0; e < 12; e++) gfx_line(px[E[sh][e][0]], py[E[sh][e][0]], px[E[sh][e][1]], py[E[sh][e][1]], 2 + (int)(p->d * 2), with_a(c, al));
        }
        break;
    }
    case FX_STARS: {
        if (0)
            for (int i = 0; i < g_ns; i++) {
                P* c = &g_s[i];
                float s = 1.f / c->d;
                int x = SCREEN_W / 2 + (int)(c->x * SCREEN_W * 0.35f * s), w = (int)(26 * s);
                int base = (int)(SCREEN_H * 0.62f), top = base - (int)(c->r * 380 * s);
                int al = (int)((0.16f * (1 - c->d) + 0.04f) * 255 * k);
                for (int b = 0; b < 8; b++)   // coluna com degrade (8 faixas)
                    gfx_rect(x - w / 2, top + (base - top) * b / 8, w, (base - top) / 8 + 1, rgba(120, 180, 255, al * (b + 1) / 8));
            }
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            float s = 1.f / p->d;
            int x = SCREEN_W / 2 + (int)(p->x * SCREEN_W * 0.25f * s), y = SCREEN_H / 2 + (int)(p->y * SCREEN_H * 0.25f * s);
            if (x < 0 || x > SCREEN_W || y < 0 || y > SCREEN_H) continue;
            int r = (int)(0.6f * s); if (r > 4) r = 4; if (r < 1) r = 1;
            gfx_circle(x, y, r, rgba(180, 220, 255, (int)((1 - p->d) * 230 * k > 255 ? 255 : (1 - p->d) * 230 * k)));
        }
        break;
    }
    case FX_SQUARES:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            float h = p->r / 2, ca = jcos(p->a), sa = jsin(p->a);
            int xs[4], ys[4];
            for (int v = 0; v < 4; v++) {
                float dx = (v == 0 || v == 3) ? -h : h, dy = v < 2 ? -h : h;
                xs[v] = (int)(p->x + dx * ca - dy * sa); ys[v] = (int)(p->y + dx * sa + dy * ca);
            }
            int al = (int)((14 + 26 * k) * p->d);
            if (p->ph > 0.5f) { gfx_tri(xs[0], ys[0], xs[1], ys[1], xs[2], ys[2], with_a(a, al / 2)); gfx_tri(xs[0], ys[0], xs[2], ys[2], xs[3], ys[3], with_a(a, al / 2)); }
            for (int v = 0; v < 4; v++) gfx_line(xs[v], ys[v], xs[(v + 1) % 4], ys[(v + 1) % 4], 2, with_a(a, al * 2));
        }
        break;
    case FX_FLOW:
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            int al = (int)(jsin(p->a * 3.14159f) * (70 + 120 * k));
            gfx_line((int)(p->x - p->vx * 0.25f), (int)(p->y - p->vy * 0.25f), (int)p->x, (int)p->y, 2, with_a(a, al > 255 ? 255 : al));
        }
        break;
    case FX_BOKEH:
        if (!g_extra) break;
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            int al = (int)((80 + 150 * jfabs(jsin(g_t * 2 + p->ph))) * k);
            gfx_circle((int)(p->x + jsin(g_t + p->ph) * 12), (int)p->y, 2, rgba(220, 240, 255, al > 255 ? 255 : al));
        }
        break;
    case FX_GRID: {
        int ox = SCREEN_W - 210, oy = 90;
        for (int i = 0; i < g_n; i++) {
            P* p = &g_p[i];
            int x = ox + (int)(jcos(p->x) * p->r), y = oy + (int)(jsin(p->x) * p->r * 0.32f + p->y * 30);
            gfx_circle(x, y, 2, with_a(a, (int)(jsin(p->a * 3.14159f) * 220 * k)));
        }
        for (int i = 0; i < g_ns; i++) {
            P* p = &g_s[i];
            gfx_line((int)p->x, (int)p->y, (int)p->x, (int)(p->y + p->r), 2, with_a(a, (int)(70 * k)));
        }
        break;
    }
    }
}

void fx_draw_pulses(void)
{
    for (int i = 0; i < g_np; i++) {
        Pulse* p = &g_pulse[i];
        float q = p->t / 0.7f;
        if (q >= 1) continue;
        int al = (int)((1 - q) * 200);
        float rad = 40 + q * 240;
        // anel feito de pontos (rapido e sem gerar texturas novas)
        for (int j = 0; j < 40; j++) {
            float an = j * 0.15708f;
            gfx_circle((int)(p->x + jcos(an) * rad), (int)(p->y + jsin(an) * rad), 2, with_a(g_acc, al));
        }
        for (int j = 0; j < 16; j++) {
            float dd = p->spd[j] * p->t;
            gfx_circle((int)(p->x + jcos(p->ang[j]) * dd), (int)(p->y + jsin(p->ang[j]) * dd), 3, with_a(g_acc, al));
        }
    }
}
