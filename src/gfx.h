// Desenho 2D com rasterizacao propria (pixels em memoria).
// Formas suavizadas (cantos arredondados, circulos, brilhos) sao geradas uma vez
// como texturas brancas e tingidas na hora de desenhar; textos ficam em cache.
#pragma once
#include <stdbool.h>
#include <SDL2/SDL.h>

#define SCREEN_W 1920
#define SCREEN_H 1080

// Fontes carregadas. FONT_REG/FONT_BOLD apontam para o par da interface atual.
enum { F_DEJAVU, F_DEJAVU_B, F_INTER, F_INTER_SB, F_INTER_B, F_EXO, F_EXO_B, F_BARLOW_SB, F_BARLOW_B, F_PIXEL, F_COUNT };
enum { FONT_REG = 100, FONT_BOLD = 101 };
void gfx_set_fonts(int regular, int bold);
enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };

typedef enum {
    IC_HOME, IC_GRID, IC_GEAR, IC_PAD, IC_REFRESH, IC_SORT, IC_INFO,
    IC_PLAY, IC_PALETTE, IC_STAR, IC_APPS, IC_BACK, IC_CHECK, IC_BOX, IC_PUZZLE, IC_DRIVE,
    IC_SEARCH, IC_FILTER, IC_LIST, IC_SPARK, IC_COUNT
} IconId;

static inline SDL_Color rgba(int r, int g, int b, int a) { SDL_Color c = { (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a }; return c; }
static inline SDL_Color with_a(SDL_Color c, int a) { c.a = (Uint8)(a < 0 ? 0 : a > 255 ? 255 : a); return c; }
SDL_Color mix(SDL_Color a, SDL_Color b, float t);

// Desenho 100% proprio sobre memoria (sem o renderer do SDL, que trava no PS4).
// Desfoca uma regiao do alvo atual (vidro fosco). Caro: usar so na camada parada.
void gfx_blur_rect(int x, int y, int w, int h, int radius);
bool gfx_init(const char* const* font_paths);   // F_COUNT caminhos; cria o backbuffer
void gfx_frame(void);                         // chamar no inicio de cada quadro
void gfx_target(SDL_Surface* t);              // NULL = backbuffer (tela)
SDL_Surface* gfx_backbuffer(void);
SDL_Surface* gfx_img_new(int w, int h);
void gfx_img_free(SDL_Surface* s);
void gfx_copy_full(SDL_Surface* s);           // copia camada inteira (rapido)
void gfx_present(SDL_Window* win);            // manda o backbuffer para a TV

// Texto. y = topo da linha. max_w > 0 corta com "…". Retorna a largura desenhada.
int  gfx_text(int font, int size, const char* s, int x, int y, SDL_Color c, int align, int max_w);
int  gfx_text_w(int font, int size, const char* s);
// Texto em varias linhas (quebra por palavra). Retorna a altura usada.
int  gfx_text_wrap(int font, int size, const char* s, int x, int y, int w, int line_h, SDL_Color c, int max_lines);

// Formas (alpha da cor e respeitado)
void gfx_rect(int x, int y, int w, int h, SDL_Color c);
void gfx_rrect(int x, int y, int w, int h, int rad, SDL_Color c);
void gfx_rrect_line(int x, int y, int w, int h, int rad, int thick, SDL_Color c);
void gfx_circle(int cx, int cy, int rad, SDL_Color c);
void gfx_glow(int cx, int cy, int rad, SDL_Color c);      // brilho radial suave
void gfx_line(int x1, int y1, int x2, int y2, int thick, SDL_Color c);
void gfx_tri(int x1, int y1, int x2, int y2, int x3, int y3, SDL_Color c);
void gfx_icon(IconId id, int cx, int cy, int size, SDL_Color c);

// Paralelogramo inclinado (lâminas do Blades), em cache.
void gfx_skew(int x, int y, int w, int h, int skew, SDL_Color c);

// Imagens
SDL_Surface* gfx_load_image(const char* path, int w, int h, int corner_rad); // reduzida com qualidade
SDL_Surface* gfx_load_fit_w(const char* path, int w, int* out_h);           // mantem proporcao
SDL_Surface* gfx_load_cover(const char* path, int w, int h);                // recorta o centro e amplia suave (bilinear)
void gfx_tex(SDL_Surface* t, int x, int y, int w, int h, int alpha);

// Fundo: gradiente vertical + brilho radial (gerado uma vez)
SDL_Surface* gfx_make_bg(SDL_Color top, SDL_Color bottom, SDL_Color glow, int gx, int gy, int grad);
