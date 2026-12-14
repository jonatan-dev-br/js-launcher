#pragma once
#include <stdbool.h>

#define APP_ID_LEN     16
#define APP_TITLE_LEN 128
#define APP_MAX       512

typedef struct {
    char title_id[APP_ID_LEN];     // ex: CUSA00001
    char title[APP_TITLE_LEN];     // nome vindo do param.sfo
    char icon_path[256];           // /user/appmeta/<ID>/icon0.png
    long mtime;                    // quando a pasta do app mudou (instalacao/atualizacao)
    char version[12];              // APP_VER do param.sfo (ex: 01.05)
    char category[4];              // gd = jogo/app, gde = aplicativo do sistema...
    int  has_patch;                // existe /user/patch/<ID>
    int  dlc_count;                // pastas em /user/addcont/<ID>
} AppEntry;

typedef enum {
    SORT_BY_NAME = 0,
    SORT_BY_TITLE_ID,
    SORT_BY_RECENT,
    SORT_COUNT
} SortMode;

// Le os apps instalados em /user/app. Ignora o proprio dashboard (self_id).
// Retorna quantos foram encontrados.
// root = prefixo dos caminhos ("" no PS4; pasta falsa no simulador).
int apps_scan(AppEntry* out, int max, const char* self_id, const char* root);

void apps_sort(AppEntry* apps, int count, SortMode mode);

// Le uma chave de texto (ex: "TITLE") de um param.sfo.
bool sfo_get_string(const char* sfo_path, const char* key, char* out, int out_len);
