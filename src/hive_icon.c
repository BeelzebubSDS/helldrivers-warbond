/* BE-3 Hive: its HUD icon (0.4.42; the user: it showed the G-16 Impact's).
 *
 * A grenade's encyclopedia record names its HUD icon at +0x30: for the G-16 that is 897F70D97E28705F, which is not a
 * sprite of the weapons' silhouette atlas (0.4.39 .. 0.4.41 looked for one and found it only in resource tables) but a
 * material of its own: hellforge-data.json copies it as giblett/helldrivers/be3_hive/hud_icon with the user's icon
 * (data-src/hive_hud_silhouette.png) in its texture slot 0x3AA8B87E, in the icons archive 007e093ca718ca1a. Here the
 * Hive's record - the address HellForge's self-check logs ("name record ..."), its text ids checked - is made to name
 * that material, again at each change of game state (the records are remade). */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define OWN_ICON 0xAB28DE881764F635ull   /* murmur64("giblett/helldrivers/be3_hive/hud_icon") */

static const HfApi* g_ih;
static HfMod* g_im;

static int ReadSelf(uintptr_t p, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)p, out, n, &got) && got == n;
}

/* the Hive's encyclopedia record, from HellForge's self-check line in this mod's log */
static uintptr_t HiveRecord(void)
{
    char path[MAX_PATH], line[512];
    const char* folder = g_ih->size > offsetof(HfApi, logs_folder) && g_ih->logs_folder ? g_ih->logs_folder(g_im) : NULL;
    if (!folder) return 0;
    snprintf(path, sizeof path, "%s\\mod-%s.log", folder, g_ih->mod_id(g_im));
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    unsigned long long at = 0;
    unsigned ids[4] = {0};
    while (fgets(line, sizeof line, f))
    {
        const char* p = strstr(line, "self-check (armory built): name record ");
        unsigned long long a;
        unsigned i0, i1, i2, i3;
        if (p && strstr(line, "\"HIVE\"") && sscanf(p, "self-check (armory built): name record %llx ids %x %x %x %x", &a, &i0, &i1, &i2, &i3) == 5)
        { at = a; ids[0] = i0; ids[1] = i1; ids[2] = i2; ids[3] = i3; }
    }
    fclose(f);
    uint32_t rec[14];
    if (!at || !ReadSelf((uintptr_t)at, rec, sizeof rec)) return 0;
    if (rec[0] != ids[0] || rec[2] != ids[1] || rec[5] != ids[2] || rec[9] != ids[3]) return 0;
    return (uintptr_t)at;
}

static int Apply(void)
{
    uintptr_t rec = HiveRecord();
    uint64_t named = 0, own = OWN_ICON;
    if (!rec || !ReadSelf(rec + 0x30, &named, 8) || !named) return 0;
    if (named == OWN_ICON) return 1;
    int r = g_ih->write(rec + 0x30, &own, 8);
    g_ih->log(g_im, "hud: the Hive's record %p named icon %016llx (the G-16's), now its own %016llx%s", (void*)rec, (unsigned long long)named,
              (unsigned long long)OWN_ICON, r == 0 ? "" : " - the write was REFUSED");
    return r == 0;
}

static DWORD WINAPI Run(LPVOID unused)
{
    (void)unused;
    uint32_t last = 0xFFFFFFFFu;
    int done = 0, tries = 0;
    Sleep(5000);
    for (;;)
    {
        uint32_t state = g_ih->game_state(g_im);
        if (state != last) { last = state; done = 0; tries = 0; }
        if (!done && (Apply() || ++tries >= 40)) done = 1;
        Sleep(1500);
    }
    return 0;
}

void hive_icon_start(const HfApi* hf, HfMod* mod)
{
    static int started;
    if (started) return;
    started = 1;
    g_ih = hf;
    g_im = mod;
    HANDLE t = CreateThread(NULL, 0, Run, NULL, 0, NULL);
    if (t) CloseHandle(t);
    hf->log(mod, "hud: on: the Hive's own icon material (%016llx)", (unsigned long long)OWN_ICON);
}
