#include "apps.h"

#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

// ---------------------------------------------------------------------------
// param.sfo
// ---------------------------------------------------------------------------

#pragma pack(push, 1)
typedef struct {
    uint32_t magic;        // "\0PSF"
    uint32_t version;
    uint32_t key_table;
    uint32_t data_table;
    uint32_t entries;
} SfoHeader;

typedef struct {
    uint16_t key_offset;
    uint16_t fmt;          // 0x0204 = texto UTF-8, 0x0404 = inteiro
    uint32_t len;
    uint32_t max_len;
    uint32_t data_offset;
} SfoEntry;
#pragma pack(pop)

#define SFO_MAGIC 0x46535000u
#define SFO_MAX_SIZE (64 * 1024)

bool sfo_get_string(const char* sfo_path, const char* key, char* out, int out_len)
{
    bool found = false;
    FILE* f = fopen(sfo_path, "rb");
    if (!f)
        return false;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size < (long)sizeof(SfoHeader) || size > SFO_MAX_SIZE) {
        fclose(f);
        return false;
    }

    uint8_t* buf = (uint8_t*)malloc((size_t)size);
    if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
        free(buf);
        fclose(f);
        return false;
    }
    fclose(f);

    SfoHeader* h = (SfoHeader*)buf;
    if (h->magic != SFO_MAGIC ||
        sizeof(SfoHeader) + (uint64_t)h->entries * sizeof(SfoEntry) > (uint64_t)size) {
        free(buf);
        return false;
    }

    SfoEntry* e = (SfoEntry*)(buf + sizeof(SfoHeader));
    for (uint32_t i = 0; i < h->entries; i++) {
        uint64_t key_pos  = (uint64_t)h->key_table + e[i].key_offset;
        uint64_t data_pos = (uint64_t)h->data_table + e[i].data_offset;
        if (key_pos >= (uint64_t)size || data_pos + e[i].len > (uint64_t)size)
            continue;

        const char* k = (const char*)(buf + key_pos);
        if (strncmp(k, key, (size_t)size - key_pos) != 0 || e[i].fmt != 0x0204)
            continue;

        int n = (int)e[i].len;
        if (n >= out_len)
            n = out_len - 1;
        memcpy(out, buf + data_pos, (size_t)n);
        out[n] = '\0';
        found = true;
        break;
    }

    free(buf);
    return found;
}

// ---------------------------------------------------------------------------
// Varredura dos apps
// ---------------------------------------------------------------------------

static bool looks_like_title_id(const char* s)
{
    // Formato padrao: 4 letras + 5 digitos (CUSA12345, BREW00090, ...)
    if (strlen(s) != 9)
        return false;
    for (int i = 0; i < 4; i++)
        if (!isupper((unsigned char)s[i]))
            return false;
    for (int i = 4; i < 9; i++)
        if (!isdigit((unsigned char)s[i]))
            return false;
    return true;
}

static bool file_exists(const char* path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int apps_scan(AppEntry* out, int max, const char* self_id, const char* root)
{
    int count = 0;
    char path[256];
    snprintf(path, sizeof(path), "%s/user/app", root);
    DIR* dir = opendir(path);
    if (!dir)
        return 0;

    struct dirent* d;
    while ((d = readdir(dir)) != NULL && count < max) {
        if (!looks_like_title_id(d->d_name))
            continue;
        if (self_id && strcmp(d->d_name, self_id) == 0)
            continue;

        AppEntry* a = &out[count];
        memset(a, 0, sizeof(*a));
        snprintf(a->title_id, sizeof(a->title_id), "%s", d->d_name);

        char sfo[256];
        snprintf(sfo, sizeof(sfo), "%s/system_data/priv/appmeta/%s/param.sfo", root, a->title_id);
        if (!sfo_get_string(sfo, "TITLE", a->title, sizeof(a->title)))
            snprintf(a->title, sizeof(a->title), "%s", a->title_id);

        snprintf(a->icon_path, sizeof(a->icon_path), "%s/user/appmeta/%s/icon0.png", root, a->title_id);
        if (!file_exists(a->icon_path))
            a->icon_path[0] = '\0';

        struct stat st;
        snprintf(path, sizeof(path), "%s/user/app/%s", root, a->title_id);
        a->mtime = stat(path, &st) == 0 ? (long)st.st_mtime : 0;

        if (!sfo_get_string(sfo, "APP_VER", a->version, sizeof(a->version)))
            snprintf(a->version, sizeof(a->version), "%s", "?");
        sfo_get_string(sfo, "CATEGORY", a->category, sizeof(a->category));
        snprintf(path, sizeof(path), "%s/user/patch/%s", root, a->title_id);
        a->has_patch = stat(path, &st) == 0;
        snprintf(path, sizeof(path), "%s/user/addcont/%s", root, a->title_id);
        DIR* ad = opendir(path);
        if (ad) {
            struct dirent* e;
            while ((e = readdir(ad)) != NULL)
                if (e->d_name[0] != '.') a->dlc_count++;
            closedir(ad);
        }

        count++;
    }

    closedir(dir);
    return count;
}

static int cmp_name(const void* a, const void* b)
{
    const AppEntry* x = (const AppEntry*)a;
    const AppEntry* y = (const AppEntry*)b;
    int r = strcasecmp(x->title, y->title);
    return r ? r : strcmp(x->title_id, y->title_id);
}

static int cmp_id(const void* a, const void* b)
{
    return strcmp(((const AppEntry*)a)->title_id, ((const AppEntry*)b)->title_id);
}

static int cmp_recent(const void* a, const void* b)
{
    long x = ((const AppEntry*)a)->mtime, y = ((const AppEntry*)b)->mtime;
    return x < y ? 1 : x > y ? -1 : cmp_name(a, b);
}

void apps_sort(AppEntry* apps, int count, SortMode mode)
{
    qsort(apps, (size_t)count, sizeof(AppEntry),
          mode == SORT_BY_NAME ? cmp_name : mode == SORT_BY_RECENT ? cmp_recent : cmp_id);
}
