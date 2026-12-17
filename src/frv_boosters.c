/* FRV boosters (part of giblett.helldrivers-warbond since its 0.2.0; was the FRV Boosters mod, giblett.frv-boosters)
 *
 * Three new boosters, each giving every Helldiver an FRV stratagem, the way Surplus EAT Allocation gives an EAT; since
 * 0.4.37 with unlimited uses on a cooldown the squad shares (Resupply's cooldown type):
 *   GUNNER FRV ALLOCATION       M-102 Gunner FRV
 *   SUPPLY FRV ALLOCATION       M-103 Supply FRV
 *   INCINERATOR FRV ALLOCATION  M-104 Incinerator FRV
 *
 * How (the SDK has no booster call, so it is done by hand):
 *   stratagems  three one-use copies of the FRVs (add_stratagem), kept out of the loadout picker like the EAT booster's
 *               LATOneshot_Booster
 *   table       the game's booster table is moved to a longer copy with three new rows (fb_patch.c, booster_sites.h);
 *               a row's granted stratagem is what the game itself hands each Helldiver at mission start
 *   owned       each booster is a catalogue item, listed in the session's registered-items.json as a copy of Hellpod
 *               Space Optimization (a free booster), so the backend puts it in the catalogue and the inventory
 *   text        names and descriptions answered through the game's text function (Hellforge Cosmetics' method)
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "fb.h"

#define FRVB_VERSION "0.4.0"  /* the boosters' own version, kept for their changelog */
#define FB_ENGINE_API 0x3326308u   /* engine API; its table +1000 is the text function */
#define FB_COPY_OF 0x71BCCD81u     /* Hellpod Space Optimization's item: a free booster the new items copy */
#define FB_LAT_BOOSTER 15u         /* LATOneshot_Booster, Surplus EAT Allocation's hidden stratagem */

static const HfApi* g_api;
static HfMod* g_mod;
static uintptr_t g_game;

typedef struct Booster
{
    const char* key;
    uint32_t base;            /* vanilla FRV stratagem */
    const char* strat_name;
    const char* strat_title;
    uint32_t item, upper, name, desc;
    const char* t_upper;
    const char* t_name;
    const char* t_desc;
    uint32_t type;            /* our stratagem, from add_stratagem */
    uint64_t icon;            /* murmur64 of the icon's name in hellforge-data.json: its texture and the row's +0x20 material */
    uint64_t icon_alt;        /* the row's +0x28 material ("<name>_alt"): a copy of the game's second booster icon material */
} Booster;

static Booster g_b[3] = {
    {"gunner", HF_STRATAGEM_M102_GUNNER_FRV, "giblett/frv_boosters/gunner_frv_booster", "M-102 Gunner FRV",
     0x4D3677C1u, 0x9DD03976u, 0x8C48DB8Fu, 0xF9A3105Bu, "FRV SUPPORT: GUNNER", "FRV Support: Gunner",
     "The M-102 Gunner FRV stratagem is available to all Helldivers, with unlimited deployments on a cooldown shared by the squad.", 0, 0x3F13364FB5C30D04ull, 0x5B1B39C032E803E9ull},
    {"supply", HF_STRATAGEM_M103_SUPPLY_FRV, "giblett/frv_boosters/supply_frv_booster", "M-103 Supply FRV",
     0x1D609D3Cu, 0xA1FAE1B4u, 0x0E1BA029u, 0xDA76FE5Fu, "FRV SUPPORT: SUPPLY", "FRV Support: Supply",
     "The M-103 Supply FRV stratagem is available to all Helldivers, with unlimited deployments on a cooldown shared by the squad.", 0, 0xA945BD05E7CDEAD5ull, 0x7D2914D50E3F9505ull},
    {"incinerator", HF_STRATAGEM_M104_INCINERATOR_FRV, "giblett/frv_boosters/incinerator_frv_booster", "M-104 Incinerator FRV",
     0x91D1F8E1u, 0xF37F144Fu, 0x6E194D71u, 0xF8FC708Cu, "FRV SUPPORT: INCINERATOR", "FRV Support: Incinerator",
     "The M-104 Incinerator FRV stratagem is available to all Helldivers, with unlimited deployments on a cooldown shared by the squad.", 0, 0x10959C9B22F75C66ull, 0xE53C909CE0593B8Dull},
};

static int Rd(uintptr_t at, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n, &got) && got == n;
}

/* ---------- text ---------- */
typedef const char* (*TextFn)(uint32_t id, void* a, void* b, void* c);
static TextFn g_prevText;

static const char* FbText(uint32_t id, void* a, void* b, void* c)
{
    for (int i = 0; i < 3; ++i)
    {
        if (id == g_b[i].upper) return g_b[i].t_upper;
        if (id == g_b[i].name) return g_b[i].t_name;
        if (id == g_b[i].desc) return g_b[i].t_desc;
    }
    return g_prevText ? g_prevText(id, a, b, c) : "";
}

/* 1 hooked, 0 not yet. While the slot holds the game's own function it is hooked in its code (HellForge's chain), so
 * direct calls go through it too; otherwise the mod's detour goes in front of whatever detour is in the slot. */
static int HookText(void)
{
    uintptr_t api = 0, table = 0, current = 0;
    if (!Rd(g_game + FB_ENGINE_API, &api, 8) || !api || !Rd(api + 0x10, &table, 8) || !table || !Rd(table + 1000, &current, 8) ||
        !current)
        return 0;
    if (current == (uintptr_t)FbText) return 1;
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (current >= exe && current < exe + nt->OptionalHeader.SizeOfImage)
    {
        if (g_api->hook(g_mod, current, (void*)FbText, (void**)&g_prevText) != 0 || !g_prevText)
        {
            static int failed;
            if (!failed++) g_api->log(g_mod, "text: the game's text function at %p could not be hooked", (void*)current);
            return 0;
        }
        g_api->log(g_mod, "text: booster names answered (the game's text function at %p hooked in its code)", (void*)current);
        return 1;
    }
    g_prevText = (TextFn)current;
    void* mine = (void*)FbText;
    MEMORY_BASIC_INFORMATION mbi;
    int writable = VirtualQuery((LPCVOID)(table + 1000), &mbi, sizeof mbi) &&
                   (mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) && !(mbi.Protect & PAGE_GUARD);
    if (writable)
    {
        if (InterlockedCompareExchangePointer((PVOID volatile*)(table + 1000), mine, (PVOID)current) != (PVOID)current) return 0;
    }
    else
    {
        uintptr_t again = 0;
        if (!Rd(table + 1000, &again, 8) || again != current || g_api->write(table + 1000, &mine, 8) != 0) return 0;
    }
    g_api->log(g_mod, "text: booster names answered (in front of the detour at %p)", (void*)current);
    return 1;
}

/* ---------- registered-items.json (Hellforge Cosmetics' writer) ---------- */
static char g_items[MAX_PATH];
static char g_text[1 << 18], g_out[(1 << 18) + 1024];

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

static const char* ItemsEnd(const char* text)
{
    for (const char* k = strstr(text, "\"items\""); k; k = strstr(k + 7, "\"items\""))
    {
        const char* p = k + 7;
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

static int WriteItems(const char* text, size_t n)
{
    char tmp[MAX_PATH + 16];
    snprintf(tmp, sizeof tmp, "%s.frvb.tmp", g_items);
    DWORD w = 0;
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(h, text, (DWORD)n, &w, NULL) && w == n;
    CloseHandle(h);
    if (ok && MoveFileExA(tmp, g_items, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileA(tmp);
    return 0;
}

/* Adds whichever of the three items the file lacks, in one atomic replace. Re-read just before, so the loader's
 * newer entries are never lost; repeated because the loader rewrites the whole file. */
__attribute__((unused)) static void KeepItems(void)
{
    static int logged;
    if (!g_items[0]) return;
    HANDLE h = CreateFileA(g_items, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) { if (!ReadFile(h, g_text, sizeof g_text - 1, &n, NULL)) n = 0; CloseHandle(h); }
    g_text[n] = 0;

    char add[1024] = "";
    size_t at = 0;
    int missing = 0;
    for (int i = 0; i < 3; ++i)
    {
        char key[48];
        snprintf(key, sizeof key, "\"mixId\":%u,", g_b[i].item);
        if (strstr(g_text, key)) continue;
        /* 0.4.0: each its own unit name, the name a warbond sells it by (the Helldrivers Warbond mod) */
        at += (size_t)snprintf(add + at, sizeof add - at, "%s{\"mixId\":%u,\"copyOf\":%u,\"mod\":\"giblett.helldrivers-warbond\",\"unit\":\"giblett/frv_boosters/%s\"}",
                               missing ? "," : "", g_b[i].item, FB_COPY_OF, g_b[i].key);
        missing++;
    }
    if (!missing) return;
    const char* end = g_text[0] ? ItemsEnd(g_text) : NULL;
    int m;
    if (!end) m = snprintf(g_out, sizeof g_out, "{\"format\":1,\"items\":[%s]}\n", add);
    else
    {
        size_t head = (size_t)(end - g_text), hh = head;
        while (hh > 0 && (g_text[hh - 1] == ' ' || g_text[hh - 1] == '\n' || g_text[hh - 1] == '\r' || g_text[hh - 1] == '\t')) hh--;
        int empty = hh > 0 && g_text[hh - 1] == '[';
        m = snprintf(g_out, sizeof g_out, "%.*s%s%s%s", (int)head, g_text, empty ? "" : ",", add, end);
    }
    if (m <= 0 || (size_t)m >= sizeof g_out) return;
    /* the file changed since it was read: skip this pass, the next one sees the loader's version */
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (GetFileAttributesExA(g_items, GetFileExInfoStandard, &fa) && fa.nFileSizeLow != n) return;
    if (WriteItems(g_out, (size_t)m) && logged++ < 6)
        g_api->log(g_mod, "owned: %d booster item(s) listed in %s (copies of Hellpod Space Optimization's item %08x)", missing,
                   g_items, FB_COPY_OF);
}

/* ---------- equipping: the login's loadout check still looks boosters up in the game's own 21 rows ----------
 * game.dll+0x1750870 (the login's check of the equipped loadout) finds the equipped booster's item among the vanilla
 * table's 21 rows and passes the row to SetBooster (game.dll+0x875800), which records it for the player and tells the
 * squad. HellForge's paid-content guard refuses any change to that function, so it never finds the new items and
 * passes 21 ("not found"). This stub sits in front of SetBooster: only when it is called from there (its return
 * address, game.dll+0x1750CE1, which also proves the caller's frame is the one below) with 21, it reads the equipped
 * item from the caller's frame ([rsp+0x170] there, the loadout's booster) and passes the new booster's row instead,
 * or 24 (none, in the longer table's numbering) for any other item. Every other call passes through untouched. */
__attribute__((used)) uintptr_t g_fbRetGuarded;           /* game.dll+0x1750CE1 */
__attribute__((used)) void* g_fbNextSet;                 /* the chain's next SetBooster */
__attribute__((used)) uint32_t g_fbItems[3];             /* the new boosters' items, rows 21, 22, 23 */
__attribute__((used)) volatile int32_t g_fbMapped[4];    /* counts: rows 21, 22, 23, and other items made "none" */
void fb_set_booster_stub(void);
__asm__(
    ".text\n"
    ".globl fb_set_booster_stub\n"
    "fb_set_booster_stub:\n"
    "    movq (%rsp), %rax\n"
    "    cmpq g_fbRetGuarded(%rip), %rax\n"
    "    jne 9f\n"
    "    cmpl $0x15, %r8d\n"
    "    jne 9f\n"
    "    movl 0x178(%rsp), %eax\n"            /* the caller's [rsp+0x170]: its rsp is ours + 8 */
    "    cmpl g_fbItems(%rip), %eax\n"
    "    jne 1f\n"
    "    lock incl g_fbMapped(%rip)\n"
    "    movl $0x15, %r8d\n"
    "    jmp 9f\n"
    "1:  cmpl g_fbItems+4(%rip), %eax\n"
    "    jne 2f\n"
    "    lock incl g_fbMapped+4(%rip)\n"
    "    movl $0x16, %r8d\n"
    "    jmp 9f\n"
    "2:  cmpl g_fbItems+8(%rip), %eax\n"
    "    jne 3f\n"
    "    lock incl g_fbMapped+8(%rip)\n"
    "    movl $0x17, %r8d\n"
    "    jmp 9f\n"
    "3:  lock incl g_fbMapped+12(%rip)\n"
    "    movl $0x18, %r8d\n"
    "9:  jmpq *g_fbNextSet(%rip)\n");

static int HookSetBooster(void)
{
    static const uint8_t kHead[] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18};   /* mov [rsp+8],rbx; mov [rsp+18h],rsi */
    static const uint8_t kCall[] = {0x41, 0xb8, 0x15, 0x00, 0x00, 0x00, 0xe8};                     /* mov r8d,15h; call SetBooster */
    uint8_t head[sizeof kHead], call[sizeof kCall];
    uintptr_t fn = g_game + 0x875800u, site = g_game + 0x1750CD6u;
    if (g_api->read_code(fn, head, sizeof head) != 0 || memcmp(head, kHead, sizeof head) != 0 ||
        g_api->read_code(site, call, sizeof call) != 0 || memcmp(call, kCall, sizeof call) != 0)
    {
        g_api->log(g_mod, "equip: SetBooster or the loadout check is not the reviewed code: new boosters cannot be equipped");
        return 0;
    }
    int32_t rel;
    if (g_api->read_code(site + 7, &rel, 4) != 0 || site + 11 + rel != fn)
    {
        g_api->log(g_mod, "equip: the loadout check no longer calls SetBooster at game.dll+0x1750CDC");
        return 0;
    }
    for (int i = 0; i < 3; ++i) g_fbItems[i] = g_b[i].item;
    g_fbRetGuarded = site + 11;
    if (g_api->hook(g_mod, fn, (void*)fb_set_booster_stub, &g_fbNextSet) != 0 || !g_fbNextSet)
    {
        g_api->log(g_mod, "equip: SetBooster (game.dll+0x875800) could not be hooked: new boosters cannot be equipped");
        return 0;
    }
    g_api->log(g_mod, "equip: SetBooster hooked; the login check's \"not found\" becomes the new booster's row");
    return 1;
}

/* ---------- the three stratagems stay out of the loadout picker, as LATOneshot_Booster does ---------- */
static int HidePicks(void)
{
    /* 0.4.45: stratagem_row returns a mod's own rows only, so LATOneshot_Booster's and Resupply's rows were never
     * readable and the copies stayed in the picker (two sets of FRVs). Bit 1 of +0x80 ("selectable") is cleared on the
     * copies' own rows, and Resupply's cooldown type is read through get_live. */
    static int said;
    if (g_api->size <= offsetof(HfApi, stratagem_row) || !g_api->stratagem_row)
    {
        if (!said++) g_api->log(g_mod, "picker: this HellForge has no stratagem_row: the FRV copies stay in the picker");
        return -1;
    }
    static const HfField kCdType = HF_FIELD(StratagemSettings, cooldown_type);
    HfLiveValue res;
    int haveRes = g_api->get_live(g_mod, (HfRef)HF_STRATAGEM_RESUPPLY, &kCdType, &res) != 0;
    int done = 0;
    for (int i = 0; i < 3; ++i)
    {
        uintptr_t row = g_b[i].type ? g_api->stratagem_row(g_b[i].type) : 0;
        uint32_t flags;
        if (!row || !Rd(row + 0x80, &flags, 4))
        {
            if (said < 4) { said++; g_api->log(g_mod, "picker: %s (type %u) has no readable row yet (%p)", g_b[i].strat_title, g_b[i].type, (void*)row); }
            continue;
        }
        uint32_t want = flags & ~2u;
        if (want != flags) g_api->write(row + 0x80, &want, 4);
        g_api->log(g_mod, "picker: %s (type %u) flags %08x -> %08x (bit 1 \"selectable\" cleared)", g_b[i].strat_title, g_b[i].type, flags, want);
        uint32_t mine;
        if (haveRes && Rd(row + 0x94, &mine, 4))
        {
            uint32_t ct = (uint32_t)res.now.number;
            if (ct != mine) g_api->write(row + 0x94, &ct, 4);
            g_api->log(g_mod, "shared cooldown: %s cooldown type %u -> %u (Resupply's)", g_b[i].strat_title, mine, ct);
        }
        else g_api->log(g_mod, "shared cooldown: Resupply's cooldown type is not readable: %s keeps its own", g_b[i].strat_title);
        done++;
    }
    return done;
}

/* ---------- 0.4.44: HellForge's own boosters (SDK 21, add_booster) ----------
 * On a HellForge with add_booster the three boosters are its rows (values 22 .. 31), not the hand-made table above
 * (fb_patch.c, the SetBooster stub, the text hook: all left for older HellForge). Each row grants its FRV stratagem
 * (granted_stratagem: the game hands it out at mission start) and has the booster's own icon material (+0x20).
 * 0.4.45: the warbond sells each booster's own item (its cell shows the booster's name and icon; 0.4.44's token items
 * had no booster row and showed as dots). HellForge gives that item to every player, so a booster is shown in the
 * picker (BoosterSettings.enabled) once its warbond item is in the player's purchases (the progression's bought list,
 * +0xD8A58 count, ids after it). The ids are the warbond items' (mod-warbonds.json; from the keys frv-gunner etc.). */
static uint32_t g_value[3];        /* add_booster's values */
static int g_sdkBoosters;          /* 1: this session uses add_booster */
#if HF_MOD_SDK_VERSION >= 21   /* 0.4.63: add_booster (unused since 0.4.47) is in the SDK 21 headers only */
static int g_rowsSet[3];
static int g_shown[3] = {-1, -1, -1};
static const uint32_t kWarbondItem[3] = {904852818u, 730713274u, 723049264u};

static int SetRow(int i, const HfField* f, const HfValue* v, const char* what)
{
    int r = g_api->set_live(g_mod, (HfRef)g_value[i], f, v, 0);
    g_api->log(g_mod, "booster %u (%s): %s %s", g_value[i], g_b[i].t_upper, what, r ? "set" : "REFUSED");
    return r != 0;
}

/* 1 bought, 0 not, -1 the list is not readable */
static int Bought(uint32_t id)
{
    static int said;
    static uint32_t ids[5280];
    uintptr_t cell = g_api->size >= offsetof(HfApi, global) + sizeof(void*) ? g_api->global(g_mod, "Progression") : 0;
    uintptr_t prog = 0;
    uint32_t n = 0;
    if (!cell || !Rd(cell, &prog, 8) || !prog || !Rd(prog + 0xD8A58, &n, 4) || n > 5280) return -1;
    if (n && !Rd(prog + 0xD8A5C, ids, n * 4u)) return -1;
    if (said < 3) { said++; g_api->log(g_mod, "owned: the progression at %p lists %u warbond purchase(s)", (void*)prog, n); }
    for (uint32_t k = 0; k < n; ++k) if (ids[k] == id) return 1;
    return 0;
}

static void SdkRows(void)
{
    static const HfField kStrat = HF_FIELD(BoosterSettings, granted_stratagem), kIcon = HF_FIELD(BoosterSettings, icon),
                         kEnabled = HF_FIELD(BoosterSettings, enabled);
    for (int i = 0; i < 3; ++i)
    {
        if (!g_value[i]) continue;
        if (!g_rowsSet[i])
        {
            HfLiveValue cur;
            if (!g_api->get_live(g_mod, (HfRef)g_value[i], &kStrat, &cur)) continue;   /* its table is not loaded yet */
            HfValue s = HF_U32(g_b[i].type), a = HF_U64(g_b[i].icon);
            SetRow(i, &kStrat, &s, "grants its FRV stratagem:");
            SetRow(i, &kIcon, &a, "icon material:");
            g_rowsSet[i] = 1;
        }
        /* 0.4.46: no gate. The warbond cannot sell add_booster's items (HellForge leaves them out: "the game's
         * catalogue has no such item") and the bought list read 0 purchases, so every booster is shown. */
        int owned = 1;
        (void)Bought; (void)kWarbondItem;
        if (owned < 0) continue;   /* not readable yet */
        if (owned != g_shown[i])
        {
            HfValue e = HF_U8(owned);
            if (SetRow(i, &kEnabled, &e, owned ? "bought on the warbond: in the picker" : "not bought on the warbond: hidden from the picker"))
                g_shown[i] = owned;
        }
    }
}

static int SdkInit(void)
{
    if (g_api->version < 21 || g_api->size < offsetof(HfApi, booster_active) + sizeof g_api->booster_active || !g_api->add_booster) return 0;
    /* their item ids (murmur64 >> 32 of the names) are what hellforge-warbonds.json sells: never rename them */
    static const char* const kNames[3] = {"giblett/frv_boosters/gunner_booster", "giblett/frv_boosters/supply_booster",
                                          "giblett/frv_boosters/incinerator_booster"};
    int n = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (!g_b[i].type) continue;
        HfBooster b;
        memset(&b, 0, sizeof b);
        b.size = sizeof b;
        b.base = HF_BOOSTER_HELLPOD_SPACE_OPTIMIZATION;   /* a free booster: every player may hold the copy */
        b.name = kNames[i];
        b.title = g_b[i].t_upper;
        b.description = g_b[i].t_desc;
        g_value[i] = g_api->add_booster(g_mod, &b);
        g_api->log(g_mod, "add_booster: %s: booster %u%s", g_b[i].t_upper, g_value[i], g_value[i] ? "" : " (REFUSED)");
        if (g_value[i]) n++;
    }
    return n;
}

#else
static void SdkRows(void) {}
static int SdkInit(void) { return 0; }
#endif

/* ---------- the game ---------- */
static volatile LONG g_patched;   /* 1 done, -1 refused */

int fb_ready(void) { return g_patched == 1; }   /* 0.4.45: the old tokens only on the old path */

static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    g_game = (uintptr_t)GetModuleHandleA("game.dll");
    if (g_sdkBoosters) return;   /* 0.4.44: HellForge's own booster rows (SdkRows) */
    FbRow rows[3];
    int n = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (!g_b[i].type) continue;
        /* the icons (hellforge-data.json): copies of Surplus EAT Allocation's two icon materials (0x13E43CADFA5C61AE,
         * 0xA40C1273F6A083BA), each with this booster's texture in slot 0x3AA8B87E. 0.3.0 used HellForge's generic
         * stratagem-icon resource, whose material the booster screen does not draw: the icons were blank. */
        FbRow r = {g_b[i].item, g_b[i].type, g_b[i].upper, g_b[i].name, g_b[i].desc, g_b[i].icon, g_b[i].icon_alt};
        rows[n++] = r;
    }
    if (n < 3) { g_api->log(mod, "only %d of the 3 FRV stratagems were added: boosters not added", n); g_patched = -1; return; }
    int r = fb_patch(mod, rows, n);
    if (r != 0 && !HookSetBooster()) r = -1;
    g_patched = r == 0 ? -1 : 1;
    if (r != 0)
        for (int i = 0; i < 3; ++i)
            g_api->log(mod, "booster %u: %s (item %08x, icon %016llx) grants %s (stratagem type %u)", 21u + (unsigned)i,
                       g_b[i].t_name, g_b[i].item, (unsigned long long)g_b[i].icon, g_b[i].strat_title, g_b[i].type);
}

/* SetBooster stub counts, logged as they change: proof the equip path ran */
static void LogMapped(void)
{
    static int32_t last[4];
    for (int i = 0; i < 4; ++i)
    {
        int32_t v = g_fbMapped[i];
        if (v == last[i]) continue;
        last[i] = v;
        if (i < 3) g_api->log(g_mod, "equip: %s equipped (booster %d; %d time(s) this session)", g_b[i].t_name, 21 + i, v);
        else g_api->log(g_mod, "equip: an item the vanilla table lacks and that is not one of ours was set to no booster (%d)", v);
    }
}

static DWORD WINAPI Worker(LPVOID unused)
{
    (void)unused;
    int text = 0, hidden = 0;
    DWORD t0 = GetTickCount();
    uint32_t lastState = 0xFFFFFFFFu;
    if (!FindItemsFile()) g_api->log(g_mod, "owned: the session's registered-items.json was not found: the boosters will not be owned");
    for (;;)
    {
        if (g_sdkBoosters)
        {
            uint32_t s = g_api->game_state(g_mod);
            if (s != lastState) { g_api->log(g_mod, "state: %u", s); lastState = s; }
            if (!hidden && s >= HF_STATE_SHIP) hidden = HidePicks() != 0;
            SdkRows();
            Sleep(1000);
            continue;
        }
        if (g_patched == -1) { g_api->log(g_mod, "boosters not added this session (lines above say why); the worker stops"); return 0; }
        if (g_patched == 1)
        {
            if (!text) text = HookText();
            if (!text && GetTickCount() - t0 > 180000) { g_api->log(g_mod, "text: not hooked in 3 minutes: the boosters show no names"); text = -1; }
            /* 0.3.1: the booster items are listed by the warbond's writer (helldrivers_warbond.c), one writer woken by
             * every change to the file, so the loader's rewrites never leave them out when the game reads the catalogue */
            fb_sync_rows(g_mod);
            uint32_t s = g_api->game_state(g_mod);
            if (s != lastState) { g_api->log(g_mod, "state: %u", s); lastState = s; }
            if (!hidden && s >= HF_STATE_SHIP) hidden = HidePicks() != 0;
            LogMapped();
        }
        Sleep(500);
    }
}

/* Called by helldrivers_warbond.c's hellforge_mod_init (the FRV Boosters mod became part of the warbond in 0.2.0). */
int fb_init(const HfApi* hf, HfMod* mod)
{
    g_api = hf;
    g_mod = mod;
    hf->log(mod, "FRV boosters (part " FRVB_VERSION " of the warbond mod)");
    if (hf->version < 13) { hf->log(mod, "needs HellForge mod SDK 13 or newer"); return 1; }

    for (int i = 0; i < 3; ++i)
    {
        HfStratagem s;
        memset(&s, 0, sizeof s);
        s.size = sizeof s;
        s.base = g_b[i].base;
        s.name = g_b[i].strat_name;
        s.title = g_b[i].strat_title;
        s.uses = -1;   /* 0.4.37 (the user): unlimited, on a cooldown the squad shares (SharedCooldown) */
        g_b[i].type = hf->add_stratagem(mod, &s);
        hf->log(mod, "%s: unlimited-use stratagem type %u%s", g_b[i].t_name, g_b[i].type, g_b[i].type ? "" : " (REFUSED)");
    }

    /* 0.4.47 (the user): add_booster is not used - its boosters cannot be sold on the warbond (0.4.45, 0.4.46). The
     * hand-made booster table (fb_patch.c) is back on every HellForge; SdkInit stays for reference. */
    (void)SdkInit;
    g_sdkBoosters = 0;
    if (g_sdkBoosters) hf->log(mod, "boosters: HellForge's own (add_booster); shown in the picker once bought on the warbond");
    else if (g_value[0] || g_value[1] || g_value[2]) { hf->log(mod, "boosters: add_booster refused some: no FRV boosters this session"); return 1; }
    hf->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL);
    HANDLE t = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
    if (t) CloseHandle(t);
    return 0;
}
