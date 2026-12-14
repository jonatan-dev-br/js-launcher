// Dados reais do console para os gerenciadores: pacotes PKG, DLCs e armazenamento.
#pragma once
#include <stdbool.h>

typedef struct {
    char path[256];
    char file[96];        // nome do arquivo
    char title[128];      // TITLE do param.sfo dentro do PKG (ou o nome do arquivo)
    char content_id[40];
    char title_id[12];
    char kind[16];        // Jogo, Atualizacao, DLC, Tema, App...
    char version[12];
    long long size;
    bool installed;       // o title id ja esta instalado
} PkgFile;

typedef struct {
    char title_id[12];
    char label[20];       // pasta em /user/addcont/<ID>/<LABEL>
    char name[128];
} DlcItem;

typedef struct {
    char name[48];
    char path[64];
    long long total, free;
    bool ok;
} Drive;

#define PKG_MAX   256
#define DLC_MAX   256
#define DRIVE_MAX 4

extern PkgFile g_pkgs[PKG_MAX];   extern int g_pkg_count;
extern DlcItem g_dlcs[DLC_MAX];   extern int g_dlc_count;
extern Drive   g_drives[DRIVE_MAX]; extern int g_drive_count;

// Pastas onde procurar PKGs (para mostrar ao usuario).
extern const char* PKG_DIRS[];

void sysinfo_scan(const char* root, bool (*is_installed)(const char* title_id));
const char* fmt_size(long long bytes);   // "48,2 GB"
