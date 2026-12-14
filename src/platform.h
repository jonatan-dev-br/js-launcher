// Camada de plataforma: tudo que depende do PS4 fica atras destas funcoes.
// platform_ps4.c = console de verdade | platform_host.c = simulador no PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Botoes (mesmos bits do ScePad)
#define BTN_OPTIONS   0x0008
#define BTN_UP        0x0010
#define BTN_RIGHT     0x0020
#define BTN_DOWN      0x0040
#define BTN_LEFT      0x0080
#define BTN_L1        0x0400
#define BTN_R1        0x0800
#define BTN_TRIANGLE  0x1000
#define BTN_CIRCLE    0x2000
#define BTN_CROSS     0x4000
#define BTN_SQUARE    0x8000

typedef struct { int year, month, day, hour, minute; } PlatTime;

bool        plat_init(void);
void        plat_hide_splash(void);
bool        plat_jailbreak(void);              // GoldHEN: libera /user/app
int         plat_launch(const char* title_id); // < 0 = erro
uint32_t    plat_buttons(uint32_t now_ms);     // toques novos + repeticao
void        plat_time(PlatTime* t);
const char* plat_asset(const char* rel);       // caminho de um arquivo do pacote
const char* plat_data_dir(void);               // pasta gravavel (configuracoes)
const char* plat_apps_root(void);
// Espaco do disco (bytes). false = nao deu para ler de forma confiavel.
bool        plat_disk(const char* path, long long* total, long long* avail);              // "" no PS4, pasta falsa no PC
// Chamado depois de cada quadro (o simulador usa para screenshots e roteiro).
bool        plat_after_frame(void* window, uint32_t frame);
