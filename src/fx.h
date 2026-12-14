// Fundos animados das interfaces + pulso de luz quando o foco muda.
#pragma once
#include <SDL2/SDL.h>

typedef enum { FX_ORBS, FX_WAVES, FX_BOKEH, FX_GRID, FX_POLY, FX_STARS, FX_SQUARES, FX_FLOW, FX_CALM } FxMode;

void fx_init(FxMode mode, SDL_Color accent);
// level: 0 = parado, 1 = suave, 2 = normal, 3 = intenso
void fx_update(float dt, int level);
void fx_draw_slow(int level);   // brilhos grandes, ondas e grade (vai para a camada de fundo)
void fx_draw_fast(int level);   // pontos e faiscas (todo quadro)
void fx_pulse(int x, int y);
void fx_set_extra(int on);      // opcao propria da interface (grade, torres, faiscas...)
int  fx_layer_every(void);      // de quantos em quantos quadros refazer a camada lenta
void fx_draw_pulses(void);
