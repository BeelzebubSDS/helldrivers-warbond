/* Helldrivers Warbond (giblett.helldrivers-warbond)
 *
 * The game's Helldrivers warbond (free to everyone on the live game), on a HellForge warbond (hellforge-warbonds.json).
 * Build 25480438 already holds its armour, helmets, capes, banners and the LAS-22 Shear, but none of them is in the
 * catalogue, so nobody can own them. This mod lists each in the session's registered-items.json as a copy of a catalogue
 * item of the same kind; the local backend then puts it in the catalogue, and the warbond sells it (an item a warbond
 * sells is not owned until it is bought). The three FRV boosters are this mod's own (frv_boosters.c, fb_patch.c: 0.2.0
 * merged the FRV Boosters mod in). The BE-3 Hive and the HELLDRIVER title come later.
 *
 * It also checks the six kits in the game's kit table once it is built and logs what each is (armour, helmet or cape,
 * and its name texts), so the log shows the warbond's labels are right. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"

#define HDW_VERSION "0.4.71"
void hive_tick(void);   /* hive.c: ends the missiles' homing rule after a burst */
int fb_ready(void);   /* frv_boosters.c: 1 once the booster table is moved and the boosters exist */
int hive_init(const HfApi* hf, HfMod* mod);   /* hive.c: the BE-3 Hive grenade */
int fb_init(const HfApi* hf, HfMod* mod);   /* frv_boosters.c: the three FRV boosters */
int shear_init(const HfApi* hf, HfMod* mod);   /* shear.c: the LAS-22 Shear's customise page (0.4.70) */
#define HDW_KITS 0x33264F8u       /* [game.dll + this]: the customization manager {rows, u32 count, u32 capacity, ...} */

static const HfApi* g_api;
static HfMod* g_mod;

/* the catalogue items they copy: a body armour, a helmet, a cape, a player card (Scope of Authority's templates) and
 * the LAS-5 Scythe for the Shear (Laser DMR's) */
#define T_ARMOR 2886393549u
#define T_HELMET 1332530540u
#define T_CAPE 3690580532u
#define T_CARD 1541157352u
#define T_SCYTHE 3866352840u
#define T_TITLE 436363760u      /* a catalogue title the backend copies (Hellforge Cosmetics' HFT_TEMPLATE) */

typedef struct Item
{
    uint32_t mix;          /* the game's own item */
    uint32_t copy_of;
    const char* unit;      /* the name hellforge-warbonds.json sells it by */
    int kind;              /* for kits: 0 armour, 1 helmet, 2 cape (checked against the kit table); -1 not a kit */
    const char* what;
} Item;

/* The armours are named by the Transmog catalogue (KDM-763 Pacesetter 1E28F118, KDM-73 Dragoon 1B8329AB). The other four
 * kits are the Cut Content Adder's Helldriver warbond keys, which it lists in pairs: each armour with one (its helmet),
 * then two on their own (the capes). The kit check (0.3.0's log) found BED85953 with Vector of Victory's names and
 * 144C1D6F with Podium of Prosperity's: 0.3.1 swaps their labels. */
static const Item kItems[] = {
    {0x1E28F118u, T_ARMOR, "giblett/helldrivers/kdm763_pacesetter_armor", 0, "KDM-763 Pacesetter armour"},
    {0x71E406E4u, T_HELMET, "giblett/helldrivers/kdm763_pacesetter_helmet", 1, "KDM-763 Pacesetter helmet"},
    {0x1B8329ABu, T_ARMOR, "giblett/helldrivers/kdm73_dragoon_armor", 0, "KDM-73 Dragoon armour"},
    {0xF5CB7633u, T_HELMET, "giblett/helldrivers/kdm73_dragoon_helmet", 1, "KDM-73 Dragoon helmet"},
    {0xBED85953u, T_CAPE, "giblett/helldrivers/vector_of_victory_cape", 2, "Vector of Victory cape"},
    {0x144C1D6Fu, T_CAPE, "giblett/helldrivers/podium_of_prosperity_cape", 2, "Podium of Prosperity cape"},
    {0x02817BBEu, T_CARD, "giblett/helldrivers/vector_of_victory_card", -1, "Vector of Victory banner (card row 82)"},
    {0x0AC2166Du, T_CARD, "giblett/helldrivers/podium_of_prosperity_card", -1, "Podium of Prosperity banner (card row 83)"},
    /* 0.4.29: back to the game's own LAS-22 Shear, unchanged (0.4.27/0.4.28's weapon copy crashed: in a mission, then on
     * its customise page). 0.4.70: still so; shear.c gives it its customise page */
    {0x7DE53646u, T_SCYTHE, "giblett/helldrivers/las22_shear", -1, "LAS-22 Shear"},
    /* 0.4.25: the cut HELLDRIVER title, title record 55 (its item D55385FB, its name in the game's own text) */
    {0xD55385FBu, T_TITLE, "giblett/helldrivers/helldriver_title", -1, "HELLDRIVER title (record 55)"},
};
#define N_ITEMS (sizeof kItems / sizeof kItems[0])

/* 0.4.70: the Shear's own heat sinks (shear.c), listed as attachments offered on it: the backend then gives each a
 * catalogue child under the Shear, owned whenever the Shear is. Each copies the entry of the Default weapon paint
 * (80FBE63D: free, on 48 weapons); only the catalogue entry is copied, the heat sinks are the game's. */
#define SHEAR_ITEM 0x7DE53646u
#define T_PAINT 0x80FBE63Du
static const uint32_t kSinks[3] = {0x5672E4B7u, 0x3D0687C6u, 0x53120A73u};   /* standard, extended, rapid */

static int Rd(uintptr_t at, void* out, size_t n)
{
    SIZE_T got = 0;
    return at && ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n, &got) && got == n;
}

/* ---------- registered-items.json (the writer Hellforge Cosmetics and FRV Boosters use) ---------- */
static char g_items[MAX_PATH];
static char g_text[1 << 18], g_mid[(1 << 18) + 4096], g_out[(1 << 18) + 8192];

static int FindItemsFile(void)
{
    char logs[MAX_PATH] = "";
    if (g_api->size > offsetof(HfApi, logs_folder) && g_api->logs_folder && g_api->logs_folder(g_mod))
        ExpandEnvironmentStringsA(g_api->logs_folder(g_mod), logs, sizeof logs);
    DWORD a = logs[0] ? GetFileAttributesA(logs) : INVALID_FILE_ATTRIBUTES;
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    snprintf(g_items, sizeof g_items, "%s\\registered-items.json", logs);
    return 1;
}

/* The closing bracket of the array under a key given with its quotes ("\"items\""), or NULL. */
static const char* ArrayEnd(const char* text, const char* quoted)
{
    size_t len = strlen(quoted);
    for (const char* k = strstr(text, quoted); k; k = strstr(k + len, quoted))
    {
        const char* p = k + len;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p++ != ':') continue;
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (*p != '[') continue;
        int depth = 0, str = 0;
        for (; *p; p++)
        {
            if (str) { if (*p == '\\' && p[1]) p++; else if (*p == '"') str = 0; continue; }
            if (*p == '"') str = 1;
            else if (*p == '[' || *p == '{') depth++;
            else if ((*p == ']' || *p == '}') && --depth == 0) return p;
        }
    }
    return NULL;
}

/* text with add put at the end of the array under quoted, in out; a file without that array gets one. 0 if no room. */
static int Splice(const char* text, const char* quoted, const char* add, char* out, size_t size)
{
    const char* end = ArrayEnd(text, quoted);
    int m;
    if (end)
    {
        size_t head = (size_t)(end - text), hh = head;
        while (hh > 0 && (text[hh - 1] == ' ' || text[hh - 1] == '\n' || text[hh - 1] == '\r' || text[hh - 1] == '\t')) hh--;
        int empty = hh > 0 && text[hh - 1] == '[';
        m = snprintf(out, size, "%.*s%s%s%s", (int)head, text, empty ? "" : ",", add, end);
    }
    else
    {
        const char* close = strrchr(text, '}');
        if (!close) m = snprintf(out, size, "{\"format\":1,%s:[%s]}\n", quoted, add);
        else m = snprintf(out, size, "%.*s,%s:[%s]%s", (int)(close - text), text, quoted, add, close);
    }
    return m > 0 && (size_t)m < size;
}

static int WriteItems(const char* text, size_t n)
{
    char tmp[MAX_PATH + 16];
    snprintf(tmp, sizeof tmp, "%s.hdw.tmp", g_items);
    DWORD w = 0;
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(h, text, (DWORD)n, &w, NULL) && w == n;
    CloseHandle(h);
    if (ok && MoveFileExA(tmp, g_items, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileA(tmp);
    return 0;
}

/* Adds whichever items the file lacks, in one atomic replace, re-read just before so the loader's newer entries are kept;
 * repeated because the loader rewrites the whole file each time mods register items. */
static void KeepItems(void)
{
    static int logged, failed;
    if (!g_items[0]) return;
    HANDLE h = CreateFileA(g_items, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, g_text, sizeof g_text - 1, &n, NULL)) n = 0; CloseHandle(h); }
    g_text[n] = 0;

    static char add[4096];
    size_t at = 0;
    int missing = 0;
    static const struct { uint32_t mix; const char* unit; } kBoosters[3] = {
        {0x4D3677C1u, "giblett/frv_boosters/gunner"}, {0x1D609D3Cu, "giblett/frv_boosters/supply"}, {0x91D1F8E1u, "giblett/frv_boosters/incinerator"}};
    if (fb_ready())
        for (int i = 0; i < 3; ++i)
        {
            char key[48];
            snprintf(key, sizeof key, "\"mixId\":%u,", kBoosters[i].mix);
            if (strstr(g_text, key)) continue;
            /* copies of Hellpod Space Optimization's item 71BCCD81, a free booster */
            at += (size_t)snprintf(add + at, sizeof add - at, "%s{\"mixId\":%u,\"copyOf\":%u,\"mod\":\"giblett.helldrivers-warbond\",\"unit\":\"%s\"}",
                                   missing ? "," : "", kBoosters[i].mix, 0x71BCCD81u, kBoosters[i].unit);
            missing++;
        }
    for (size_t i = 0; i < N_ITEMS; ++i)
    {
        char key[48];
        snprintf(key, sizeof key, "\"mixId\":%u,", kItems[i].mix);
        if (strstr(g_text, key)) continue;
        at += (size_t)snprintf(add + at, sizeof add - at, "%s{\"mixId\":%u,\"copyOf\":%u,\"mod\":\"giblett.helldrivers-warbond\",\"unit\":\"%s\"}",
                               missing ? "," : "", kItems[i].mix, kItems[i].copy_of, kItems[i].unit);
        missing++;
    }
    static char sinks[1024];
    size_t sat = 0;
    int nsinks = 0;
    for (int i = 0; i < 3; ++i)
    {
        char key[48];
        snprintf(key, sizeof key, "\"mixId\":%u,", kSinks[i]);
        if (strstr(g_text, key)) continue;
        sat += (size_t)snprintf(sinks + sat, sizeof sinks - sat, "%s{\"mixId\":%u,\"copyOf\":%u,\"mod\":\"giblett.helldrivers-warbond\",\"weapons\":[%u]}",
                                nsinks ? "," : "", kSinks[i], T_PAINT, SHEAR_ITEM);
        nsinks++;
    }
    if (!missing && !nsinks) return;
    const char* mid = g_text;
    int fits = 1;
    if (missing) { fits = Splice(g_text, "\"items\"", add, g_mid, sizeof g_mid); mid = g_mid; }
    if (fits && nsinks) fits = Splice(mid, "\"attachments\"", sinks, g_out, sizeof g_out);
    else if (fits) memcpy(g_out, g_mid, strlen(g_mid) + 1);
    if (!fits) { if (!failed++) g_api->log(g_mod, "owned: %s is too large to add to", g_items); return; }
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(g_items, GetFileExInfoStandard, &fa) && fa.nFileSizeLow != n) return;   /* changed since read */
    if (!WriteItems(g_out, strlen(g_out))) { if (!failed++) g_api->log(g_mod, "owned: %s could not be written (error %lu)", g_items, GetLastError()); return; }
    if (logged++ < 12) g_api->log(g_mod, "catalogue: %d item(s) and %d Shear heat sink(s) listed again in %s (the warbond sells them)", missing, nsinks, g_items);
}

/* ---------- the kit check: what the game's kit table says each of the six kits is ---------- */
static int CheckKits(uintptr_t game)
{
    static int done[N_ITEMS];
    uintptr_t man = 0, rows = 0;
    uint32_t count = 0;
    if (!Rd(game + HDW_KITS, &man, 8) || !man || !Rd(man, &rows, 8) || !rows || !Rd(man + 8, &count, 4) || count < 400 || count > 4096) return 0;
    static uintptr_t list[4096];
    if (!Rd(rows, list, count * 8u)) return 0;
    int left = 0;
    for (size_t i = 0; i < N_ITEMS; ++i)
    {
        if (kItems[i].kind < 0 || done[i]) continue;
        left++;
        for (uint32_t r = 0; r < count; ++r)
        {
            uint32_t head[6];
            uint64_t kind;
            if (!list[r] || !Rd(list[r], head, sizeof head) || head[0] != kItems[i].mix || !Rd(list[r] + 0x28, &kind, 8)) continue;
            static const char* kinds[] = {"armour", "helmet", "cape"};
            int ok = (int)kind == kItems[i].kind;
            g_api->log(g_mod, "kit %08x (row %u): %s, name texts %08x %08x %08x, description %08x: %s%s", kItems[i].mix, r,
                       kind < 3 ? kinds[kind] : "unknown kind", head[2], head[3], head[4], head[5], kItems[i].what,
                       ok ? " - as expected" : " - NOT what the warbond's label says (the item is still sold and owned; tell Claude)");
            done[i] = 1;
            left--;
            break;
        }
    }
    return left == 0;
}

static DWORD WINAPI Worker(LPVOID unused)
{
    (void)unused;
    if (!FindItemsFile()) { g_api->log(g_mod, "catalogue: the session's registered-items.json was not found: the warbond sells nothing"); return 0; }
    DWORD t0 = GetTickCount();
    int kits = 0;
    /* 0.3.1: woken by every change in the session folder, not once a second. HellForge's loader rewrites the whole file
     * (without this mod's entries) each time a mod registers items; 0.3.0's session had it do so at 14:46:58.41 (the
     * Hive), the game read the catalogue at 14:46:58.86 and the entries were back only at 14:46:59.33: every item of the
     * warbond was missing from the catalogue (white dots). */
    char dir[MAX_PATH];
    snprintf(dir, sizeof dir, "%s", g_items);
    char* slash = strrchr(dir, 0x5C);   /* the last backslash */
    if (slash) *slash = 0;
    HANDLE change = FindFirstChangeNotificationA(dir, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE);
    if (change == INVALID_HANDLE_VALUE) g_api->log(g_mod, "catalogue: no change notification for %s (error %lu): checking every 100 ms", dir, GetLastError());
    for (;;)
    {
        KeepItems();
        uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
        if (!kits && game) kits = CheckKits(game);
        if (!kits && GetTickCount() - t0 > 300000) { g_api->log(g_mod, "kits: not all six found in the kit table in 5 minutes"); kits = -1; }
        hive_tick();
        if (change != INVALID_HANDLE_VALUE) { WaitForSingleObject(change, 100); FindNextChangeNotification(change); }
        else Sleep(100);
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_api = hf;
    g_mod = mod;
    hf->log(mod, "Helldrivers Warbond " HDW_VERSION " on game build %s, SDK %u", hf->build_id(), hf->version);
    if (strcmp(hf->build_id(), "25480438") != 0) { hf->log(mod, "made for game build 25480438: nothing listed"); return 0; }
    for (size_t i = 0; i < N_ITEMS; ++i)
        hf->log(mod, "item %08x %s, as a copy of %u, sold as %s", kItems[i].mix, kItems[i].what, kItems[i].copy_of, kItems[i].unit);
    HANDLE t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    if (fb_init(hf, mod) != 0) hf->log(mod, "the FRV boosters are not added this session (the lines above say why); the rest of the warbond is");
    if (hive_init(hf, mod) != 0) hf->log(mod, "the BE-3 Hive is not added this session (the lines above say why)");
    if (shear_init(hf, mod) != 0) hf->log(mod, "the LAS-22 Shear has no customise page this session (the line above says why)");
    return 0;
}
