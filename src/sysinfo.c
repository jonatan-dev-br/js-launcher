#include "sysinfo.h"
#include "apps.h"
#include "platform.h"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

PkgFile g_pkgs[PKG_MAX];     int g_pkg_count;
DlcItem g_dlcs[DLC_MAX];     int g_dlc_count;
Drive   g_drives[DRIVE_MAX]; int g_drive_count;

const char* PKG_DIRS[] = { "/data/pkg", "/data/packages", "/user/data/pkg", "/mnt/usb0", "/mnt/usb0/pkg", "/mnt/usb1", "/mnt/usb1/pkg", NULL };

const char* fmt_size(long long b)
{
    static char buf[4][24];
    static int i;
    i = (i + 1) & 3;
    double g = b / 1073741824.0;
    if (g >= 1) snprintf(buf[i], sizeof(buf[i]), "%.1f GB", g);
    else snprintf(buf[i], sizeof(buf[i]), "%.0f MB", b / 1048576.0);
    for (char* p = buf[i]; *p; p++) if (*p == '.') *p = ',';
    return buf[i];
}

static uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }

// Valor de texto de um param.sfo que esta na memoria.
static bool sfo_mem(const uint8_t* buf, uint32_t size, const char* key, char* out, int out_len)
{
    if (size < 20 || buf[0] != 0 || buf[1] != 'P' || buf[2] != 'S' || buf[3] != 'F') return false;
    uint32_t kt = buf[8] | buf[9] << 8 | buf[10] << 16 | (uint32_t)buf[11] << 24;
    uint32_t dt = buf[12] | buf[13] << 8 | buf[14] << 16 | (uint32_t)buf[15] << 24;
    uint32_t n = buf[16] | buf[17] << 8 | buf[18] << 16 | (uint32_t)buf[19] << 24;
    for (uint32_t i = 0; i < n && 20 + i * 16 + 16 <= size; i++) {
        const uint8_t* e = buf + 20 + i * 16;
        uint32_t ko = kt + (e[0] | e[1] << 8), len = e[4] | e[5] << 8 | e[6] << 16 | (uint32_t)e[7] << 24;
        uint32_t doff = dt + (e[12] | e[13] << 8 | e[14] << 16 | (uint32_t)e[15] << 24);
        if (ko >= size || doff + len > size) continue;
        if (strncmp((const char*)buf + ko, key, size - ko) != 0) continue;
        int m = (int)len < out_len - 1 ? (int)len : out_len - 1;
        memcpy(out, buf + doff, (size_t)m);
        out[m] = 0;
        return true;
    }
    return false;
}

// Le o cabecalho de um PKG do PS4 (big-endian) e o param.sfo de dentro dele.
static bool read_pkg(const char* path, PkgFile* p)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    uint8_t h[0x80];
    bool ok = fread(h, 1, sizeof(h), f) == sizeof(h) && be32(h) == 0x7F434E54u;
    if (ok) {
        memcpy(p->content_id, h + 0x40, 36);
        p->content_id[36] = 0;
        if (strlen(p->content_id) >= 16) { memcpy(p->title_id, p->content_id + 7, 9); p->title_id[9] = 0; }
        uint32_t count = be32(h + 0x10), table = be32(h + 0x18);
        if (count > 4096) count = 4096;
        for (uint32_t i = 0; i < count; i++) {
            uint8_t e[32];
            if (fseek(f, (long)(table + i * 32), SEEK_SET) != 0 || fread(e, 1, 32, f) != 32) break;
            if (be32(e) != 0x1000) continue;   // 0x1000 = param.sfo
            uint32_t off = be32(e + 16), size = be32(e + 20);
            if (size == 0 || size > 65536) break;
            uint8_t* sfo = (uint8_t*)malloc(size);
            if (sfo && fseek(f, (long)off, SEEK_SET) == 0 && fread(sfo, 1, size, f) == size) {
                char cat[8] = { 0 };
                sfo_mem(sfo, size, "TITLE", p->title, sizeof(p->title));
                sfo_mem(sfo, size, "APP_VER", p->version, sizeof(p->version));
                if (!p->version[0]) sfo_mem(sfo, size, "VERSION", p->version, sizeof(p->version));
                sfo_mem(sfo, size, "CATEGORY", cat, sizeof(cat));
                const char* k = !strcmp(cat, "gp") ? "Atualiza\xC3\xA7\xC3\xA3o" : !strcmp(cat, "ac") ? "DLC" :
                                !strncmp(cat, "gd", 2) ? "Jogo" : !strcmp(cat, "th") ? "Tema" : "";
                if (k[0]) snprintf(p->kind, sizeof(p->kind), "%s", k);
            }
            free(sfo);
            break;
        }
    }
    fseek(f, 0, SEEK_END);
    p->size = ftell(f);
    fclose(f);
    if (!p->kind[0]) {
        const char* cid = p->content_id;
        snprintf(p->kind, sizeof(p->kind), "%s", strstr(cid, "PATCH") || strstr(p->file, "patch") ? "Atualiza\xC3\xA7\xC3\xA3o" : "Pacote");
    }
    if (!p->title[0]) snprintf(p->title, sizeof(p->title), "%s", p->file);
    return ok;
}

static bool has_ext(const char* n, const char* ext)
{
    size_t a = strlen(n), b = strlen(ext);
    return a > b && strcasecmp(n + a - b, ext) == 0;
}

static void scan_dir(const char* root, const char* dir, bool (*inst)(const char*))
{
    char path[256];
    snprintf(path, sizeof(path), "%s%s", root, dir);
    DIR* d = opendir(path);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && g_pkg_count < PKG_MAX) {
        if (!has_ext(e->d_name, ".pkg")) continue;
        PkgFile* p = &g_pkgs[g_pkg_count];
        memset(p, 0, sizeof(*p));
        snprintf(p->path, sizeof(p->path), "%s/%s", path, e->d_name);
        // o mesmo arquivo pode aparecer por dois caminhos (ex: /mnt/usb0 e /mnt/usb0/pkg)
        bool dup = false;
        for (int i = 0; i < g_pkg_count; i++) if (!strcmp(g_pkgs[i].path, p->path)) dup = true;
        if (dup) continue;
        snprintf(p->file, sizeof(p->file), "%s", e->d_name);
        read_pkg(p->path, p);
        p->installed = p->title_id[0] && inst && inst(p->title_id);
        g_pkg_count++;
    }
    closedir(d);
}

static void scan_dlcs(const char* root, const char* title_id)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/user/addcont/%s", root, title_id);
    DIR* d = opendir(path);
    if (!d) return;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && g_dlc_count < DLC_MAX) {
        if (e->d_name[0] == '.') continue;
        DlcItem* it = &g_dlcs[g_dlc_count++];
        memset(it, 0, sizeof(*it));
        snprintf(it->title_id, sizeof(it->title_id), "%s", title_id);
        snprintf(it->label, sizeof(it->label), "%s", e->d_name);
        // nome do DLC: param.sfo dentro do ac.pkg, se existir
        PkgFile tmp;
        memset(&tmp, 0, sizeof(tmp));
        char ac[300];
        snprintf(ac, sizeof(ac), "%s/%s/ac.pkg", path, e->d_name);
        if (read_pkg(ac, &tmp) && tmp.title[0] && strcmp(tmp.title, tmp.file)) snprintf(it->name, sizeof(it->name), "%s", tmp.title);
        else snprintf(it->name, sizeof(it->name), "Conte\xC3\xBA" "do adicional %s", e->d_name);
    }
    closedir(d);
}

static void drive(const char* root, const char* name, const char* path)
{
    (void)root;
    if (g_drive_count >= DRIVE_MAX) return;
    Drive* d = &g_drives[g_drive_count];
    memset(d, 0, sizeof(*d));
    snprintf(d->name, sizeof(d->name), "%s", name);
    snprintf(d->path, sizeof(d->path), "%s", path);
    if (plat_disk(path, &d->total, &d->free)) { d->ok = true; g_drive_count++; }
    else if (!strcmp(path, "/user")) g_drive_count++;   // o interno sempre aparece (sem dados = "indisponivel")
}

void sysinfo_scan(const char* root, bool (*inst)(const char*))
{
    g_pkg_count = 0;
    for (int i = 0; PKG_DIRS[i]; i++) scan_dir(root, PKG_DIRS[i], inst);

    g_dlc_count = 0;
    char path[256];
    snprintf(path, sizeof(path), "%s/user/addcont", root);
    DIR* d = opendir(path);
    if (d) {
        struct dirent* e;
        while ((e = readdir(d)) != NULL) if (e->d_name[0] != '.') scan_dlcs(root, e->d_name);
        closedir(d);
    }

    g_drive_count = 0;
    drive(root, "Armazenamento interno", "/user");
    drive(root, "USB 1", "/mnt/usb0");
    drive(root, "USB 2", "/mnt/usb1");
    drive(root, "Armazenamento estendido", "/mnt/ext0");
}
