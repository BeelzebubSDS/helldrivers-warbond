/* FRV Boosters: the booster table, moved to a longer copy.
 *
 * The game keeps its boosters in a fixed table in game.dll's data (BoosterSettings, +0x32FDA90, 21 rows of 56 bytes,
 * row 0 "No Booster"), with nothing spare after it. Every place the game reaches that table or bounds a booster index
 * by its row count is listed in booster_sites.h (generated from a memory image of build 25480438). This file:
 *   1. checks the table and every listed instruction byte for byte (all of them, before writing any),
 *   2. makes a copy of the table with room for FB_ROWS rows within 2 GB of game.dll (rip-relative reach),
 *   3. re-aims every reference at the copy and raises every bound from 21 to 24 (ids 1..20 checks to 1..23).
 * Nothing is written unless every check passes; the log says which one failed.
 * The vanilla table stays where it is: a few places read single rows' tuning values directly from it, and HellForge's
 * own BoosterSettings edits land there, so rows 0..20 are copied across whenever they change (fb_sync_rows). */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "booster_sites.h"
#include "fb.h"

static uint8_t* g_table;      /* the copy: FB_ROWS rows */
static uintptr_t g_base;

uint8_t* fb_table(void) { return g_table; }

static int Rd(uintptr_t at, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n, &got) && got == n;
}

/* A block within reach of every patched instruction (they are all within 0x1A00000 of game.dll, and disp32 reaches
 * +-2 GB): the free region nearest game.dll, searched below it first, then above it, up to 1.75 GB away.
 * 0.2.0 searched only above it, where the system DLLs and Windows' own reservations sit, and found nothing. */
#define FB_REACH 0x70000000u
static uint8_t* TryFree(uintptr_t lo, uintptr_t hi, size_t size, int fromTop)
{
    /* lo..hi is a free region: a 64 KiB-aligned block inside it */
    uintptr_t a = fromTop ? ((hi - 0x10000u) & ~(uintptr_t)0xFFFFu) : ((lo + 0xFFFFu) & ~(uintptr_t)0xFFFFu);
    if (a < lo || a + 0x10000u > hi) return NULL;
    return (uint8_t*)VirtualAlloc((LPVOID)a, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}
static uint8_t* AllocNear(HfMod* mod, uintptr_t base, uint32_t imageSize, size_t size)
{
    MEMORY_BASIC_INFORMATION mbi;
    int regions = 0, tries = 0;
    /* below: walk down region by region from just under the image */
    uintptr_t floor = base > FB_REACH ? base - FB_REACH : 0x10000u;
    for (uintptr_t at = base - 1; at > floor && regions < 100000; regions++)
    {
        if (!VirtualQuery((LPCVOID)at, &mbi, sizeof mbi)) break;
        uintptr_t lo = (uintptr_t)mbi.BaseAddress, hi = lo + mbi.RegionSize;
        if (mbi.State == MEM_FREE)
        {
            tries++;
            uint8_t* p = TryFree(lo < floor ? floor : lo, hi, size, 1);
            if (p) { HF_API(mod)->log(mod, "patch: table copy below game.dll at %p (%d regions looked at)", (void*)p, regions + 1); return p; }
        }
        if (lo <= floor) break;
        at = lo - 1;
    }
    /* above */
    uintptr_t ceil = base + FB_REACH;
    for (uintptr_t at = base + imageSize; at < ceil && regions < 200000; regions++)
    {
        if (!VirtualQuery((LPCVOID)at, &mbi, sizeof mbi)) break;
        uintptr_t lo = (uintptr_t)mbi.BaseAddress, hi = lo + mbi.RegionSize;
        if (mbi.State == MEM_FREE)
        {
            tries++;
            uint8_t* p = TryFree(lo, hi > ceil ? ceil : hi, size, 0);
            if (p) { HF_API(mod)->log(mod, "patch: table copy above game.dll at %p (%d regions looked at)", (void*)p, regions + 1); return p; }
        }
        at = hi;
    }
    HF_API(mod)->log(mod, "patch: no free block within %u MB of game.dll at %p (%d regions looked at, %d free ones tried, last error %lu)",
                     (unsigned)(FB_REACH >> 20), (void*)base, regions, tries, GetLastError());
    return NULL;
}

static int CheckBytes(HfMod* mod, const char* kind, uint32_t rva, uint8_t len, const uint8_t* want, const char* text)
{
    uint8_t now[16];
    if (!Rd(g_base + rva, now, len))
    {
        HF_API(mod)->log(mod, "patch: %s at game.dll+%X (%s) is not readable", kind, rva, text);
        return 0;
    }
    if (memcmp(now, want, len) != 0)
    {
        char a[64] = "", b[64] = "";
        for (int i = 0; i < len; ++i) { sprintf(a + i * 2, "%02x", want[i]); sprintf(b + i * 2, "%02x", now[i]); }
        HF_API(mod)->log(mod, "patch: %s at game.dll+%X (%s) differs: expected %s, found %s (another mod or HellForge changed it)",
                         kind, rva, text, a, b);
        return 0;
    }
    return 1;
}

int fb_patch(HfMod* mod, const FbRow* rows, int count)
{
    const HfApi* hf = HF_API(mod);
    if (g_table) return 1;
    g_base = (uintptr_t)GetModuleHandleA("game.dll");
    if (!g_base) { hf->log(mod, "patch: game.dll is not loaded"); return 0; }
    if (strcmp(hf->build_id(), "25480438") != 0)
    {
        hf->log(mod, "patch: game build %s is not 25480438, the build the site list was made from: boosters not added", hf->build_id());
        return 0;
    }
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)g_base;
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    uint32_t imageSize = nt->OptionalHeader.SizeOfImage;

    /* the table: the reviewed rows (No Booster's item, Surplus EAT Allocation's item and its granted LAT) */
    uint8_t vanilla[FB_TABLE_ROWS * FB_ROW];
    if (!Rd(g_base + FB_TABLE_RVA, vanilla, sizeof vanilla)) { hf->log(mod, "patch: the booster table is not readable"); return 0; }
    uint32_t item0, item20, grant20;
    memcpy(&item0, vanilla, 4);
    memcpy(&item20, vanilla + 20 * FB_ROW, 4);
    memcpy(&grant20, vanilla + 20 * FB_ROW + 4, 4);
    if (item0 != 0xA3BD6B87u || item20 != 0x485AAA8Au || grant20 != 15u)
    {
        hf->log(mod, "patch: the booster table is not the reviewed one (row 0 item %08x, row 20 item %08x grants %u): boosters not added",
                item0, item20, grant20);
        return 0;
    }

    /* every listed instruction, before anything is written */
    int bad = 0;
    for (size_t i = 0; i < sizeof kFbRipRefs / sizeof kFbRipRefs[0]; ++i)
        bad += !CheckBytes(mod, "table reference", kFbRipRefs[i].rva, kFbRipRefs[i].len, kFbRipRefs[i].bytes, kFbRipRefs[i].text);
    for (size_t i = 0; i < sizeof kFbBaseRefs / sizeof kFbBaseRefs[0]; ++i)
        bad += !CheckBytes(mod, "table reference", kFbBaseRefs[i].rva, kFbBaseRefs[i].len, kFbBaseRefs[i].bytes, kFbBaseRefs[i].text);
    for (size_t i = 0; i < sizeof kFbImms / sizeof kFbImms[0]; ++i)
        bad += !CheckBytes(mod, "booster bound", kFbImms[i].rva, kFbImms[i].len, kFbImms[i].bytes, kFbImms[i].text);
    if (bad)
    {
        hf->log(mod, "patch: %d of %u instructions are not the reviewed ones: nothing written, boosters not added", bad,
                (unsigned)(sizeof kFbRipRefs / sizeof kFbRipRefs[0] + sizeof kFbBaseRefs / sizeof kFbBaseRefs[0] + sizeof kFbImms / sizeof kFbImms[0]));
        return 0;
    }

    /* the copy, within reach */
    uint8_t* table = AllocNear(mod, g_base, imageSize, 0x1000);
    if (!table) { hf->log(mod, "patch: no memory within reach of game.dll for the longer table: boosters not added"); return 0; }
    /* every displacement must fit: base-relative ones from game.dll, rip-relative ones from each instruction */
    long long lo = (long long)((uintptr_t)table - g_base), hi = lo + FB_ROWS * FB_ROW;
    if (lo < -0x7E000000LL || hi > 0x7E000000LL)
    {
        hf->log(mod, "patch: the table copy at %p is out of reach of game.dll at %p", (void*)table, (void*)g_base);
        VirtualFree(table, 0, MEM_RELEASE);
        return 0;
    }
    memcpy(table, vanilla, sizeof vanilla);
    for (int i = 0; i < count && FB_TABLE_ROWS + i < FB_ROWS; ++i)
    {
        uint8_t* r = table + (FB_TABLE_ROWS + i) * FB_ROW;
        memcpy(r, vanilla + 20 * FB_ROW, FB_ROW);   /* Surplus EAT Allocation's row: a booster that grants a stratagem */
        memcpy(r + 0x00, &rows[i].item, 4);
        memcpy(r + 0x04, &rows[i].stratagem, 4);
        float one = 1.0f;
        memcpy(r + 0x08, &one, 4);
        memcpy(r + 0x10, &rows[i].text_upper, 4);
        memcpy(r + 0x14, &rows[i].text_name, 4);
        memcpy(r + 0x18, &rows[i].text_desc, 4);
        if (rows[i].icon_a) memcpy(r + 0x20, &rows[i].icon_a, 8);
        if (rows[i].icon_b) memcpy(r + 0x28, &rows[i].icon_b, 8);
    }

    /* the writes: references first (the copy holds the same rows 0..20), then the bounds */
    int written = 0, failed = 0;
    for (size_t i = 0; i < sizeof kFbRipRefs / sizeof kFbRipRefs[0]; ++i)
    {
        const FbRef* s = &kFbRipRefs[i];
        int32_t disp = (int32_t)((intptr_t)((uintptr_t)table + s->offset) - (intptr_t)(g_base + s->rva + s->len));
        if (hf->write(g_base + s->rva + s->disp_at, &disp, 4) == 0) written++; else failed++;
    }
    for (size_t i = 0; i < sizeof kFbBaseRefs / sizeof kFbBaseRefs[0]; ++i)
    {
        const FbRef* s = &kFbBaseRefs[i];
        int32_t disp = (int32_t)((uintptr_t)table + s->offset - g_base);
        if (hf->write(g_base + s->rva + s->disp_at, &disp, 4) == 0) written++; else failed++;
    }
    for (size_t i = 0; i < sizeof kFbImms / sizeof kFbImms[0]; ++i)
    {
        const FbImm* s = &kFbImms[i];
        if (hf->write(g_base + s->rva + s->imm_at, &s->new_value, s->imm_size) == 0) written++; else failed++;
    }
    g_table = table;
    hf->log(mod, "patch: booster table moved to %p (%u rows: the game's 21 and %d new), %d instructions changed%s", (void*)table,
            (unsigned)(FB_TABLE_ROWS + count), count, written, failed ? "; SOME WRITES FAILED (lines above)" : "");
    if (failed) hf->log(mod, "patch: %d writes were refused by HellForge", failed);
    return failed ? -1 : 1;
}

/* rows 0..20 follow the vanilla table (HellForge's stats edits and editors write there) */
void fb_sync_rows(HfMod* mod)
{
    static uint8_t last[FB_TABLE_ROWS * FB_ROW];
    if (!g_table) return;
    uint8_t now[FB_TABLE_ROWS * FB_ROW];
    if (!Rd(g_base + FB_TABLE_RVA, now, sizeof now)) return;
    if (memcmp(now, last, sizeof now) == 0) return;
    memcpy(last, now, sizeof now);
    if (memcmp(now, g_table, sizeof now) != 0)
    {
        memcpy(g_table, now, sizeof now);
        HF_API(mod)->log(mod, "sync: the game's booster rows changed (an edit): copied to the longer table");
    }
}
