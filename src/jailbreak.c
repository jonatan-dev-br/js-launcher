// Jailbreak via GoldHEN (syscall 500).
// A struct e os comandos seguem o GoldHEN Plugins SDK (MIT):
// https://github.com/GoldHEN/GoldHEN_Plugins_SDK
#include "jailbreak.h"

#include <stdint.h>
#include <string.h>

#define GOLDHEN_SYSCALL            500
#define GOLDHEN_SDK_CMD_JAILBREAK    2
#define GOLDHEN_SDK_CMD_UNJAILBREAK  3

struct jailbreak_backup {
    uint32_t cr_uid;
    uint32_t cr_ruid;
    uint32_t cr_rgid;
    uint32_t cr_groups;
    uint64_t cr_paid;
    uint64_t cr_caps[2];
    void*    cr_prison;
    void*    fd_cdir;
    void*    fd_jdir;
    void*    fd_rdir;
};

static struct jailbreak_backup g_backup;
static bool g_jailbroken = false;

static int64_t goldhen_cmd(uint64_t cmd, void* data)
{
    int64_t ret;
    __asm__ volatile(
        "syscall"
        : "=a"(ret)
        : "a"((uint64_t)GOLDHEN_SYSCALL), "D"(cmd), "S"(data)
        : "rcx", "r11", "memory");
    return ret;
}

bool jb_enter(void)
{
    if (g_jailbroken)
        return true;

    memset(&g_backup, 0, sizeof(g_backup));
    g_jailbroken = (goldhen_cmd(GOLDHEN_SDK_CMD_JAILBREAK, &g_backup) == 0);
    return g_jailbroken;
}

void jb_leave(void)
{
    if (!g_jailbroken)
        return;

    goldhen_cmd(GOLDHEN_SDK_CMD_UNJAILBREAK, &g_backup);
    g_jailbroken = false;
}
