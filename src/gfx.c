#include "gfx.h"

#include "mathx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// PNG com stb_image: o SDL2_image do toolchain do PS4 vem sem suporte a PNG.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_SIMD
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"
#ifdef __FreeBSD__
#include <proto-include.h>      // FreeType do sistema do PS4 (OpenOrbis)
#else
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

// Alvo do desenho: a tela (backbuffer) ou uma camada. Tudo e desenhado com codigo proprio,
// direto nos pixels: o SDL so entrega a imagem pronta para a TV (como na 1.01).
static SDL_Surface* T;          // alvo atual
static SDL_Surface* g_back;     // backbuffer 1920x1080 ARGB8888
static SDL_Color    g_tint = { 255, 255, 255, 255 };

// Le um PNG/JPG para uma superficie ARGB8888 (ou NULL).
static SDL_Surface* load_surface(const char* path)
{
    int w, h, n;
    unsigned char* px = stbi_load(path, &w, &h, &n, 4);
    if (!px) return NULL;
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s) {
        for (int y = 0; y < h; y++) {
            uint32_t* d = (uint32_t*)((uint8_t*)s->pixels + y * s->pitch);
            const unsigned char* p = px + (size_t)y * w * 4;
            for (int x = 0; x < w; x++, p += 4)
                d[x] = ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
        }
    }
    stbi_image_free(px);
    return s;
}
static FT_Library    g_ft;
static FT_Face       g_face[F_COUNT];
static int           g_cur_reg = F_DEJAVU, g_cur_bold = F_DEJAVU_B;

void gfx_set_fonts(int regular, int bold) { g_cur_reg = regular; g_cur_bold = bold; }
// Escala global dos textos (pedido: fontes menores para caber mais texto).
#define TEXT_SCALE 84
static int tsize(int size) { int s2 = size * TEXT_SCALE / 100; return s2 < 12 ? 12 : s2; }

static int resolve(int f) { return f == FONT_REG ? g_cur_reg : f == FONT_BOLD ? g_cur_bold : f; }
static uint32_t      g_frame;

SDL_Surface* gfx_backbuffer(void) { return g_back; }
void gfx_target(SDL_Surface* t) { T = t ? t : g_back; }

// --------------------------- rasterizacao propria ---------------------------

static inline uint32_t* row(SDL_Surface* s, int y) { return (uint32_t*)((uint8_t*)s->pixels + (size_t)y * s->pitch); }

static inline void put(uint32_t* d, uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    if (a >= 255) { *d = 0xFF000000u | (r << 16) | (g << 8) | b; return; }
    if (a == 0) return;
    uint32_t p = *d, inv = 255 - a;
    uint32_t dr = (p >> 16) & 255, dg = (p >> 8) & 255, db = p & 255;
    *d = 0xFF000000u | (((r * a + dr * inv) / 255) << 16) | (((g * a + dg * inv) / 255) << 8) | ((b * a + db * inv) / 255);
}

static void fill(int x, int y, int w, int h, SDL_Color c)
{
    if (!T || c.a == 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > T->w) w = T->w - x;
    if (y + h > T->h) h = T->h - y;
    if (w <= 0 || h <= 0) return;
    uint32_t solid = 0xFF000000u | ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
    for (int j = 0; j < h; j++) {
        uint32_t* d = row(T, y + j) + x;
        if (c.a == 255) for (int i = 0; i < w; i++) d[i] = solid;
        else for (int i = 0; i < w; i++) put(&d[i], c.r, c.g, c.b, c.a);
    }
}

static void hline(int x1, int x2, int y, SDL_Color c) { if (x2 < x1) { int t = x1; x1 = x2; x2 = t; } fill(x1, y, x2 - x1 + 1, 1, c); }

// Copia uma imagem (com tinta g_tint) para o alvo, esticando com "vizinho mais proximo".
static void copy_img(SDL_Surface* s, const SDL_Rect* src, const SDL_Rect* dst)
{
    if (!s || !T || g_tint.a == 0) return;
    SDL_Rect a = src ? *src : (SDL_Rect){ 0, 0, s->w, s->h };
    SDL_Rect b = dst ? *dst : (SDL_Rect){ 0, 0, T->w, T->h };
    if (a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) return;
    int x0 = b.x < 0 ? 0 : b.x, y0 = b.y < 0 ? 0 : b.y;
    int x1 = b.x + b.w > T->w ? T->w : b.x + b.w, y1 = b.y + b.h > T->h ? T->h : b.y + b.h;
    if (x0 >= x1 || y0 >= y1) return;
    bool white = g_tint.r == 255 && g_tint.g == 255 && g_tint.b == 255;
    uint32_t tr = g_tint.r, tg = g_tint.g, tb = g_tint.b, ta = g_tint.a;
    for (int y = y0; y < y1; y++) {
        int sy = a.y + (int)((long)(y - b.y) * a.h / b.h);
        if (sy < 0 || sy >= s->h) continue;
        const uint32_t* sp = row(s, sy);
        uint32_t* d = row(T, y);
        for (int x = x0; x < x1; x++) {
            int sx = a.x + (int)((long)(x - b.x) * a.w / b.w);
            if (sx < 0 || sx >= s->w) continue;
            uint32_t p = sp[sx], al = (p >> 24) * ta / 255;
            if (!al) continue;
            uint32_t r = (p >> 16) & 255, g = (p >> 8) & 255, bb = p & 255;
            if (!white) { r = r * tr / 255; g = g * tg / 255; bb = bb * tb / 255; }
            put(&d[x], r, g, bb, al);
        }
    }
}

// Copia uma camada inteira (opaca, do mesmo tamanho) para o alvo: so memcpy.
void gfx_copy_full(SDL_Surface* s)
{
    if (!s || !T || s->w != T->w || s->h != T->h) return;
    for (int y = 0; y < s->h; y++) memcpy(row(T, y), row(s, y), (size_t)s->w * 4);
}

// Entrega o backbuffer para a tela da janela (convertendo o formato, se preciso).
void gfx_present(SDL_Window* win)
{
    SDL_Surface* scr = SDL_GetWindowSurface(win);
    if (!scr || !g_back) return;
    if (SDL_MUSTLOCK(scr)) SDL_LockSurface(scr);
    int w = scr->w < g_back->w ? scr->w : g_back->w, h = scr->h < g_back->h ? scr->h : g_back->h;
    if (scr->format->format == SDL_PIXELFORMAT_ARGB8888 || scr->format->format == SDL_PIXELFORMAT_RGB888) {
        for (int y = 0; y < h; y++) memcpy((uint8_t*)scr->pixels + (size_t)y * scr->pitch, row(g_back, y), (size_t)w * 4);
    } else {
        SDL_ConvertPixels(w, h, SDL_PIXELFORMAT_ARGB8888, g_back->pixels, g_back->pitch, scr->format->format, scr->pixels, scr->pitch);
    }
    if (SDL_MUSTLOCK(scr)) SDL_UnlockSurface(scr);
    SDL_UpdateWindowSurface(win);
}

SDL_Surface* gfx_img_new(int w, int h)
{
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (s) memset(s->pixels, 0, (size_t)s->pitch * h);
    return s;
}
void gfx_img_free(SDL_Surface* s) { if (s) SDL_FreeSurface(s); }

SDL_Color mix(SDL_Color a, SDL_Color b, float t)
{
    SDL_Color c;
    c.r = (Uint8)(a.r + (b.r - a.r) * t);
    c.g = (Uint8)(a.g + (b.g - a.g) * t);
    c.b = (Uint8)(a.b + (b.b - a.b) * t);
    c.a = (Uint8)(a.a + (b.a - a.a) * t);
    return c;
}

static SDL_Surface* new_surface(int w, int h)
{
    return gfx_img_new(w, h);
}

// copia independente (quem chama libera o original)
static SDL_Surface* to_texture(SDL_Surface* s)
{
    SDL_Surface* t = gfx_img_new(s->w, s->h);
    if (t) for (int y = 0; y < s->h; y++) memcpy(row(t, y), row(s, y), (size_t)s->w * 4);
    return t;
}

static void tint(SDL_Surface* t, SDL_Color c) { (void)t; g_tint = c; }

// ---------------------------------------------------------------------------
// Cache de formas
// ---------------------------------------------------------------------------

enum { SH_RRECT, SH_RLINE, SH_CIRCLE, SH_GLOW, SH_SKEW };

typedef struct {
    int kind, w, h, a, b;      // a/b: raio, espessura ou inclinacao
    SDL_Surface* tex;
    uint32_t used;
} Shape;

#define SHAPES 160
static Shape g_shapes[SHAPES];

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// cobertura (0..1) de um retangulo arredondado no ponto (px,py)
static float rr_cover(float px, float py, float w, float h, float rad)
{
    float cx = clampf(px, rad, w - rad), cy = clampf(py, rad, h - rad);
    float dx = px - cx, dy = py - cy;
    float d = jsqrt(dx * dx + dy * dy) - rad;
    return clampf(0.5f - d, 0.f, 1.f);
}

static SDL_Surface* build_shape(int kind, int w, int h, int a, int b)
{
    SDL_Surface* s = new_surface(w, h);
    if (!s) return NULL;
    uint32_t* px = (uint32_t*)s->pixels;
    int stride = s->pitch / 4;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float fx = x + 0.5f, fy = y + 0.5f, cov = 0;
            switch (kind) {
            case SH_RRECT:  cov = rr_cover(fx, fy, (float)w, (float)h, (float)a); break;
            case SH_CIRCLE: cov = rr_cover(fx, fy, (float)w, (float)h, w / 2.f); break;
            case SH_RLINE: {
                float o = rr_cover(fx, fy, (float)w, (float)h, (float)a);
                float ir = a - b > 0 ? (float)(a - b) : 0.f;
                float i = (fx > b && fy > b && fx < w - b && fy < h - b)
                              ? rr_cover(fx - b, fy - b, (float)(w - 2 * b), (float)(h - 2 * b), ir) : 0.f;
                cov = o - i;
                break;
            }
            case SH_GLOW: {
                float dx = (fx - w / 2.f) / (w / 2.f), dy = (fy - h / 2.f) / (h / 2.f);
                float d = 1.f - jsqrt(dx * dx + dy * dy);
                cov = d > 0 ? d * d : 0;
                break;
            }
            case SH_SKEW: {
                // paralelogramo: borda esquerda vai de (a,0) a (0,h)
                float left = a * (1.f - fy / h), right = left + (w - a);
                cov = clampf(fx - left + 0.5f, 0, 1) * clampf(right - fx + 0.5f, 0, 1);
                break;
            }
            }
            if (cov > 0)
                px[y * stride + x] = ((uint32_t)(cov * 255.f + 0.5f) << 24) | 0xFFFFFFu;
        }
    }
    SDL_Surface* t = to_texture(s);
    SDL_FreeSurface(s);
    return t;
}

static SDL_Surface* shape(int kind, int w, int h, int a, int b)
{
    if (w <= 0 || h <= 0 || w > 2400 || h > 1400) return NULL;
    int free_i = -1, old_i = 0;
    for (int i = 0; i < SHAPES; i++) {
        Shape* e = &g_shapes[i];
        if (!e->tex) { if (free_i < 0) free_i = i; continue; }
        if (e->kind == kind && e->w == w && e->h == h && e->a == a && e->b == b) {
            e->used = g_frame;
            return e->tex;
        }
        if (e->used < g_shapes[old_i].used || !g_shapes[old_i].tex) old_i = i;
    }
    int i = free_i >= 0 ? free_i : old_i;
    if (g_shapes[i].tex) SDL_FreeSurface(g_shapes[i].tex);
    Shape* e = &g_shapes[i];
    e->kind = kind; e->w = w; e->h = h; e->a = a; e->b = b; e->used = g_frame;
    e->tex = build_shape(kind, w, h, a, b);
    return e->tex;
}

static void blit_shape(SDL_Surface* t, int x, int y, int w, int h, SDL_Color c)
{
    if (!t || c.a == 0) return;
    tint(t, c);
    SDL_Rect d = { x, y, w, h };
    copy_img(t, NULL, &d);
}

void gfx_rrect(int x, int y, int w, int h, int rad, SDL_Color c)
{
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    if (rad <= 0) { gfx_rect(x, y, w, h, c); return; }
    if (c.a == 0) return;
    // Miolo com retangulos (caminho rapido do SDL) e so os 4 cantos com a textura suavizada.
    SDL_Surface* t = shape(SH_RRECT, rad * 2 + 2, rad * 2 + 2, rad, 0);
    gfx_rect(x + rad, y, w - rad * 2, h, c);
    gfx_rect(x, y + rad, rad, h - rad * 2, c);
    gfx_rect(x + w - rad, y + rad, rad, h - rad * 2, c);
    if (!t) return;
    tint(t, c);
    int s = rad * 2 + 2;
    SDL_Rect src[4] = { { 0, 0, rad, rad }, { s - rad, 0, rad, rad }, { 0, s - rad, rad, rad }, { s - rad, s - rad, rad, rad } };
    SDL_Rect dst[4] = { { x, y, rad, rad }, { x + w - rad, y, rad, rad }, { x, y + h - rad, rad, rad }, { x + w - rad, y + h - rad, rad, rad } };
    for (int i = 0; i < 4; i++) copy_img(t, &src[i], &dst[i]);
}

void gfx_rrect_line(int x, int y, int w, int h, int rad, int thick, SDL_Color c)
{
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    if (c.a == 0) return;
    if (rad < thick) rad = thick;
    int s = rad * 2 + 2;
    SDL_Surface* t = shape(SH_RLINE, s, s, rad, thick);
    gfx_rect(x + rad, y, w - rad * 2, thick, c);
    gfx_rect(x + rad, y + h - thick, w - rad * 2, thick, c);
    gfx_rect(x, y + rad, thick, h - rad * 2, c);
    gfx_rect(x + w - thick, y + rad, thick, h - rad * 2, c);
    if (!t) return;
    tint(t, c);
    SDL_Rect src[4] = { { 0, 0, rad, rad }, { s - rad, 0, rad, rad }, { 0, s - rad, rad, rad }, { s - rad, s - rad, rad, rad } };
    SDL_Rect dst[4] = { { x, y, rad, rad }, { x + w - rad, y, rad, rad }, { x, y + h - rad, rad, rad }, { x + w - rad, y + h - rad, rad, rad } };
    for (int i = 0; i < 4; i++) copy_img(t, &src[i], &dst[i]);
}

void gfx_circle(int cx, int cy, int rad, SDL_Color c)
{
    if (rad < 1) rad = 1;
    blit_shape(shape(SH_CIRCLE, rad * 2, rad * 2, 0, 0), cx - rad, cy - rad, rad * 2, rad * 2, c);
}

void gfx_glow(int cx, int cy, int rad, SDL_Color c)
{
    // brilhos grandes sao gerados menores e esticados (gradiente suave, nao perde nada)
    int g = rad > 128 ? 128 : (rad < 4 ? 4 : rad);
    blit_shape(shape(SH_GLOW, g * 2, g * 2, 0, 0), cx - rad, cy - rad, rad * 2, rad * 2, c);
}

void gfx_skew(int x, int y, int w, int h, int skew, SDL_Color c)
{
    blit_shape(shape(SH_SKEW, w, h, skew, 0), x, y, w, h, c);
}

void gfx_rect(int x, int y, int w, int h, SDL_Color c)
{
    fill(x, y, w, h, c);
}

static void line1(int x1, int y1, int x2, int y2, SDL_Color c)
{
    int dx = x2 > x1 ? x2 - x1 : x1 - x2, dy = y2 > y1 ? y1 - y2 : y2 - y1;
    int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx + dy;
    for (int guard = 0; guard < 8000; guard++) {
        if (T && x1 >= 0 && y1 >= 0 && x1 < T->w && y1 < T->h) put(row(T, y1) + x1, c.r, c.g, c.b, c.a);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x1 += sx; }
        if (e2 <= dx) { err += dx; y1 += sy; }
    }
}

void gfx_line(int x1, int y1, int x2, int y2, int thick, SDL_Color c)
{
    if (c.a == 0) return;
    if (thick <= 1) { line1(x1, y1, x2, y2, c); return; }
    float dx = (float)(x2 - x1), dy = (float)(y2 - y1);
    float len = jsqrt(dx * dx + dy * dy);
    if (len < 0.5f) return;
    float nx = -dy / len, ny = dx / len;
    for (int i = 0; i < thick; i++) {
        float o = i - (thick - 1) / 2.f;
        line1(x1 + (int)jlround(nx * o), y1 + (int)jlround(ny * o), x2 + (int)jlround(nx * o), y2 + (int)jlround(ny * o), c);
    }
}

void gfx_tri(int x1, int y1, int x2, int y2, int x3, int y3, SDL_Color c)
{
    // preenchimento por linhas horizontais
    int t;
    if (y2 < y1) { t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y3 < y1) { t = y1; y1 = y3; y3 = t; t = x1; x1 = x3; x3 = t; }
    if (y3 < y2) { t = y2; y2 = y3; y3 = t; t = x2; x2 = x3; x3 = t; }
    for (int y = y1; y <= y3; y++) {
        float xa = y3 != y1 ? x1 + (x3 - x1) * (float)(y - y1) / (y3 - y1) : (float)x1;
        float xb = y < y2 ? (y2 != y1 ? x1 + (x2 - x1) * (float)(y - y1) / (y2 - y1) : (float)x2)
                          : (y3 != y2 ? x2 + (x3 - x2) * (float)(y - y2) / (y3 - y2) : (float)x3);
        if (xa > xb) { float s = xa; xa = xb; xb = s; }
        hline((int)xa, (int)xb, y, c);
    }
}

// ---------------------------------------------------------------------------
// Texto
// ---------------------------------------------------------------------------

static uint32_t utf8_next(const char** p)
{
    const unsigned char* s = (const unsigned char*)*p;
    uint32_t cp; int len;
    if (s[0] < 0x80)                { cp = s[0];        len = 1; }
    else if ((s[0] & 0xE0) == 0xC0) { cp = s[0] & 0x1F; len = 2; }
    else if ((s[0] & 0xF0) == 0xE0) { cp = s[0] & 0x0F; len = 3; }
    else if ((s[0] & 0xF8) == 0xF0) { cp = s[0] & 0x07; len = 4; }
    else { *p += 1; return '?'; }
    for (int i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80) { *p += i; return '?'; }
        cp = (cp << 6) | (s[i] & 0x3F);
    }
    *p += len;
    return cp;
}

static int g_size;   // tamanho atual (para o fallback)

// Glifo que a fonte nao tem (setas, ✕ ○ △ □) vem da DejaVu.
static FT_Face face_for(FT_Face f, uint32_t cp)
{
    if (FT_Get_Char_Index(f, cp) != 0 || f == g_face[F_DEJAVU] || f == g_face[F_DEJAVU_B]) return f;
    FT_Face d = g_face[F_DEJAVU];
    FT_Set_Pixel_Sizes(d, 0, (FT_UInt)g_size);
    return d;
}

static int measure(FT_Face f, const char* s)
{
    int w = 0;
    while (*s) {
        uint32_t cp = utf8_next(&s);
        FT_Face g = face_for(f, cp);
        if (FT_Load_Char(g, cp, FT_LOAD_DEFAULT) == 0)
            w += (int)(g->glyph->advance.x >> 6);
    }
    return w;
}

typedef struct {
    int font, size, max_w;
    uint32_t color, hash;
    char key[80];
    SDL_Surface* tex;
    int w, h;
    uint32_t used;
} TextItem;

#define TEXTS 320
static TextItem g_text[TEXTS];

static uint32_t hash_str(const char* s)
{
    uint32_t h = 2166136261u;
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h;
}

static SDL_Surface* render_text(int font, int size, const char* s, SDL_Color c, int max_w, int* ow, int* oh)
{
    FT_Face f = g_face[font];
    g_size = size;
    FT_Set_Pixel_Sizes(f, 0, (FT_UInt)size);
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", s);
    int w = measure(f, buf);
    if (max_w > 0 && w > max_w) {
        // corta por caracteres ate caber com "…"
        int ell = measure(f, "\xE2\x80\xA6");
        int n = (int)strlen(buf);
        while (n > 0 && w + ell > max_w) {
            do n--; while (n > 0 && ((unsigned char)buf[n] & 0xC0) == 0x80);
            buf[n] = 0;
            w = measure(f, buf);
        }
        strcat(buf, "\xE2\x80\xA6");
        w = measure(f, buf);
    }
    int asc = (int)(f->size->metrics.ascender >> 6);
    int h = (int)(f->size->metrics.height >> 6);
    if (w <= 0 || h <= 0) return NULL;
    SDL_Surface* surf = new_surface(w + 2, h);
    if (!surf) return NULL;
    uint32_t* px = (uint32_t*)surf->pixels;
    int stride = surf->pitch / 4, pen = 0;
    uint32_t rgb = ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
    const char* p = buf;
    while (*p) {
        uint32_t cp = utf8_next(&p);
        FT_Face ff = face_for(f, cp);
        if (FT_Load_Char(ff, cp, FT_LOAD_RENDER) != 0) continue;
        FT_GlyphSlot g = ff->glyph;
        int gx = pen + g->bitmap_left, gy = asc - g->bitmap_top;
        for (int y = 0; y < (int)g->bitmap.rows; y++) {
            int dy = gy + y;
            if (dy < 0 || dy >= h) continue;
            for (int x = 0; x < (int)g->bitmap.width; x++) {
                int dx = gx + x;
                if (dx < 0 || dx >= surf->w) continue;
                uint8_t a = g->bitmap.buffer[y * g->bitmap.pitch + x];
                if (a > (px[dy * stride + dx] >> 24))
                    px[dy * stride + dx] = ((uint32_t)a << 24) | rgb;
            }
        }
        pen += (int)(g->advance.x >> 6);
    }
    SDL_Surface* t = to_texture(surf);
    *ow = surf->w; *oh = surf->h;
    SDL_FreeSurface(surf);
    return t;
}

static TextItem* text_item(int font, int size, const char* s, SDL_Color c, int max_w)
{
    uint32_t col = ((uint32_t)c.r << 24) | ((uint32_t)c.g << 16) | ((uint32_t)c.b << 8);
    uint32_t h = hash_str(s);
    int free_i = -1, old_i = 0;
    for (int i = 0; i < TEXTS; i++) {
        TextItem* e = &g_text[i];
        if (!e->tex) { if (free_i < 0) free_i = i; continue; }
        if (e->hash == h && e->font == font && e->size == size && e->color == col &&
            e->max_w == max_w && strncmp(e->key, s, sizeof(e->key) - 1) == 0) {
            e->used = g_frame;
            return e;
        }
        if (!g_text[old_i].tex || e->used < g_text[old_i].used) old_i = i;
    }
    int i = free_i >= 0 ? free_i : old_i;
    TextItem* e = &g_text[i];
    if (e->tex) SDL_FreeSurface(e->tex);
    memset(e, 0, sizeof(*e));
    e->font = font; e->size = size; e->color = col; e->hash = h; e->max_w = max_w; e->used = g_frame;
    snprintf(e->key, sizeof(e->key), "%s", s);
    e->tex = render_text(font, size, s, rgba(255, 255, 255, 255), max_w, &e->w, &e->h);
    // a cor vai por color mod (textura branca), entao a mesma textura serve para alpha diferente
    (void)col;
    return e;
}

int gfx_text(int font, int size, const char* s, int x, int y, SDL_Color c, int align, int max_w)
{
    if (!s || !*s || c.a == 0) return 0;
    font = resolve(font);
    y += (size - tsize(size)) / 3;   // mantem o texto centrado onde o layout esperava
    size = tsize(size);
    // a textura e branca: cor e alpha entram por modulacao
    TextItem* e = text_item(font, size, s, rgba(255, 255, 255, 255), max_w);
    if (!e->tex) return 0;
    if (align == AL_CENTER) x -= e->w / 2;
    else if (align == AL_RIGHT) x -= e->w;
    tint(e->tex, c);
    SDL_Rect d = { x, y, e->w, e->h };
    copy_img(e->tex, NULL, &d);
    return e->w;
}

int gfx_text_w(int font, int size, const char* s)
{
    if (!s || !*s) return 0;
    font = resolve(font);
    size = tsize(size);
    TextItem* e = text_item(font, size, s, rgba(255, 255, 255, 255), 0);
    return e->w;
}

// ---------------------------------------------------------------------------
// Imagens
// ---------------------------------------------------------------------------

// Reducao por media de area (bem melhor que o "vizinho mais proximo" do SDL).
static SDL_Surface* downscale(SDL_Surface* src, int w, int h)
{
    SDL_Surface* s = to_texture(src);
    if (!s) return NULL;
    SDL_Surface* d = new_surface(w, h);
    if (!d) { SDL_FreeSurface(s); return NULL; }
    const uint32_t* sp = (const uint32_t*)s->pixels;
    uint32_t* dp = (uint32_t*)d->pixels;
    int ss = s->pitch / 4, ds = d->pitch / 4;
    for (int y = 0; y < h; y++) {
        int y0 = y * s->h / h, y1 = (y + 1) * s->h / h;
        if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < w; x++) {
            int x0 = x * s->w / w, x1 = (x + 1) * s->w / w;
            if (x1 <= x0) x1 = x0 + 1;
            uint32_t a = 0, r = 0, g = 0, b = 0, n = 0;
            for (int yy = y0; yy < y1 && yy < s->h; yy++)
                for (int xx = x0; xx < x1 && xx < s->w; xx++) {
                    uint32_t p = sp[yy * ss + xx];
                    uint32_t pa = p >> 24;
                    a += pa;
                    r += ((p >> 16) & 255) * pa; g += ((p >> 8) & 255) * pa; b += (p & 255) * pa;
                    n++;
                }
            if (!n) continue;
            uint32_t oa = a / n;
            if (a) { r /= a; g /= a; b /= a; }
            dp[y * ds + x] = (oa << 24) | (r << 16) | (g << 8) | b;
        }
    }
    SDL_FreeSurface(s);
    return d;
}

SDL_Surface* gfx_load_image(const char* path, int w, int h, int rad)
{
    if (!path || !path[0]) return NULL;
    SDL_Surface* img = load_surface(path);
    if (!img) return NULL;
    SDL_Surface* d = downscale(img, w, h);
    SDL_FreeSurface(img);
    if (!d) return NULL;
    if (rad > 0) {
        uint32_t* px = (uint32_t*)d->pixels;
        int st = d->pitch / 4;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float c = rr_cover(x + 0.5f, y + 0.5f, (float)w, (float)h, (float)rad);
                if (c >= 1.f) continue;
                uint32_t p = px[y * st + x];
                uint32_t a = (uint32_t)((p >> 24) * c);
                px[y * st + x] = (a << 24) | (p & 0xFFFFFFu);
            }
    }
    SDL_Surface* t = to_texture(d);
    SDL_FreeSurface(d);
    return t;
}

SDL_Surface* gfx_load_fit_w(const char* path, int w, int* out_h)
{
    SDL_Surface* img = load_surface(path);
    if (!img) return NULL;
    int h = img->h * w / (img->w ? img->w : 1);
    SDL_Surface* d = downscale(img, w, h);
    SDL_FreeSurface(img);
    if (!d) return NULL;
    SDL_Surface* t = to_texture(d);
    SDL_FreeSurface(d);
    if (out_h) *out_h = h;
    return t;
}

void gfx_tex(SDL_Surface* t, int x, int y, int w, int h, int alpha)
{
    if (!t || alpha <= 0) return;
    g_tint = rgba(255, 255, 255, alpha > 255 ? 255 : alpha);
    SDL_Rect d = { x, y, w, h };
    copy_img(t, NULL, &d);
}

SDL_Surface* gfx_make_bg(SDL_Color top, SDL_Color bottom, SDL_Color glow, int gx, int gy, int grad)
{
    SDL_Surface* s = new_surface(SCREEN_W, SCREEN_H);
    if (!s) return NULL;
    uint32_t* px = (uint32_t*)s->pixels;
    int st = s->pitch / 4;
    float inv = 1.f / (float)(grad > 0 ? grad : 1);
    for (int y = 0; y < SCREEN_H; y++) {
        float t = (float)y / (SCREEN_H - 1);
        float br = top.r + (bottom.r - top.r) * t, bg = top.g + (bottom.g - top.g) * t, bb = top.b + (bottom.b - top.b) * t;
        float dy = (float)(y - gy);
        for (int x = 0; x < SCREEN_W; x++) {
            float dx = (float)(x - gx);
            float d = 1.f - jsqrt(dx * dx + dy * dy) * inv;
            float k = d > 0 ? d * d * (glow.a / 255.f) : 0;
            // um pouco de ruido evita faixas no gradiente
            float n = (float)(((x * 73 + y * 151) ^ (x * y)) & 7) - 3.5f;
            int r = (int)(br + (glow.r - br) * k + n), g = (int)(bg + (glow.g - bg) * k + n), b = (int)(bb + (glow.b - bb) * k + n);
            r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
            px[y * st + x] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
    return s;
}

// ---------------------------------------------------------------------------
// Icones desenhados (sem arquivos de imagem)
// ---------------------------------------------------------------------------

void gfx_icon(IconId id, int cx, int cy, int sz, SDL_Color c)
{
    int s = sz, h = s / 2, th = s / 12 > 2 ? s / 12 : 2;
    switch (id) {
    case IC_HOME:
        gfx_line(cx - h, cy - s / 12, cx, cy - h, th, c);
        gfx_line(cx, cy - h, cx + h, cy - s / 12, th, c);
        gfx_rrect_line(cx - s * 3 / 10, cy - s / 10, s * 6 / 10, s * 5 / 10, s / 14, th, c);
        gfx_rrect(cx - s / 12, cy + s / 8, s / 6, s / 4, 2, c);
        break;
    case IC_GRID:
    case IC_APPS: {
        int q = s * 4 / 10, g = s / 10;
        for (int i = 0; i < 4; i++) {
            int x = cx - q - g / 2 + (i % 2) * (q + g), y = cy - q - g / 2 + (i / 2) * (q + g);
            if (id == IC_GRID) gfx_rrect_line(x, y, q, q, q / 4, th, c);
            else gfx_rrect(x, y, q, q, q / 3, c);
        }
        break;
    }
    case IC_GEAR: {
        int r = s * 3 / 10;
        for (int i = 0; i < 8; i++) {
            float a = i * 0.7853982f;
            gfx_circle(cx + (int)(jcos(a) * r * 1.08f), cy + (int)(jsin(a) * r * 1.08f), s / 9, c);
        }
        gfx_rrect_line(cx - r, cy - r, r * 2, r * 2, r, r / 2 + 1, c);
        break;
    }
    case IC_PAD:
        gfx_rrect_line(cx - h, cy - s / 4, s, s / 2, s / 4, th, c);
        gfx_rect(cx - s * 3 / 10, cy - th / 2, s / 5, th, c);
        gfx_rect(cx - s / 5 - th / 2, cy - s / 10, th, s / 5, c);
        gfx_circle(cx + s / 5, cy - s / 14, s / 16, c);
        gfx_circle(cx + s * 3 / 10, cy + s / 14, s / 16, c);
        break;
    case IC_REFRESH:
        for (int i = 0; i < 28; i++) {
            float a = 0.5f + i * 0.19f;
            gfx_circle(cx + (int)(jcos(a) * s * 0.34f), cy + (int)(jsin(a) * s * 0.34f), th / 2 + 1, c);
        }
        gfx_tri(cx + (int)(s * 0.34f) - s / 7, cy - s / 6, cx + (int)(s * 0.34f) + s / 7, cy - s / 6,
                cx + (int)(s * 0.34f), cy - s / 6 + s / 6, c);
        break;
    case IC_SORT:
        gfx_rrect(cx - h + s / 10, cy - s / 4, s * 8 / 10, th + 1, 2, c);
        gfx_rrect(cx - h + s / 10, cy - th / 2, s * 6 / 10, th + 1, 2, c);
        gfx_rrect(cx - h + s / 10, cy + s / 4 - th, s * 4 / 10, th + 1, 2, c);
        break;
    case IC_INFO:
        gfx_rrect_line(cx - h + 2, cy - h + 2, s - 4, s - 4, s, th, c);
        gfx_rect(cx - th / 2, cy - s / 12, th, s / 4, c);
        gfx_circle(cx, cy - s / 5, th, c);
        break;
    case IC_PLAY:
        gfx_tri(cx - s / 5, cy - s * 3 / 10, cx - s / 5, cy + s * 3 / 10, cx + s * 3 / 10, cy, c);
        break;
    case IC_PALETTE:
        gfx_rrect_line(cx - h + 2, cy - h + 2, s - 4, s - 4, s, th, c);
        gfx_circle(cx - s / 6, cy - s / 8, s / 12, c);
        gfx_circle(cx + s / 8, cy - s / 6, s / 12, c);
        gfx_circle(cx + s / 6, cy + s / 10, s / 12, c);
        break;
    case IC_STAR:
        for (int i = 0; i < 5; i++) {
            float a = -1.5708f + i * 1.2566f, b2 = a + 0.6283f;
            gfx_tri(cx, cy, cx + (int)(jcos(a) * h), cy + (int)(jsin(a) * h),
                    cx + (int)(jcos(b2) * h * 0.42f), cy + (int)(jsin(b2) * h * 0.42f), c);
            gfx_tri(cx, cy, cx + (int)(jcos(a) * h), cy + (int)(jsin(a) * h),
                    cx + (int)(jcos(a - 0.6283f) * h * 0.42f), cy + (int)(jsin(a - 0.6283f) * h * 0.42f), c);
        }
        break;
    case IC_BACK:
        gfx_line(cx + s / 6, cy - s / 4, cx - s / 6, cy, th, c);
        gfx_line(cx - s / 6, cy, cx + s / 6, cy + s / 4, th, c);
        break;
    case IC_CHECK:
        gfx_line(cx - s / 4, cy, cx - s / 14, cy + s / 5, th, c);
        gfx_line(cx - s / 14, cy + s / 5, cx + s / 4, cy - s / 5, th, c);
        break;
    case IC_BOX:   // pacote
        gfx_rrect_line(cx - s * 3 / 8, cy - s * 3 / 10, s * 3 / 4, s * 6 / 10, s / 12, th, c);
        gfx_line(cx - s * 3 / 8, cy - s / 10, cx + s * 3 / 8, cy - s / 10, th, c);
        gfx_rect(cx - th / 2, cy - s * 3 / 10, th, s / 5, c);
        break;
    case IC_PUZZLE:  // conteudo adicional
        gfx_rrect_line(cx - s * 3 / 8, cy - s / 4, s * 5 / 8, s * 5 / 8, s / 10, th, c);
        gfx_circle(cx + s / 4 + th, cy + s / 16, s / 9, c);
        gfx_circle(cx - s / 16, cy - s / 4 - th, s / 9, c);
        break;
    case IC_SEARCH:
        gfx_rrect_line(cx - h + 2, cy - h + 2, s * 6 / 10, s * 6 / 10, s, th, c);
        gfx_line(cx + s / 10, cy + s / 10, cx + h - 2, cy + h - 2, th + 1, c);
        break;
    case IC_FILTER:
        gfx_tri(cx - h + 2, cy - s / 3, cx + h - 2, cy - s / 3, cx, cy + s / 12, c);
        gfx_rect(cx - th / 2 - 1, cy, th + 2, s / 3, c);
        break;
    case IC_LIST:
        for (int i = 0; i < 3; i++) {
            int y = cy - s / 3 + i * s / 3;
            gfx_circle(cx - s * 3 / 10, y, th, c);
            gfx_rect(cx - s / 6, y - th / 2, s / 2, th, c);
        }
        break;
    case IC_SPARK:   // estrela de 4 pontas (estudio de interface)
        gfx_tri(cx, cy - h, cx - s / 8, cy, cx + s / 8, cy, c);
        gfx_tri(cx, cy + h, cx - s / 8, cy, cx + s / 8, cy, c);
        gfx_tri(cx - h, cy, cx, cy - s / 8, cx, cy + s / 8, c);
        gfx_tri(cx + h, cy, cx, cy - s / 8, cx, cy + s / 8, c);
        gfx_circle(cx + h - 2, cy - h + 2, s / 12 + 1, c);
        break;
    case IC_DRIVE:   // armazenamento
        gfx_rrect_line(cx - s * 2 / 5, cy - s / 5, s * 4 / 5, s * 2 / 5, s / 10, th, c);
        gfx_circle(cx + s / 4, cy, s / 16 + 1, c);
        gfx_rect(cx - s / 4, cy - th / 2, s / 4, th, c);
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------

bool gfx_init(const char* const* paths)
{
    g_back = gfx_img_new(SCREEN_W, SCREEN_H);
    if (!g_back) return false;
    T = g_back;
    if (FT_Init_FreeType(&g_ft) != 0) return false;
    for (int i = 0; i < F_COUNT; i++) {
        if (FT_New_Face(g_ft, paths[i], 0, &g_face[i]) != 0) {
            if (i <= F_DEJAVU_B) return false;      // a DejaVu e obrigatoria
            g_face[i] = g_face[i % 2 ? F_DEJAVU_B : F_DEJAVU];  // sem a fonte: usa a DejaVu
        }
    }
    return true;
}

void gfx_frame(void) { g_frame++; }

int gfx_text_wrap(int font, int size, const char* s, int x, int y, int w, int line_h, SDL_Color c, int max_lines)
{
    char line[256], word[128];
    int lines = 0, n = 0;
    line[0] = 0;
    const char* p = s;
    while (*p && lines < max_lines) {
        int k = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && k < 127) word[k++] = *p++;
        word[k] = 0;
        if (!k) break;
        char test[256];
        snprintf(test, sizeof(test), "%s%s%s", line, n ? " " : "", word);
        if (n && gfx_text_w(font, size, test) > w) {
            bool last = lines == max_lines - 1;
            gfx_text(font, size, line, x, y + lines * line_h, c, AL_LEFT, last ? w : 0);
            lines++;
            snprintf(line, sizeof(line), "%s", word);
            n = 1;
        } else {
            snprintf(line, sizeof(line), "%s", test);
            n++;
        }
    }
    if (n && lines < max_lines) { gfx_text(font, size, line, x, y + lines * line_h, c, AL_LEFT, w); lines++; }
    return lines * line_h;
}

// Recorta o centro da imagem na proporcao w:h e redimensiona com interpolacao bilinear.
SDL_Surface* gfx_load_cover(const char* path, int w, int h)
{
    if (!path || !path[0] || w <= 0 || h <= 0) return NULL;
    SDL_Surface* raw = load_surface(path);
    if (!raw) return NULL;
    SDL_Surface* s = to_texture(raw);
    SDL_FreeSurface(raw);
    if (!s) return NULL;
    float sw = (float)s->w, sh = (float)s->h, cw = sw, ch = sw * h / w;
    if (ch > sh) { ch = sh; cw = sh * w / h; }
    float ox = (sw - cw) / 2, oy = (sh - ch) / 2;
    SDL_Surface* d = new_surface(w, h);
    if (!d) { SDL_FreeSurface(s); return NULL; }
    const uint32_t* sp = (const uint32_t*)s->pixels;
    uint32_t* dp = (uint32_t*)d->pixels;
    int ss = s->pitch / 4, ds = d->pitch / 4;
    for (int y = 0; y < h; y++) {
        float fy = oy + (y + 0.5f) * ch / h - 0.5f;
        int y0 = (int)fy; float ty = fy - y0;
        if (y0 < 0) { y0 = 0; ty = 0; }
        int y1 = y0 + 1 < s->h ? y0 + 1 : y0;
        for (int x = 0; x < w; x++) {
            float fx = ox + (x + 0.5f) * cw / w - 0.5f;
            int x0 = (int)fx; float tx = fx - x0;
            if (x0 < 0) { x0 = 0; tx = 0; }
            int x1 = x0 + 1 < s->w ? x0 + 1 : x0;
            uint32_t p00 = sp[y0 * ss + x0], p10 = sp[y0 * ss + x1], p01 = sp[y1 * ss + x0], p11 = sp[y1 * ss + x1];
            uint32_t out = 0xFF000000u;
            for (int sh2 = 0; sh2 < 24; sh2 += 8) {
                float a = ((p00 >> sh2) & 255) * (1 - tx) + ((p10 >> sh2) & 255) * tx;
                float b = ((p01 >> sh2) & 255) * (1 - tx) + ((p11 >> sh2) & 255) * tx;
                out |= (uint32_t)(a * (1 - ty) + b * ty + 0.5f) << sh2;
            }
            dp[y * ds + x] = out;
        }
    }
    SDL_FreeSurface(s);
    SDL_Surface* t = to_texture(d);
    SDL_FreeSurface(d);
    return t;
}

// Desfoque em caixa (2 passadas horizontais + 2 verticais) direto no alvo.
void gfx_blur_rect(int x, int y, int w, int h, int r)
{
    if (!T || r < 1) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > T->w) w = T->w - x;
    if (y + h > T->h) h = T->h - y;
    if (w <= 2 * r || h <= 2 * r) return;
    int n = w > h ? w : h;
    uint32_t* tmp = (uint32_t*)malloc((size_t)n * 4);
    if (!tmp) return;
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < h; j++) {                    // horizontal
            uint32_t* d = row(T, y + j) + x;
            int sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int i = -r; i <= r; i++) { int k = i < 0 ? 0 : i >= w ? w - 1 : i; uint32_t p = d[k]; sr += (p >> 16) & 255; sg += (p >> 8) & 255; sb += p & 255; cnt++; }
            for (int i = 0; i < w; i++) {
                tmp[i] = 0xFF000000u | ((uint32_t)(sr / cnt) << 16) | ((uint32_t)(sg / cnt) << 8) | (uint32_t)(sb / cnt);
                int o = i - r < 0 ? 0 : i - r, ni = i + r + 1 >= w ? w - 1 : i + r + 1;
                uint32_t po = d[o], pn = d[ni];
                sr += (int)((pn >> 16) & 255) - (int)((po >> 16) & 255);
                sg += (int)((pn >> 8) & 255) - (int)((po >> 8) & 255);
                sb += (int)(pn & 255) - (int)(po & 255);
            }
            memcpy(d, tmp, (size_t)w * 4);
        }
        for (int i = 0; i < w; i++) {                    // vertical
            int sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int j = -r; j <= r; j++) { int k = j < 0 ? 0 : j >= h ? h - 1 : j; uint32_t p = row(T, y + k)[x + i]; sr += (p >> 16) & 255; sg += (p >> 8) & 255; sb += p & 255; cnt++; }
            for (int j = 0; j < h; j++) {
                tmp[j] = 0xFF000000u | ((uint32_t)(sr / cnt) << 16) | ((uint32_t)(sg / cnt) << 8) | (uint32_t)(sb / cnt);
                int o = j - r < 0 ? 0 : j - r, nj = j + r + 1 >= h ? h - 1 : j + r + 1;
                uint32_t po = row(T, y + o)[x + i], pn = row(T, y + nj)[x + i];
                sr += (int)((pn >> 16) & 255) - (int)((po >> 16) & 255);
                sg += (int)((pn >> 8) & 255) - (int)((po >> 8) & 255);
                sb += (int)(pn & 255) - (int)(po & 255);
            }
            for (int j = 0; j < h; j++) row(T, y + j)[x + i] = tmp[j];
        }
    }
    free(tmp);
}
