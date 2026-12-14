// Plataforma PS4 (OpenOrbis).
#include "platform.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <orbis/libkernel.h>
#include <orbis/Pad.h>
#include <orbis/Rtc.h>
#include <orbis/SystemService.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include "jailbreak.h"

#define REPEAT_DELAY_MS 350
#define REPEAT_RATE_MS   90
#define STICK_DEADZONE   48
#define REPEATABLE (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_L1 | BTN_R1)

static int32_t  g_user = -1;
static int32_t  g_pad = -1;
static uint32_t g_prev, g_hold_since, g_last_repeat;

bool plat_init(void)
{
    // Sem este modulo o FreeType trava com "unresolved NID".
    if (sceSysmoduleLoadModule(ORBIS_SYSMODULE_FREETYPE_OL) < 0)
        return false;
    OrbisUserServiceInitializeParams usp;
    usp.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    sceUserServiceInitialize(&usp);
    if (sceUserServiceGetForegroundUser(&g_user) < 0)
        sceUserServiceGetInitialUser(&g_user);
    if (scePadInit() != 0)
        return false;
    g_pad = scePadOpen(g_user, 0, 0, NULL);
    return g_pad >= 0;
}

void plat_hide_splash(void) { sceSystemServiceHideSplashScreen(); }
bool plat_jailbreak(void) { return jb_enter(); }

int plat_launch(const char* title_id)
{
    LncAppParam p;
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    p.user_id = (uint32_t)g_user;
    p.LaunchAppCheck_flag = LaunchApp_None;
    return sceLncUtilLaunchApp(title_id, NULL, &p);
}

static uint32_t stick_to_dpad(const OrbisPadData* d)
{
    uint32_t b = 0;
    int x = (int)d->leftStick.x - 128, y = (int)d->leftStick.y - 128;
    if (x < -STICK_DEADZONE) b |= BTN_LEFT;
    if (x >  STICK_DEADZONE) b |= BTN_RIGHT;
    if (y < -STICK_DEADZONE) b |= BTN_UP;
    if (y >  STICK_DEADZONE) b |= BTN_DOWN;
    return b;
}

uint32_t plat_buttons(uint32_t now)
{
    if (g_pad < 0) return 0;
    OrbisPadData d;
    if (scePadReadState(g_pad, &d) != 0 || !d.connected) return 0;
    uint32_t cur = d.buttons | stick_to_dpad(&d);
    uint32_t pressed = cur & ~g_prev;
    uint32_t held = cur & REPEATABLE;
    if (held && (held & g_prev) == held) {
        if (now - g_hold_since >= REPEAT_DELAY_MS && now - g_last_repeat >= REPEAT_RATE_MS) {
            pressed |= held;
            g_last_repeat = now;
        }
    } else {
        g_hold_since = g_last_repeat = now;
    }
    g_prev = cur;
    return pressed;
}

void plat_time(PlatTime* t)
{
    TimeTable tt;
    memset(&tt, 0, sizeof(tt));
    sceRtcGetCurrentClockLocalTime(&tt);
    t->year = tt.year; t->month = tt.month; t->day = tt.day;
    t->hour = tt.hour; t->minute = tt.minute;
}

const char* plat_asset(const char* rel)
{
    static char buf[4][256];
    static int i;
    i = (i + 1) & 3;
    snprintf(buf[i], sizeof(buf[i]), "/app0/%s", rel);
    return buf[i];
}

const char* plat_data_dir(void)
{
    mkdir("/data", 0777);
    mkdir("/data/JSLauncher", 0777);
    return "/data/JSLauncher";
}

const char* plat_apps_root(void) { return ""; }
bool plat_after_frame(void* window, uint32_t frame) { (void)window; (void)frame; return true; }

// statfs direto pelo kernel (syscall 396, struct statfs do FreeBSD 9 usado no PS4):
// f_bsize em +16, f_blocks em +32, f_bfree em +40, f_bavail em +48.
bool plat_disk(const char* path, long long* total, long long* avail)
{
    static uint64_t buf[128];
    memset(buf, 0, sizeof(buf));
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)396), "D"(path), "S"(buf) : "rcx", "r11", "memory");
    if (ret != 0) return false;
    uint64_t bsize = buf[2], blocks = buf[4];
    int64_t bavail = (int64_t)buf[6];
    if (bsize < 512 || bsize > (1u << 20) || blocks == 0 || bavail < 0 || (uint64_t)bavail > blocks) return false;
    long long t = (long long)(blocks * bsize), a = (long long)((uint64_t)bavail * bsize);
    if (t > (64LL << 40)) return false;   // mais de 64 TB: leitura errada
    *total = t; *avail = a;
    return true;
}
