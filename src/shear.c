/* Helldrivers Warbond: the LAS-22 Shear's customise page (0.4.70). The game's own Shear, unchanged; no weapon copy.
 *
 * helldrivers_warbond.c registers the Shear (7DE53646) as a copy of the LAS-5 Scythe's catalogue item, so HellForge's
 * backend already serves it the Scythe's attachments under its own child ids and a mastery package of its own (AF7C5FB3:
 * 25 levels, the Scythe's prices, its level saved in the profile). The game never found that package, because the Shear's
 * WeaponCustomization record names D62DC83D, which this build does not have. So its page was empty. This file:
 *   record   names the package the backend serves (+0x12FC);
 *   mastery  (game.dll 0x11F4F00) hands the game a private copy of that package with the Scythe's three heat sinks taken
 *            out and the Shear's own three put in at level 1. The backend sells only the Scythe's ids at levels 13 and 22,
 *            so the Shear's cannot be bought: they are owned with the weapon (the "attachments" entries that
 *            helldrivers_warbond.c writes to registered-items.json);
 *   packages the Extended and Rapid heat sinks' packages are held for the session, so a teammate's shows its model.
 * The screen builder (0x1493770) leaves an empty card for a reward no attachment matches, and its sort then reads through
 * a null pointer. So a reward whose child is not in the catalogue is left out, and with anything unexpected the game is
 * told the Shear has no package, as before 0.4.70.
 * Nothing is freed: the game may hold a package until it closes. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hf_state_moves.h"

#define SHEAR 0x7DE53646u
#define SHEAR_ENTITY 0x7E3145A5BAA4B948ull
#define SHEAR_PACKAGE 0xAF7C5FB3u      /* the backend's id: the Scythe's 56219B65 re-hashed from the Scythe to the Shear */
#define GAME_PACKAGE 0xD62DC83Du       /* what the Shear's record names in this build: no such package */
#define PACKAGE_AT 0x12FCu
#define MASTERY_RVA 0x11F4F00u
#define ITEM_RVA 0x11F46F0u
#define CATALOGUE_RVA 0x347CEF8u
#define REQUEST_RVA 0x12FE350u         /* the game's package request (system, ids, count), as HellForge calls it */
#define PACKAGES_RVA 0x347CEB0u
#define LEVEL 0x848u
#define REWARD 12u
#define UNLOCK 48u

/* the Scythe's heat sinks, and the Shear's in their place: standard, extended, rapid */
static const uint32_t kScythe[3] = {0xF3D0DF39u, 0xF9D96D40u, 0x87770B73u};
static const uint32_t kShear[3] = {0x5672E4B7u, 0x3D0687C6u, 0x53120A73u};
static const uint64_t kPackages[2] = {0x1F0273265BF3875Eull, 0x0014A4BA255675BDull};   /* extended, rapid */

static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_game;
static volatile LONG g_entities;
static int g_state;                    /* 0 waiting, 1 in, -1 refused */
static float g_wait, g_check;
typedef uintptr_t (*MasteryFn)(uint32_t);
typedef uintptr_t (*ItemFn)(uint32_t);
typedef void (*RequestFn)(uintptr_t, const uint64_t*, uint32_t);
static MasteryFn g_next;
static uint8_t g_source[0x70];         /* the served package the copy was made from */
static uintptr_t g_copy;

#define R32(b, o) (*(const uint32_t*)((const uint8_t*)(b) + (o)))
#define R64(b, o) (*(const uint64_t*)((const uint8_t*)(b) + (o)))
static int Rd(uintptr_t p, void* out, size_t n) { return p && n && g_hf->read(p, out, n) == 0; }
static uint32_t Child(uint32_t a, uint32_t w)
{
    uint32_t k = a * 0x5BD1E995u;
    k ^= k >> 24;
    return k * 0x5BD1E995u ^ w * 0x5BD1E995u;
}

/* The catalogue's hierarchy rows (24 bytes: index, child id, item, distance to the parent), malloc'd; NULL if unread. */
static uint8_t* Rows(uint32_t* count)
{
    uintptr_t root = 0;
    uint32_t n = 0;
    if (hfsm_init(g_game) < 1 || !Rd(g_game + CATALOGUE_RVA, &root, 8) || !Rd(root + hfsm_cat(0x1CE0u), &n, 4) || !n || n > g_hfsmItems) return NULL;
    uint8_t* rows = (uint8_t*)malloc((size_t)n * 24);
    if (!rows || !Rd(root + hfsm_cat(0xB9CE4u), rows, (size_t)n * 24)) { free(rows); return NULL; }
    *count = n;
    return rows;
}
/* Whether the catalogue has a child of the Shear's by its id. */
static int Has(const uint8_t* rows, uint32_t n, uint32_t mix)
{
    for (uint32_t i = 0; i < n; i++)
    {
        const uint8_t* r = rows + (size_t)i * 24;
        uint32_t dist = R32(r, 12);
        if (R32(r, 4) == mix && dist && dist <= i && R32(r - (size_t)dist * 24, 8) == SHEAR) return 1;
    }
    return 0;
}

/* One level's rewards and unlocks, copied without the Scythe's heat sinks (and rewards the catalogue lacks). own: the
 * Shear's heat sinks to add as rewards. 0 when it cannot be read. */
static int Level(uint8_t* level, const uint8_t* rows, uint32_t n, const int* own, int* taken, int* missing)
{
    uint32_t rn = R32(level, 0x830), un = R32(level, 0x840), k = 0, u = 0;
    if (rn > 64 || un > 64) return 0;
    uint8_t* rewards = (uint8_t*)calloc(rn + 3, REWARD);
    uint8_t* unlocks = (uint8_t*)calloc(un + 1, UNLOCK);
    if (!rewards || !unlocks) { free(rewards); free(unlocks); return 0; }
    for (uint32_t i = 0; i < rn + un; i++)
    {
        int reward = i < rn;
        uint8_t e[UNLOCK];
        uintptr_t at = reward ? (uintptr_t)R64(level, 0x828) + i * REWARD : (uintptr_t)R64(level, 0x838) + (i - rn) * UNLOCK;
        if (!Rd(at, e, reward ? REWARD : UNLOCK)) { free(rewards); free(unlocks); return 0; }
        uint32_t mix = R32(e, reward ? 4 : 0);
        int sink = 0;
        for (int s = 0; s < 3; s++) if (mix == Child(kScythe[s], SHEAR)) sink = 1;
        if (sink) { ++*taken; continue; }
        if (!Has(rows, n, mix)) { ++*missing; continue; }
        if (reward) memcpy(rewards + (size_t)k++ * REWARD, e, REWARD);
        else memcpy(unlocks + (size_t)u++ * UNLOCK, e, UNLOCK);
    }
    for (int s = 0; own && s < 3; s++)
    {
        uint32_t r[3] = {1, Child(kShear[s], SHEAR), 1};
        if (own[s]) memcpy(rewards + (size_t)k++ * REWARD, r, REWARD);
    }
    uint64_t rp = (uint64_t)(uintptr_t)rewards, up = (uint64_t)(uintptr_t)unlocks;
    memcpy(level + 0x828, &rp, 8);
    memcpy(level + 0x830, &k, 4);
    memcpy(level + 0x838, &up, 8);
    memcpy(level + 0x840, &u, 4);
    return 1;
}

/* The Shear's package for the game: the private copy of the served one, made again when the game loads it anew. */
static uintptr_t Prepared(uintptr_t served)
{
    static int said;
    uint8_t root[0x70];
    if (!served || !Rd(served, root, sizeof root) || R32(root, 0) != SHEAR_PACKAGE) return 0;
    if (g_copy && !memcmp(root, g_source, sizeof root)) return g_copy;
    uint32_t count = R32(root, 0x68), n = 0;
    const char* why = NULL;
    uint8_t *lv = NULL, *rows = NULL, *out = NULL;
    int own[3] = {0}, sinks = 0, taken = 0, missing = 0, first = -1;
    if (!count || count > 64) why = "its level count is not the expected one";
    else if (!(lv = (uint8_t*)malloc((size_t)count * LEVEL)) || !(out = (uint8_t*)malloc(sizeof root)) ||
             !Rd((uintptr_t)R64(root, 0x60), lv, (size_t)count * LEVEL)) why = "its levels were not read";
    else if (!(rows = Rows(&n))) why = "the item catalogue was not read";
    for (uint32_t i = 0; !why && i < count; i++) if (R32(lv + i * LEVEL, 0) == 1) first = (int)i;
    if (!why && first < 0) why = "it has no level 1";
    for (int s = 0; !why && s < 3; s++)
    {
        own[s] = Has(rows, n, Child(kShear[s], SHEAR)) && ((ItemFn)(g_game + ITEM_RVA))(kShear[s]) != 0;
        sinks += own[s];
    }
    for (uint32_t i = 0; !why && i < count; i++)
        if (!Level(lv + i * LEVEL, rows, n, (int)i == first ? own : NULL, &taken, &missing)) why = "a level's rewards were not read";
    free(rows);
    if (why)
    {
        free(lv);
        free(out);
        if (said++ < 3) g_hf->log(g_mod, "shear: no customise page: %s", why);
        return 0;
    }
    uint64_t lp = (uint64_t)(uintptr_t)lv;
    memcpy(g_source, root, sizeof root);
    memcpy(root + 0x60, &lp, 8);
    memcpy(out, root, sizeof root);
    g_copy = (uintptr_t)out;
    if (said++ < 3)
        g_hf->log(g_mod, "shear: customise page: %u levels; %d of its own 3 heat sinks at level 1, %d of the Scythe's taken out%s", count, sinks,
                  taken, missing ? "; some attachments are not in the catalogue and are left out" : "");
    return g_copy;
}
static uintptr_t MasteryDetour(uint32_t weapon)
{
    uintptr_t served = g_next ? g_next(weapon) : 0;
    return weapon == SHEAR && g_state == 1 ? Prepared(served) : served;
}

/* The record names the backend's package. Checked again as the game runs: a data reload brings the game's record back. */
static int Record(void)
{
    static int said;
    uint32_t stride = 0, now = 0, want = SHEAR_PACKAGE;
    uintptr_t at = g_hf->component_record("WeaponCustomizationComponentData", SHEAR_ENTITY, &stride);
    if (!at || stride < PACKAGE_AT + 4 || !Rd(at + PACKAGE_AT, &now, 4)) return 0;
    if (now == want) return 1;
    if (now != GAME_PACKAGE)
    {
        if (!said++) g_hf->log(g_mod, "shear: its record names mastery package %08x, not the expected %08x: left as it is", now, GAME_PACKAGE);
        return 0;
    }
    return g_hf->write(at + PACKAGE_AT, &want, 4) == 0;
}

/* The heat sinks' packages, asked for once, on the game thread. The game's reference map has no overflow path, so
 * nothing is asked for with it three quarters full (HellForge's own rule). */
static void HoldPackages(void)
{
    uintptr_t system = 0, entries = 0;
    uint32_t capacity = 0, used = 0;
    if (!g_hf->code_matches(g_game + REQUEST_RVA, "45 85 C0 0F 84 75 01 00 00 41 56 41 57 48 83 EC 38 48 89 5C 24 50") ||
        !Rd(g_game + PACKAGES_RVA, &system, 8) || !Rd(system, &entries, 8) || !Rd(system + 8, &capacity, 4) || capacity < 16 || capacity > 65536)
    { g_hf->log(g_mod, "shear: the heat sinks' packages are not held (the package system is not the reviewed one)"); return; }
    uint8_t* map = (uint8_t*)malloc((size_t)capacity * 16);
    if (!map || !Rd(entries, map, (size_t)capacity * 16)) { free(map); g_hf->log(g_mod, "shear: the heat sinks' packages are not held (map unread)"); return; }
    for (uint32_t i = 0; i < capacity; i++) if (R64(map, (size_t)i * 16)) used++;
    free(map);
    if ((used + 2) * 4 >= capacity * 3) { g_hf->log(g_mod, "shear: the heat sinks' packages are not held (%u of %u places used)", used, capacity); return; }
    ((RequestFn)(g_game + REQUEST_RVA))(system, kPackages, 2);
    g_hf->log(g_mod, "shear: the Extended and Rapid heat sinks' packages are held for the session");
}

static void Install(void)
{
    g_state = -1;
    g_game = g_hf->module_base("game.dll", NULL);
    if (!g_game || !g_hf->code_matches(g_game + MASTERY_RVA, "48 83 EC 28 E8 57 2C FF FF 8B D0 48 8B 05") ||
        !g_hf->code_matches(g_game + ITEM_RVA, "48 89 5C 24 08 48 89 7C 24 10 8B 3D"))
    { g_hf->log(g_mod, "shear: no customise page: the armoury's code is not the reviewed one"); return; }
    /* the hook first: with the record alone the page would offer the Scythe's heat sinks */
    if (g_hf->hook_ex(g_mod, g_game + MASTERY_RVA, (void*)MasteryDetour, (void**)&g_next, 0) != 0 || !g_next)
    { g_hf->log(g_mod, "shear: no customise page: the mastery lookup could not be hooked"); return; }
    g_state = 1;
    if (!Record()) { g_hf->log(g_mod, "shear: no customise page: its customization record was not changed"); return; }
    if (!MasteryDetour(SHEAR)) g_hf->log(g_mod, "shear: mastery package %08x is not served yet: no customise page until it is", SHEAR_PACKAGE);
    HoldPackages();
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (g_state < 0 || !g_entities || g_hf->game_state(mod) != HF_STATE_SHIP) return;
    if (!(dt > 0 && dt < 10)) return;
    if (g_state == 1)
    {
        if ((g_check += dt) >= 2.0f) { g_check = 0; Record(); }
        return;
    }
    if ((g_wait += dt) >= 2.0f) Install();   /* 2 s on the ship: the login is over */
}
static void Ready(HfMod* mod, HfEvent event, void* user) { (void)mod; (void)event; (void)user; InterlockedExchange(&g_entities, 1); }

int shear_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->size <= offsetof(HfApi, code_matches) || !hf->hook_ex || !hf->code_matches) { hf->log(mod, "shear: no customise page: this HellForge is too old"); return 1; }
    if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "shear: no customise page: no game-thread callback"); return 1; }
    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    return 0;
}
