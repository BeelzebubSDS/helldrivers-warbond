/* BE-3 Hive: a throwable that bursts where it lands and looses six W.A.S.P. missiles from a metre above the burst, three
 * to each side across the throw, each locked on to one of the nearest enemies.
 *
 *   grenade    a copy of the G-16 Impact (it bursts on contact) wearing the Meshy canister model (hellforge-data.json,
 *              package giblett/helldrivers/be3_hive), thrown with the Melta Mine's tumble and a 12 m launch curve
 *   its pop    an explosion type of its own (a smaller copy of the G-16's), set as its Explosive record's explosion, so
 *              HF_ON_EXPLOSION tells its bursts from every other
 *   missiles   0.3.8: the W.A.S.P.'s lock-on missile entity (14CC0DB942F6D7F2) spawned with the game's RequestEntitySpawn,
 *              its guidance target (the SeekingMissile manager's instance +0xC, an entity) set to an enemy, its engine on
 *              and launched (LockOn). 0.3.7 fired projectile 43, which is the W.A.S.P.'s artillery shot, not its missile;
 *              it is kept as the fallback when a spawn makes nothing.
 *   (0.3.7)    the W.A.S.P. Launcher's own shot (projectile 43), fired through the game's FireProjectile
 *              (game.dll+0x13A8F50) directly. hf->spawn_projectile is a checked wrapper of it that takes only the 94
 *              projectile types HellForge's references list, which the W.A.S.P.'s is not (0.3.3 - 0.3.6 tried copies, the
 *              P-33's and the Rocket Sentry's rockets, which the user did not want: they do not lock on). Its checks are
 *              kept here: the host, in a mission, the W.A.S.P.'s package held and resident, the projectile system running.
 *   lock-on    the W.A.S.P.'s missiles are seeking missiles (SeekingMissileComponentData on the missile entity
 *              14CC0DB942F6D7F2 or its function missile 1597AF7289E1BE93). Each one that spawns in the second after a
 *              burst is given a target point with the game's SetGuidanceTarget (game.dll+0x919940, as a silo remote's
 *              link does), but only if it is in the game's guidance map ([game.dll+0x3326BD8] +0x840); the point is the
 *              position of one of the six nearest live enemies, refreshed while they fly.
 *   enemies    entities spawned with an AiEnemy record (get_live on AiEnemyComponentData answers for them), dropped when
 *              killed; their positions from the game's transform table (the Strat Pack's laser tank: [game.dll+0x3326508]).
 *   direction  "across the throw": the burst point minus the thrower's position (the same table).
 *   flight     0.4.0: flown by the mod each frame (FlyMissiles): aim point = its enemy, its model follows, and it goes off
 *              as the W.A.S.P.'s missile impact within 2 m of its target (or after 6 s).
 *   pop        0.3.9: in the air near enemies: each thrown Hive is followed every frame; an enemy within 6 m pops it
 *              where it is (spawn_explosion of its pop, then RemoveEntity), else it pops on impact.
 * The log names every entity that spawns in the second after a burst (the first three bursts), so a session shows what
 * the W.A.S.P.'s shot really makes. */
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_rpcs.h"
void hive_icon_start(const HfApi* hf, HfMod* mod);   /* hive_icon.c */
#include "hive_components.h"

#define HIVE_UNIT "giblett/helldrivers/be3_hive"
#define G16_EXPLOSION 342u                     /* HF_EXPLOSION_G16_IMPACT_DETONATION */
#define WASP_PROJECTILE 43u                    /* the StA-X3 W.A.S.P. Launcher's (its ProjectileWeapon +0) */
#define WASP_PACKAGE 0x5795E99A988D10B7ull     /* its package (references.json) */
#define WASP_MISSILE 0x14CC0DB942F6D7F2ull     /* its missile entity */
#define WASP_FN_MISSILE 0x1597AF7289E1BE93ull  /* its function missile */
#define WASP_TRAIL 0xE9451DE605EE694Eull       /* missile_trail_small_01.particles, its trail */
#define HIVE_TRAIL 0xB0DE09DBB0D6F242ull       /* 0.4.55: the live game's Hive missile effect (data/5795e99a988d10b7.patch_0) */
#define HIVE_FLASH 0xA7C86CBBEFC68877ull       /* 0.4.57: the live Hive's other effect (a blob and a lens-flare ring: its flashing light) */
#define PARTICLES_TYPE 0xA8193123526FAD64ull   /* murmur64("particles") */
#define CAP_NODE 0x4128F3B6u                   /* IdString32 "arming_cap" (the live unit's bones) */
#define LIGHT_NODE 0xEF2C9A1Eu                 /* 0.4.66: IdString32 "hive_light" (the model's arming light joint) */
#define CAP_DELAY_MS 150u                      /* 0.4.57: the twist starts this long after the Hive is readied */
#define TARGET_RANGE 40.0f                     /* 0.4.54: the wiki's search radius, 40 m from the burst */
#define CATCH_MS 1500u                         /* how long after a burst its missiles are looked for */
#define TRACK_MS 8000u                         /* how long a missile's target point is kept up to date */
#define HIVE_THROW_M 11.0f   /* 0.4.54: the wiki: a short throw like the G-48 Giga Grenade's (its curve: 11 m) */
#define HIVE_CARRIED 4u       /* 0.4.54: the wiki: 4 carried, 4 at the start */
#define HIVE_FROM_SUPPLY 2u   /* 0.4.43: grenades a resupply gives (the wiki: 2) */
#define HIVE_FUSE_S 3.0f      /* 0.4.54: the Hive is on a fuse (the real game); the wiki gives no time, so 3 s */
/* 0.4.54: the wiki's stats (helldivers.wiki.gg/wiki/BE-3_Hive). The pop ("BE-3 HIVE E"): 100 damage, 1 / 2 / 2 m,
 * light armour (AP2), demolition 10, stagger 10, push 7. Each missile's blast ("MISSILE_P_E"): 400 damage, 2.5 / 5 /
 * 7.5 m, AP3, demolition 30, stagger 25, push 50; and its direct hit 150 at AP4, demolition 30, stagger 35, push 25. */
static uint32_t g_popDamage, g_missileBlast, g_missileDamage, g_missileHit, g_missileHitDamage;
/* 0.4.0: the Hive flies its missiles itself (0.3.9's log: spawned missiles climbed away, their aim point a far random one;
 * their entity's transform stayed at the spawn point, so the model and trail did not follow). Each frame, for each Hive
 * missile: its SeekingMissile instance's aim point (+0x0C, 3 floats) is its enemy's position, its entity transform takes
 * the instance's position (+0x18) and rotation (+0x24, a quaternion), and within MISSILE_FUSE of its target it goes off
 * as the W.A.S.P.'s own missile impact (explosion 373) and is removed. */
#define MISSILE_FUSE 2.0f
#define BIG_TURN 8.0f        /* 0.4.13: radians a second the mod turns a missile toward a tall target's middle */
/* 0.4.5: the Hive's own copy of the W.A.S.P. missile (add_entity, records of its own), so its flight can be tuned without
 * touching the W.A.S.P.'s: its speeds and acceleration are SPEED_SCALE of the W.A.S.P.'s and its turn rates TURN_SCALE
 * (0.4.4's test: the lock-on held, but the missiles flew too fast and turned too wide to land). */
#define SPEED_SCALE 0.20f   /* 0.4.7: 0.35 (preferred 35 m/s) was still a bit quick: now 20 m/s */
#define TURN_SCALE 3.0f
#define GUIDANCE_DELAY 0.45f  /* 0.4.8: seconds the missiles climb before they home */
#define LAUNCH_SPEED 8.0f     /* m/s at launch (the W.A.S.P.'s 10; 0.4.7's 20% made it 2) */
static uint64_t g_missileEnt;     /* the copy's resource (0: spawn the W.A.S.P.'s own) */
#define MISSILE_LIFE_MS 6000u
#define WASP_IMPACT 373u                       /* StA-X3 W.A.S.P. Launcher (impact) */

typedef void (*FireProjectileFn)(void* system, uint32_t type, const float* position, const float* direction, uint32_t entity,
                                 uint32_t zero, uint64_t zero2);
typedef void (*SetGuidanceTargetFn)(void* unused, uint32_t entity, const float* point);
typedef uint8_t (*IsValidTargetFn)(void* unused, uint32_t entity, void* info);
typedef uint32_t* (*RequestEntitySpawnFn)(uint32_t* out, uint64_t resource, void* spawn);
typedef void (*LaunchMissileFn)(void* missiles, uint32_t missile);
typedef void (*SetMissileEngineFn)(void* missiles, uint32_t missile, uint8_t on);

static const HfApi* g_api;
static HfMod* g_mod;
static uint32_t g_weapon, g_pop;
static uint64_t g_entity;
static uintptr_t g_game;
static FireProjectileFn g_fire;
static SetGuidanceTargetFn g_guide;
static IsValidTargetFn g_valid;
static uintptr_t g_projectiles;   /* the slot holding the projectile system */
static RequestEntitySpawnFn g_spawn;
static LaunchMissileFn g_launch;
static SetMissileEngineFn g_engine;
static uintptr_t g_missiles;      /* the slot holding the SeekingMissile manager */
typedef void (*RemoveEntityFn)(void* world, uint32_t entity);
static RemoveEntityFn g_remove;
static uintptr_t g_entities;      /* the slot holding the EntityManager */
/* 0.4.4: live positions and network ids. The table Where() reads (game.dll+0x3326508) is the UnitComponent manager; an
 * entity's record there holds its scene unit's handle somewhere, and UnitWorldPose(handle, 0) is the unit's live pose
 * (0.4.3's log: a thrown Hive's record kept the throw point for its whole flight). The handle's place in the record is
 * found once, at the first Hive grenade: the u32 that the engine's unit registry accepts as a live handle and whose pose
 * is where the record says. Every handle is checked against the registry before the engine is asked for its pose. */
typedef uint32_t (*EntityToNetworkFn)(uint32_t entity);
typedef const float* (*UnitWorldPoseFn)(uint32_t unit, int32_t node);
static EntityToNetworkFn g_toNet;
static UnitWorldPoseFn g_unitPose;
static uintptr_t g_units;         /* the slot holding the engine's UnitRegistry */
static int g_unitOff = -1;        /* where the unit handle is in a UnitComponent record; -1 not found yet, -2 not found */

/* 0.3.9: the proximity pop. Each thrown Hive (an entity of the Hive's own resource that this machine simulates) is
 * followed every frame; once it has flown PROX_ARM seconds, an enemy within PROX_RANGE of it pops it in the air: the
 * Hive's pop at its position (spawn_explosion, so HF_ON_EXPLOSION and the missiles follow as on impact) and the grenade
 * removed. With no enemy near it still pops where it lands. */
#define PROX_RANGE 6.0f   /* 0.4.41: the proximity fuse's reach (m), to the RL-77 Airburst's once its row is read */
#define PROX_ARM 0.25f
/* 0.4.10: the grenade entity exists from the moment it is readied in the hand (0.4.9's log: it popped in the hand), so
 * the pop is armed from the throw: the first frame it moves faster than THROW_SPEED; the floor is then estimated from
 * where it left the hand */
#define THROW_SPEED 10.0f    /* 0.4.13: only without a known Helldiver (running carried it past 8 m/s in 0.4.12) */
#define THROW_GAP 2.5f       /* 0.4.13: thrown once it is this far from the local Helldiver */
/* g_avatar: the local Helldiver (HF_ON_WEAPON), declared above */
#define REST_MS 300u       /* 0.4.24: the rest check's interval */
#define REST_MOVE 0.25f     /* and how little it moves in it to be at rest (m) */
#define TIMEOUT_MS 3000u    /* the latest it pops after the throw (0.4.27: 3 s, the user's fuse; was 6) */
static struct { uint32_t id; DWORD at; float lastZ; DWORD thrownAt; float last[3], releaseZ; int haveLast; int held; uint8_t was; DWORD restAt; float restRef[3]; int seenHeld; int capDone; } g_nades[16];
/* 0.4.23: the Melta Mine's hold. The game (game.dll 0x835C80) gives the Helldiver the Melta Mine's hold event
 * (ff9aedab) instead of the grenades' (d770d637) when the held explosive's ExplosiveManager instance (map +0x38, 64-byte
 * instances at +0x60) has byte +2 set (0.4.22's logs: the two holds differ only in that event and its pair). So while a
 * Hive is in the hand that byte is set, and put back the moment it is thrown. */
static int MapFind(const uint8_t* map, uint32_t entity, uint32_t* index);
static uintptr_t g_explosives;
static uintptr_t g_inventories;
typedef uint64_t (*HoldChooseFn)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static HoldChooseFn g_holdChoose;
static int IsHive(uint32_t entity);
static uint8_t* ExplosiveInstance(uint32_t entity);
/* 0.4.24: setting the byte from the tick did not change the hold (0.4.23), so the chooser (game.dll 0x835C80, its
 * second argument +8 the Helldiver) is hooked: it finds the explosive the Helldiver's inventory holds (InventoryManager
 * map +0x28, 0x30-byte records at +0x50, +0x10 the entity) as the game does, and when that is a Hive sets its byte +2
 * for the call and puts it back after */
static uint64_t HoldChooseHook(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
    uint8_t* xi = NULL;
    uint8_t was = 0;
    uint32_t held = 0;
    uint8_t* inv = g_inventories ? *(uint8_t* const*)g_inventories : NULL;
    if (inv && b)
    {
        uint32_t avatar = *(const uint32_t*)(b + 8), idx;
        if (MapFind(inv + 0x28, avatar, &idx))
        {
            const uint8_t* recs = *(const uint8_t* const*)(inv + 0x50);
            held = recs ? *(const uint32_t*)(recs + (size_t)idx * 0x30 + 0x10) : 0;
            if (held && IsHive(held) && (xi = ExplosiveInstance(held)) != NULL) { was = xi[2]; xi[2] = 1; }
        }
    }
    uint64_t r = g_holdChoose(a, b, c, d);
    if (xi) xi[2] = was;
    static volatile LONG told;
    if (InterlockedIncrement(&told) <= 12)
        g_api->log(g_mod, "hive: the hold chooser: the Helldiver's held explosive %u%s", held, xi ? " is a Hive: the Melta Mine's hold" : "");
    return r;
}
/* 0.4.27: the explosive the local Helldiver's inventory holds (as the hold chooser finds it), 0xFFFFFFFF when unknown */
static uint32_t g_avatar;
static uint32_t HeldExplosive(void)
{
    uint8_t* inv = g_inventories ? *(uint8_t* const*)g_inventories : NULL;
    uint32_t idx;
    if (!inv || !g_avatar || !MapFind(inv + 0x28, g_avatar, &idx)) return 0xFFFFFFFFu;
    const uint8_t* recs = *(const uint8_t* const*)(inv + 0x50);
    return recs ? *(const uint32_t*)(recs + (size_t)idx * 0x30 + 0x10) : 0xFFFFFFFFu;
}
/* 0.4.28: the hold, patched where the game decides it. game.dll 0x835E50..0x835E64 picks the hold event: the Melta
 * Mine's (ff9aedab) when the held explosive's instance byte +2 is set, the grenades' (d770d637) otherwise; r8d holds
 * the held explosive's entity there. Those 21 bytes become a jump to a stub that asks HoldIsHive(r8d) first: a Hive gets
 * the Melta Mine's event, anything else runs the game's own test unchanged. (0.4.23 .. 0.4.27 set the byte from the
 * mod's events and data, all too late or to no effect; HellForge's hook at 0x835C80, the middle of the function, came
 * back without an original.) */
static volatile LONG g_holdAsked, g_holdHive;
static int HoldIsHive(uint32_t entity)
{
    int r = IsHive(entity);
    InterlockedIncrement(&g_holdAsked);
    if (r) InterlockedIncrement(&g_holdHive);
    return r;
}
static void PatchHold(HfMod* mod)
{
    static int done;
    if (done++) return;
    size_t size = 0;
    uintptr_t base = g_api->module_base("game.dll", &size);
    uintptr_t at = base + 0x835E4Eu;
    if (!base || !g_api->code_matches(at, "8B C8 41 B8 AB ED 9A FF 48 8B 43 60 48 C1 E1 06 80 7C 01 02 00 74 06 41 B8 37 D6 70 D7"))
    {
        g_api->log(mod, "hive: the hold (game.dll+0x835E50) is not the reviewed code: not patched (the grenades' hold stays)");
        return;
    }
    uint8_t* cave = (uint8_t*)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!cave) { g_api->log(mod, "hive: the hold: no memory for the stub: not patched"); return; }
    uint8_t* c = cave;
#define B(...) do { const uint8_t b_[] = {__VA_ARGS__}; memcpy(c, b_, sizeof b_); c += sizeof b_; } while (0)
#define Q(v) do { uint64_t q_ = (uint64_t)(v); memcpy(c, &q_, 8); c += 8; } while (0)
    B(0x50, 0x51, 0x52, 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53);   /* push rax rcx rdx r8 r9 r10 r11 */
    B(0x55, 0x48, 0x89, 0xE5);                                              /* push rbp; mov rbp, rsp */
    B(0x48, 0x83, 0xE4, 0xF0, 0x48, 0x83, 0xEC, 0x20);                      /* and rsp, -16; sub rsp, 0x20 (aligned, shadow space) */
    B(0x44, 0x89, 0xC1);                                                    /* mov ecx, r8d */
    B(0x48, 0xB8); Q(HoldIsHive);                                           /* mov rax, HoldIsHive */
    B(0xFF, 0xD0);                                                          /* call rax */
    B(0x48, 0x89, 0xEC, 0x5D);                                              /* mov rsp, rbp; pop rbp */
    B(0x85, 0xC0);                                                          /* test eax, eax */
    B(0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58, 0x5A, 0x59, 0x58);   /* pop r11 r10 r9 r8 rdx rcx rax (flags kept) */
    B(0x41, 0xB8, 0xAB, 0xED, 0x9A, 0xFF);                                  /* mov r8d, 0xff9aedab (flags kept) */
    B(0x75, 0x2B);                                                          /* jnz hive (+43: past the game's test and both jumps) */
    B(0x48, 0x8B, 0x43, 0x60);                                              /* mov rax, [rbx+0x60] */
    B(0x48, 0xC1, 0xE1, 0x06);                                              /* shl rcx, 6 */
    B(0x80, 0x7C, 0x01, 0x02, 0x00);                                        /* cmp byte [rcx+rax+2], 0 */
    B(0x74, 0x0E);                                                          /* je default (+14) */
    B(0xFF, 0x25, 0, 0, 0, 0); Q(base + 0x835E6Bu);                         /* jmp the Melta Mine's hold: on */
    B(0xFF, 0x25, 0, 0, 0, 0); Q(base + 0x835E65u);                         /* default: jmp to the grenades' event */
    /* hive: */
    B(0xFF, 0x25, 0, 0, 0, 0); Q(base + 0x835E6Bu);
#undef B
#undef Q
    uint8_t patch[21];
    memset(patch, 0x90, sizeof patch);
    patch[0] = 0xFF; patch[1] = 0x25; memset(patch + 2, 0, 4);
    uint64_t dest = (uint64_t)(uintptr_t)cave;
    memcpy(patch + 6, &dest, 8);
    int r = g_api->write(base + 0x835E50u, patch, sizeof patch);
    g_api->log(mod, "hive: the hold: game.dll+0x835E50 %s (stub at %p, %u bytes): a Hive in the hand gets the Melta Mine's hold",
               r == 0 ? "patched" : "NOT patched (the write was refused)", (void*)cave, (unsigned)(c - cave));
}
static uint8_t* ExplosiveInstance(uint32_t entity)
{
    uint8_t* m = g_explosives ? *(uint8_t* const*)g_explosives : NULL;
    uint32_t idx;
    if (!m || !MapFind(m + 0x38, entity, &idx)) return NULL;
    uint8_t* recs = *(uint8_t* const*)(m + 0x60);
    return recs ? recs + (size_t)idx * 64 : NULL;
}
#define POP_ARM_MS 250u        /* 0.4.5: the pop is armed this long after the throw */
#define POP_HEIGHT 2.0f        /* and goes off below this height above the floor, falling */
#define FLOOR_NEAR 8.0f        /* an enemy this close sideways gives the floor's height */
#define HAND_HEIGHT 1.4f       /* the throw point above the thrower's feet */

/* 0.3.9: missile diagnostics: positions and the SeekingMissile instance of the first Hive volleys and of the first real
 * W.A.S.P. volleys (fire one in the same session), at 0.1, 0.6 and 1.5 s, to see what the launcher sets that a spawn lacks */
static struct { uint32_t id; DWORD at; uint8_t ours, step; } g_watch[48];
static void Tick(HfMod* mod, float dt, void* user);

/* ---------- the engine's entity hash maps ({keys at +0, u32 cap +8, empty +0xC, multiplier +0x10}, as the transform
 * table's at +0x40 and the guidance map at +0x840) ---------- */
static int MapFind(const uint8_t* map, uint32_t entity, uint32_t* index)
{
    uint32_t cap = *(const uint32_t*)(map + 8), empty = *(const uint32_t*)(map + 0xC), mul = *(const uint32_t*)(map + 0x10);
    const uint32_t* keys = *(const uint32_t* const*)map;
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys) return 0;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++)
    {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return 0;
        if (key == entity) { *index = keys[k * 2 + 1]; return *index != 0xFFFFFFFFu; }
    }
    return 0;
}

/* ---------- entity transforms (the Strat Pack's laser_tank.c, 0.3.7) ---------- */
static uintptr_t g_xformSlot;
static void XformInit(void)
{
    size_t size = 0;
    uintptr_t base = g_api->module_base("game.dll", &size);
    if (!base || !g_api->code_matches(base + 0x6AC1BCu, "48 8B 0D 45 A3 C7 02 41 8B D7 44 8B 51 50 44 8B 49 48") ||
        !g_api->code_matches(base + 0x6AC254u, "48 69 C8 08 03 00 00 48 8B 05 A6 A2 C7 02 48 8B 40 68 F2 0F 10 84 01 E0 02 00 00"))
    {
        g_api->log(g_mod, "hive: the transforms (game.dll+6AC1BC) are not as expected: no throw direction, no enemy positions");
        return;
    }
    g_xformSlot = base + 0x6AC1BCu + 7 + 0x2C7A345u;
}
/* an entity's position, or NULL */
static const float* Where(uint32_t entity)
{
    if (!g_xformSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_xformSlot;
    uint32_t idx;
    if (!t || !MapFind(t + 0x40, entity, &idx)) return NULL;
    uint8_t* recs = *(uint8_t* const*)(t + 0x68);
    return recs ? (const float*)(recs + (size_t)idx * 0x308 + 0x2B0) + 12 : NULL;
}
/* an entity's whole transform record (16 floats: [8..11] its rotation as a quaternion, [12..14] its position), writable */
static float* Xform(uint32_t entity)
{
    const float* p = Where(entity);
    return p ? (float*)p - 12 : NULL;
}
/* a live unit handle, as the registry has it: its index below the count, its generation byte equal, an object there */
static int LiveUnit(uint32_t h)
{
    uint8_t* reg = g_units ? *(uint8_t* const*)g_units : NULL;
    if (!reg || !h || h == 0xFFFFFFFFu) return 0;
    uint32_t idx = h & 0x3FFFFFu, count = *(const uint32_t*)(reg + 0x98);
    const uint8_t* gens = *(const uint8_t* const*)(reg + 0xA0);
    void* const* objs = *(void* const* const*)(reg + 0x88);
    return gens && objs && idx < count && count < (1u << 22) && gens[idx] == (uint8_t)(h >> 22) && objs[idx];
}
/* an entity's live position: its scene unit's world pose, else (no handle found) its record's */
/* 0.4.9: the unit through EntityDescriptor (+0xC its unit's index; 0.4.8 found no handle in the UnitComponent record):
 * the index as a live handle, else the index with the registry's generation for it */
typedef uint8_t* (*EntityDescriptorFn)(uint32_t entity);
static EntityDescriptorFn g_descOf;
static uint32_t UnitOf(uint32_t entity, uint32_t* raw)
{
    uint8_t* d = g_descOf ? g_descOf(entity) : NULL;
    if (!d) return 0;
    uint32_t u = *(const uint32_t*)(d + 0xC);
    if (raw) *raw = u;
    if (LiveUnit(u)) return u;
    uint8_t* reg = g_units ? *(uint8_t* const*)g_units : NULL;
    if (!reg) return 0;
    uint32_t idx = u & 0x3FFFFFu, count = *(const uint32_t*)(reg + 0x98);
    const uint8_t* gens = *(const uint8_t* const*)(reg + 0xA0);
    if (!gens || idx >= count || count >= (1u << 22)) return 0;
    uint32_t h = idx | ((uint32_t)gens[idx] << 22);
    return LiveUnit(h) ? h : 0;
}
static int LivePos(uint32_t entity, float* out)
{
    const float* p = Where(entity);
    if (!p) return 0;
    if (g_unitPose)
    {
        uint32_t h = UnitOf(entity, NULL);
        const float* m = h ? g_unitPose(h, 0) : NULL;
        if (m) { memcpy(out, m + 12, 3 * sizeof(float)); return 1; }
    }
    if (g_unitOff >= 0 && g_unitPose)
    {
        uint32_t h = *(const uint32_t*)((const uint8_t*)p - 48 - 0x2B0 + g_unitOff);
        if (LiveUnit(h))
        {
            const float* m = g_unitPose(h, 0);
            if (m) { memcpy(out, m + 12, 3 * sizeof(float)); return 1; }
        }
    }
    memcpy(out, p, 3 * sizeof(float));
    return 1;
}
/* 0.4.8: UnitWorldPose. HellForge does not offer it by name, and the engine's Unit table (exe+0x27C8F10, slot +0x90) is
 * still empty when the game has loaded (0.4.7's log), so the function is taken at its own address, exe+0x1FD220, when its
 * code starts as reviewed; the table's slot is used when filled. Tried again at each Hive grenade until found. */
static void ResolvePose(HfMod* mod)
{
    static const uint8_t kHead[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x63, 0xDA};
    static int tries;
    if (g_unitPose) return;
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    uintptr_t slot = *(const uintptr_t*)(exe + 0x27C8F10u + 0x90u), fn = exe + 0x1FD220u;
    int ok = (slot == 0 || slot == fn) && memcmp((const void*)fn, kHead, sizeof kHead) == 0;
    if (ok) g_unitPose = (UnitWorldPoseFn)fn;
    if (ok || tries++ < 3)
        g_api->log(mod, "hive: UnitWorldPose at helldivers2.exe+0x1FD220 (the table's slot %p): %s", (void*)slot,
                   ok ? "the reviewed function: used" : "NOT as reviewed: not used");
}
/* 0.4.57: the live Hive's arming: its `arming_cap` joint turns -81 degrees about its up axis over 0.65 s (clip
 * 0xC3C76086082FFF68 of unit 0xE979A7ADA13B26FD, played by its state machine on `arm`). The model's cap is its own mesh
 * on that joint (tools/make_real_hive_model.py); the mod turns it with the game's UnitSetLocalRotation, from the clip's
 * keys (rotation about z: the quaternion's z and w at each time). */
typedef uint8_t (*UnitHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*UnitNodeFn)(uint32_t unit, uint32_t name);
typedef void (*UnitSetLocalRotationFn)(uint32_t unit, int32_t node, const float* rotation);
typedef uint8_t (*CanGetResourceFn)(uint64_t type, uint64_t name);
static UnitHasNodeFn g_hasNode;
static UnitNodeFn g_node;
static UnitSetLocalRotationFn g_setRot;
typedef void (*UnitSetLocalScaleFn)(uint32_t unit, int32_t node, const float* scale);
static UnitSetLocalScaleFn g_setScale;
static CanGetResourceFn g_canGet;
static const float kCapKeys[][3] = {   /* seconds, z, w */
    {0.000f, 0.0f, 1.0f}, {0.040f, 0.0f, 1.0f}, {0.060f, -0.0205078f, 0.9997897f}, {0.081f, -0.1010742f, 0.9948789f},
    {0.101f, -0.2329102f, 0.9724982f}, {0.121f, -0.3837891f, 0.9234208f}, {0.142f, -0.5156250f, 0.8568144f},
    {0.162f, -0.6093750f, 0.7928821f}, {0.182f, -0.6474609f, 0.7620986f}, {0.203f, -0.6489258f, 0.7608517f}};
static int CapPose(float t, float* q)
{
    int n = (int)(sizeof kCapKeys / sizeof kCapKeys[0]), i = 0;
    while (i + 1 < n && kCapKeys[i + 1][0] <= t) i++;
    float z = kCapKeys[i][1], w = kCapKeys[i][2];
    if (i + 1 < n)
    {
        float a = (t - kCapKeys[i][0]) / (kCapKeys[i + 1][0] - kCapKeys[i][0]);
        z += (kCapKeys[i + 1][1] - z) * a; w += (kCapKeys[i + 1][2] - w) * a;
        float l = sqrtf(z * z + w * w); if (l > 0.0f) { z /= l; w /= l; }
    }
    q[0] = 0.0f; q[1] = 0.0f; q[2] = z; q[3] = w;
    return i + 1 >= n;
}
static uint32_t UnitOf(uint32_t entity, uint32_t* raw);
/* 0.4.66: HellForge 0.5 no longer offers UnitHasNode and UnitNode by name ("not a mapped function"), so the cap twist
 * did nothing there. They are the engine's Unit table's slots +0x6D0 and +0x6D8 (helldivers2.exe+0x27C8F10, as
 * UnitWorldPose's +0x90): a slot is used only when it holds the reviewed address. Tried at each Hive until found. */
static void* UnitTableFn(HfMod* mod, const char* name, uint32_t slot, uint32_t rva)
{
    void* f = (void*)g_api->function(mod, name);
    if (f) return f;
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    uintptr_t s = *(const uintptr_t*)(exe + 0x27C8F10u + slot);
    int ok = s && s == exe + rva;
    static int told;
    if (ok || told++ < 6)
        g_api->log(mod, "hive: %s from the engine's Unit table (+0x%X): %p, %s", name, slot, (void*)s,
                   ok ? "the reviewed function: used" : "not as reviewed (or not filled yet): not used");
    return ok ? (void*)s : NULL;
}
static void ResolveNodeFns(HfMod* mod)
{
    if (!g_hasNode) g_hasNode = (UnitHasNodeFn)UnitTableFn(mod, "UnitHasNode", 0x6D0u, 0x1FE590u);
    if (!g_node) g_node = (UnitNodeFn)UnitTableFn(mod, "UnitNode", 0x6D8u, 0x1FE5E0u);
    if (!g_setScale) g_setScale = (UnitSetLocalScaleFn)g_api->function(mod, "UnitSetLocalScale");
}
/* 0.4.66: the arming light. The model's `hive_light` joint (tools/add_hive_light.py) holds a small sphere drawn with
 * the blinking glow shader (shaders/hive_light.hlsl); it starts at scale 0.001, hidden, and is scaled to 1 here once
 * the cap has turned, so the Hive blinks from its arming until it goes off (the live Hive's flash is a particle
 * effect, which a mod cannot spawn). */
static void ShowLight(HfMod* mod, uint32_t entity, uint32_t unit)
{
    static int told;
    if (!g_hasNode || !g_node || !g_setScale)
    {
        if (told++ < 2) g_api->log(mod, "hive: grenade %u: no arming light (node functions %s %s, UnitSetLocalScale %s)", entity,
                                   g_hasNode ? "yes" : "NO", g_node ? "yes" : "NO", g_setScale ? "yes" : "NO");
        return;
    }
    if (!(g_hasNode(unit, LIGHT_NODE) & 0xFF))
    {
        if (told++ < 4) g_api->log(mod, "hive: grenade %u's unit %08x has no hive_light joint: no arming light", entity, unit);
        return;
    }
    uint32_t node = g_node(unit, LIGHT_NODE);
    static const float one[3] = {1.0f, 1.0f, 1.0f};
    g_setScale(unit, (int32_t)node, one);
    if (told++ < 6) g_api->log(mod, "hive: grenade %u armed: its light (node %u) on", entity, node);
}
/* 0.4.67 (diagnostic): who plays the flashing lights? The dynamite's flash (dynamite_flash_5/15/60_sec) and the live
 * Hive's (HIVE_FLASH) are named in no component record, in neither unit and not in game.dll; the data that names them
 * is compressed on disk. Once, with a Hive in the hand (the dynamite's package held), a background thread reads the
 * whole process memory (ReadProcessMemory, so freed pages only fail) for those ids and the game thread logs each
 * place: its region, the module if any, and 64 bytes either side. This DLL's own pages are skipped. */
static const struct { const char* name; uint64_t id; } kScanIds[] = {
    {"dynamite_flash_5_sec", 0xFB8AED5242985F24ull}, {"dynamite_flash_15_sec", 0xAF46E29F139BE1EAull},
    {"dynamite_flash_60_sec", 0x40B1EB678D960011ull}, {"the live Hive's flash", HIVE_FLASH}};
#define SCAN_MAX_HITS 24
static struct { int which; uintptr_t at, base; DWORD protect, type; char module[64]; uint8_t bytes[128]; } g_scanHit[4 * SCAN_MAX_HITS];
static volatile LONG g_scanHits, g_scanState;   /* 0 not started, 1 running, 2 done, 3 logged */
static volatile LONGLONG g_scanBytes;
static DWORD WINAPI FlashScanThread(LPVOID self)
{
    HANDLE proc = GetCurrentProcess();
    static uint8_t buf[1 << 20];
    int per[4] = {0};
    static uint8_t filter[8192];   /* 0.4.68: a bit per low 16 bits of the ids: most places fail on one lookup */
    for (int w = 0; w < 4; w++) { uint16_t lo = (uint16_t)kScanIds[w].id; filter[lo >> 3] |= (uint8_t)(1u << (lo & 7)); }
    uintptr_t a = 0x10000;
    MEMORY_BASIC_INFORMATION mi;
    while (VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        DWORD pr = mi.Protect & 0xFF;
        int readable = mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                       (pr == PAGE_READONLY || pr == PAGE_READWRITE || pr == PAGE_WRITECOPY || pr == PAGE_EXECUTE_READ ||
                        pr == PAGE_EXECUTE_READWRITE);
        if (readable && mi.Type == MEM_PRIVATE && mi.AllocationBase != self)   /* 0.4.68: the heaps only */
            for (uintptr_t p = base; p < end; p += sizeof buf - 192)
            {
                SIZE_T want = end - p < sizeof buf ? end - p : sizeof buf, got = 0;
                if (!ReadProcessMemory(proc, (LPCVOID)p, buf, want, &got) || got < 8) break;
                g_scanBytes += (LONGLONG)got;
                for (SIZE_T o = 0; o + 8 <= got; o += 4)
                {
                    uint16_t lo = (uint16_t)(buf[o] | buf[o + 1] << 8);
                    if (!(filter[lo >> 3] & (1u << (lo & 7)))) continue;
                    uint64_t v;
                    memcpy(&v, buf + o, 8);
                    for (int w = 0; w < 4; w++)
                    {
                        if (v != kScanIds[w].id || per[w] >= SCAN_MAX_HITS) continue;
                        uintptr_t at = p + o;
                        LONG n = g_scanHits;
                        if (n >= 4 * SCAN_MAX_HITS) continue;
                        g_scanHit[n].which = w; g_scanHit[n].at = at; g_scanHit[n].base = (uintptr_t)mi.AllocationBase;
                        g_scanHit[n].protect = mi.Protect; g_scanHit[n].type = mi.Type; g_scanHit[n].module[0] = 0;
                        if (mi.Type == MEM_IMAGE)
                        {
                            char path[MAX_PATH];
                            DWORD l = GetModuleFileNameA((HMODULE)mi.AllocationBase, path, sizeof path);
                            const char* s = l ? strrchr(path, '\\') : NULL;
                            snprintf(g_scanHit[n].module, sizeof g_scanHit[n].module, "%s", s ? s + 1 : "?");
                        }
                        SIZE_T g2 = 0;
                        memset(g_scanHit[n].bytes, 0, sizeof g_scanHit[n].bytes);
                        ReadProcessMemory(proc, (LPCVOID)(at - 64), g_scanHit[n].bytes, sizeof g_scanHit[n].bytes, &g2);
                        per[w]++;
                        g_scanHits = n + 1;
                    }
                }
                if (want < sizeof buf) break;
            }
        if (end <= a) break;
        a = end;
        if (a >= 0x7FFFFFFF0000ull) break;
    }
    g_scanState = 2;
    return 0;
}
static int DynamitePackage(HfMod* mod);
static void FlashScanPrint(HfMod* mod);
static void FlashScan(HfMod* mod)
{
    if (g_scanState == 0 && DynamitePackage(mod))
    {
        HMODULE self = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(void*)FlashScan, &self);
        g_scanState = 1;
        HANDLE t = CreateThread(NULL, 0, FlashScanThread, (LPVOID)self, 0, NULL);
        g_api->log(mod, "hive: flash scan: reading the process memory for the flash effects' ids (%s)", t ? "started" : "COULD NOT START");
        if (t) CloseHandle(t); else g_scanState = 3;
        return;
    }
    static DWORD lastTold;
    if (g_scanState == 1)
    {
        DWORD t = GetTickCount();
        if (!lastTold) lastTold = t;
        if (t - lastTold >= 5000) { lastTold = t; g_api->log(mod, "hive: flash scan: %lld MB read so far, %ld place(s)", g_scanBytes >> 20, g_scanHits); }
        FlashScanPrint(mod);
        return;
    }
    if (g_scanState != 2) return;
    g_scanState = 3;
    g_api->log(mod, "hive: flash scan: done: %lld MB read, %ld place(s)", g_scanBytes >> 20, g_scanHits);
    FlashScanPrint(mod);
}
/* 0.4.69: each place is logged as soon as it is found (0.4.68's 3 places were lost when the game closed mid-scan) */
static LONG g_scanPrinted;
static void FlashScanPrint(HfMod* mod)
{
    for (LONG i = g_scanPrinted; i < g_scanHits; i++, g_scanPrinted = i)
    {
        char hex[128 * 3 + 1];
        const uint8_t* b = g_scanHit[i].bytes;
        g_api->log(mod, "hive: flash scan: %s at %p (allocation %p, protect %lx, %s%s%s)", kScanIds[g_scanHit[i].which].name,
                   (void*)g_scanHit[i].at, (void*)g_scanHit[i].base, g_scanHit[i].protect,
                   g_scanHit[i].type == MEM_IMAGE ? "image " : g_scanHit[i].type == MEM_MAPPED ? "mapped" : "private",
                   g_scanHit[i].module[0] ? " " : "", g_scanHit[i].module);
        for (int row = 0; row < 128; row += 32)
        {
            int n = 0;
            for (int c = 0; c < 32; c++) n += snprintf(hex + n, sizeof hex - n, "%02x%s", b[row + c], (c & 7) == 7 ? " " : "");
            g_api->log(mod, "hive: flash scan:   %+4d %s", row - 64, hex);
        }
    }
}
static int TwistCap(HfMod* mod, uint32_t entity, DWORD readied, DWORD now)
{
    if (now - readied < CAP_DELAY_MS) return 0;
    ResolveNodeFns(mod);
    if (!g_hasNode || !g_node || !g_setRot)
    {
        static int toldFns;
        if (toldFns++ < 2) g_api->log(mod, "hive: grenade %u: no cap twist (node functions %s %s, UnitSetLocalRotation %s)", entity,
                                      g_hasNode ? "yes" : "NO", g_node ? "yes" : "NO", g_setRot ? "yes" : "NO");
        return 1;
    }
    uint32_t unit = UnitOf(entity, NULL);
    if (!unit) return 0;
    static int told;
    if (!(g_hasNode(unit, CAP_NODE) & 0xFF))
    {
        if (told++ < 4) g_api->log(mod, "hive: grenade %u's unit %08x has no arming_cap joint: no twist", entity, unit);
        ShowLight(mod, entity, unit);
        return 1;
    }
    uint32_t node = g_node(unit, CAP_NODE);
    float q[4];
    int done = CapPose((now - readied - CAP_DELAY_MS) / 1000.0f, q);
    g_setRot(unit, (int32_t)node, q);
    if (done && told++ < 4) g_api->log(mod, "hive: grenade %u armed: its cap (node %u) turned", entity, node);
    if (done) ShowLight(mod, entity, unit);
    return done;
}
/* 0.4.57: the G-12's fuse spark. Its records name the effects it plays; every 8-byte word of the Hive's own records
 * that is a loaded particles resource is logged, and one the G-16 Impact's record does not hold at the same place (the
 * G-16 has no fuse) becomes the live Hive's flashing light, HIVE_FLASH. Done once, with a Hive in the hand (its effects
 * are loaded then). */
static void FuseEffects(HfMod* mod)
{
    static int done;
    if (done || !g_canGet || !g_entity) return;
    done = 1;
    int flashOk = g_canGet(PARTICLES_TYPE, HIVE_FLASH) & 0xFF, found = 0, swapped = 0;
    for (size_t c = 0; c < sizeof kAllComponents / sizeof kAllComponents[0]; c++)
    {
        uint32_t ds = 0, gs = 0;
        uintptr_t dst = g_api->component_record(kAllComponents[c], g_entity, &ds);
        if (!dst || ds < 8 || ds > 16384) continue;
        uintptr_t g16 = g_api->component_record(kAllComponents[c], HF_ENTITY_G16_IMPACT, &gs);
        for (uint32_t o = 0; o + 8 <= ds; o += 4)
        {
            uint64_t v;
            memcpy(&v, (const void*)(dst + o), 8);
            if (!v || v == g_entity || (v >> 32) == 0 || !(g_canGet(PARTICLES_TYPE, v) & 0xFF)) continue;
            uint64_t gv = 0;
            int g16Has = g16 && gs == ds && (memcpy(&gv, (const void*)(g16 + o), 8), gv == v);
            found++;
            int swap = !g16Has && flashOk && v != HIVE_TRAIL && v != HIVE_FLASH;
            g_api->log(mod, "hive: %s +0x%03X: particles %016llx (%s)%s", kAllComponents[c], o, (unsigned long long)v,
                       g16Has ? "the G-16 has it too" : "not the G-16's", swap ? ": now the live Hive's flashing light" : "");
            if (swap) { uint64_t f = HIVE_FLASH; g_api->write(dst + o, &f, 8); swapped++; }
        }
    }
    g_api->log(mod, "hive: fuse effects: %d particle references in its records, %d set to the flashing light%s", found, swapped,
               flashOk ? "" : " (the light is not loaded: none set)");
}

/* 0.4.58: the fuse effect's slot, found from the TED-63 Dynamite, whose fuse effect is a flashing light of its own
 * (dynamite_flash_5/15/60_sec). Every component record of the dynamite is searched for those effects; at each place one
 * is found, the Hive's own record (a G-12 copy, whose fuse effect there is its spark) takes the live Hive's flashing
 * light. The G-12's and the G-16's words at those places are logged beside it. */
static void __attribute__((unused)) FuseSlot(HfMod* mod)   /* 0.4.58: found nothing; kept for reference */
{
    static const uint64_t kFlash[] = {0xFB8AED5242985F24ull, 0xAF46E29F139BE1EAull, 0x40B1EB678D960011ull};
    uint64_t own = g_weapon ? g_api->weapon_entity(g_weapon) : 0;
    int found = 0, set = 0;
    for (size_t c = 0; c < sizeof kAllComponents / sizeof kAllComponents[0]; c++)
    {
        uint32_t ds = 0, hs = 0, gs = 0, is = 0;
        uintptr_t dyn = g_api->component_record(kAllComponents[c], HF_ENTITY_TED63_DYNAMITE, &ds);
        if (!dyn || ds < 8 || ds > 16384) continue;
        uintptr_t hive = own ? g_api->component_record(kAllComponents[c], own, &hs) : 0;
        uintptr_t g12 = g_api->component_record(kAllComponents[c], HF_ENTITY_G12_HIGH_EXPLOSIVE, &gs);
        uintptr_t g16 = g_api->component_record(kAllComponents[c], HF_ENTITY_G16_IMPACT, &is);
        for (uint32_t o = 0; o + 8 <= ds; o += 4)
        {
            uint64_t v;
            memcpy(&v, (const void*)(dyn + o), 8);
            int hit = 0;
            for (size_t f = 0; f < sizeof kFlash / sizeof kFlash[0]; f++) if (v == kFlash[f]) hit = 1;
            if (!hit) continue;
            found++;
            uint64_t hv = 0, gv = 0, iv = 0;
            if (hive && o + 8 <= hs) memcpy(&hv, (const void*)(hive + o), 8);
            if (g12 && o + 8 <= gs) memcpy(&gv, (const void*)(g12 + o), 8);
            if (g16 && o + 8 <= is) memcpy(&iv, (const void*)(g16 + o), 8);
            g_api->log(mod, "hive: fuse slot: %s +0x%03X: dynamite %016llx, G-12 %016llx, G-16 %016llx, the Hive %016llx%s", kAllComponents[c], o,
                       (unsigned long long)v, (unsigned long long)gv, (unsigned long long)iv, (unsigned long long)hv,
                       hive ? "" : " (no record of its own)");
            if (hive && o + 8 <= hs) { uint64_t fl = HIVE_FLASH; g_api->write(hive + o, &fl, 8); set++; }
        }
    }
    g_api->log(mod, "hive: fuse slot: %d found in the dynamite's records, %d set to the live Hive's flashing light", found, set);
}

/* 0.4.59: the G-16 copy on a fuse. Its own Explosive record gets the fuse (explosion_delay, set at definition too) and
 * no impact explosion; its own Throwable record takes the G-12's +0x154 (the G-16's 1, taken since 0.4.19 to be its
 * going off on contact; 0.4.54's write of it came before the record existed and never ran). Every word in which the
 * G-12's and the G-16's records differ is logged beside the Hive's, for the next step if it still goes off on contact. */
static void __attribute__((unused)) G16Fuse(HfMod* mod)   /* 0.4.59: kept for reference */
{
    uint64_t own = g_weapon ? g_api->weapon_entity(g_weapon) : 0;
    if (!own) return;
    int told = 0;
    for (size_t c = 0; c < sizeof kAllComponents / sizeof kAllComponents[0]; c++)
    {
        uint32_t as = 0, bs = 0, hs = 0;
        uintptr_t a = g_api->component_record(kAllComponents[c], HF_ENTITY_G12_HIGH_EXPLOSIVE, &as);
        uintptr_t b = g_api->component_record(kAllComponents[c], HF_ENTITY_G16_IMPACT, &bs);
        uintptr_t h = g_api->component_record(kAllComponents[c], own, &hs);
        if (!a || !b || as != bs || as > 16384) continue;
        for (uint32_t o = 0; o + 4 <= as; o += 4)
        {
            uint32_t x, y, z = 0;
            memcpy(&x, (const void*)(a + o), 4);
            memcpy(&y, (const void*)(b + o), 4);
            if (x == y) continue;
            if (h && o + 4 <= hs) memcpy(&z, (const void*)(h + o), 4);
            if (told++ < 120)
                g_api->log(mod, "hive: G-12 vs G-16: %s +0x%03X: G-12 %08x, G-16 %08x, the Hive %08x", kAllComponents[c], o, x, y, z);
        }
    }
    uint32_t ts = 0, es = 0;
    uintptr_t t = g_api->component_record("ThrowableComponentData", own, &ts);
    uintptr_t g12t = g_api->component_record("ThrowableComponentData", HF_ENTITY_G12_HIGH_EXPLOSIVE, &es);
    if (t && g12t && ts > 0x158)
    {
        uint32_t was = *(const uint32_t*)(t + 0x154), v = *(const uint32_t*)(g12t + 0x154);
        g_api->write(t + 0x154, &v, 4);
        g_api->log(mod, "hive: Throwable +0x154 %u -> %u (the G-12's): no going off on contact", was, v);
    }
    else g_api->log(mod, "hive: Throwable records (the Hive's %p, the G-12's %p): +0x154 left", (void*)t, (void*)g12t);
    uint32_t xs = 0;
    uintptr_t x = g_api->component_record("ExplosiveComponentData", own, &xs);
    if (x && xs > 0x2C)
    {
        float fuse = HIVE_FUSE_S; uint32_t none = 0;
        g_api->write(x + 0x0C, &fuse, 4);
        g_api->write(x + 0x28, &none, 4);
        g_api->log(mod, "hive: Explosive: fuse %.1f s, explosion %u, impact explosion none", (double)fuse, *(const uint32_t*)(x + 0x24));
    }
}

/* 0.4.60: the fuse's look. 0.4.59's log: the G-12's and the G-16's records differ in a handful of words, among them
 * the Explosive record's armed_ability (+0x148: the G-12's 1215, the G-16's 1218), the ability a grenade runs once it is
 * set off: taken to be what plays the G-12's spark. The Hive's takes the TED-63 Dynamite's, whose fuse is its flashing
 * light. The words the G-12's and the dynamite's Explosive and Throwable records differ in are logged. */
static void DynamiteFuse(HfMod* mod)
{
    uint64_t own = g_weapon ? g_api->weapon_entity(g_weapon) : 0;
    if (!own) return;
    static const char* const kRec[] = {"ExplosiveComponentData", "ThrowableComponentData"};
    for (size_t c = 0; c < 2; c++)
    {
        uint32_t as = 0, bs = 0, hs = 0;
        uintptr_t a = g_api->component_record(kRec[c], HF_ENTITY_G12_HIGH_EXPLOSIVE, &as);
        uintptr_t b = g_api->component_record(kRec[c], HF_ENTITY_TED63_DYNAMITE, &bs);
        uintptr_t h = g_api->component_record(kRec[c], own, &hs);
        g_api->log(mod, "hive: %s: the G-12's %p, the dynamite's %p, the Hive's %p", kRec[c], (void*)a, (void*)b, (void*)h);
        if (!a || !b || as != bs || as > 16384) continue;
        for (uint32_t o = 0; o + 4 <= as; o += 4)
        {
            uint32_t x, y, z = 0;
            memcpy(&x, (const void*)(a + o), 4);
            memcpy(&y, (const void*)(b + o), 4);
            if (x == y) continue;
            if (h && o + 4 <= hs) memcpy(&z, (const void*)(h + o), 4);
            g_api->log(mod, "hive: G-12 vs dynamite: %s +0x%03X: G-12 %08x, dynamite %08x, the Hive %08x", kRec[c], o, x, y, z);
        }
    }
    uint32_t xs = 0, ds = 0;
    uintptr_t x = g_api->component_record("ExplosiveComponentData", own, &xs);
    uintptr_t d = g_api->component_record("ExplosiveComponentData", HF_ENTITY_TED63_DYNAMITE, &ds);
    if (x && d && xs > 0x14C && ds > 0x14C)
    {
        uint32_t was = *(const uint32_t*)(x + 0x148), dyn = *(const uint32_t*)(d + 0x148);
        static const HfField kAbility = HF_FIELD(Explosive, armed_ability);
        HfValue v = HF_U32(dyn);
        int r = g_api->set_live(mod, (HfRef)own, &kAbility, &v, 0);
        if (!r) g_api->write(x + 0x148, &dyn, 4);
        g_api->log(mod, "hive: armed ability %u (the G-12's spark) -> %u (the dynamite's flashing fuse): %s", was, dyn, r ? "set" : "written");
    }
    else g_api->log(mod, "hive: Explosive records (the Hive's %p, the dynamite's %p): armed ability left", (void*)x, (void*)d);
}

/* 0.4.13: a target's middle. UnitFromHandle's unit -> its scene graph (vtable +0xE8; UnitWorldPose's own path): +0x10
 * the node count (the engine's UnitLocalPoses returns it from there), +0x28 the world poses (64 bytes each). The middle
 * of the nodes' box within 25 m of the root: a Bile Titan's body, not the ground under it (0.4.12). */
typedef void* (*UnitFromHandleFn)(uint32_t unit);
typedef void* (*SceneGraphFn)(void* unit);
static UnitFromHandleFn g_unitObj;
static int Middle(uint32_t entity, const float* root, float* out)
{
    if (!g_unitObj) return 0;
    uint32_t h = UnitOf(entity, NULL);
    void* u = h ? g_unitObj(h) : NULL;
    if (!u) return 0;
    SceneGraphFn sgf = *(SceneGraphFn*)(*(const uintptr_t*)u + 0xE8);
    const uint8_t* sg = sgf ? (const uint8_t*)sgf(u) : NULL;
    if (!sg) return 0;
    uint32_t n = *(const uint32_t*)(sg + 0x10);
    const float* w = *(const float* const*)(sg + 0x28);
    if (!w || n == 0 || n > 4096) return 0;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    int used = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        const float* q = w + (size_t)i * 16 + 12;
        float dx = q[0] - root[0], dy = q[1] - root[1], dz = q[2] - root[2];
        if (dx * dx + dy * dy + dz * dz > 625.0f) continue;
        for (int c = 0; c < 3; c++) { if (q[c] < lo[c]) lo[c] = q[c]; if (q[c] > hi[c]) hi[c] = q[c]; }
        used++;
    }
    if (!used) return 0;
    for (int c = 0; c < 3; c++) out[c] = (lo[c] + hi[c]) * 0.5f;
    return 1;
}
static void FindUnitHandle(HfMod* mod, uint32_t entity)
{
    ResolvePose(mod);
    if (g_unitOff != -1 || !g_unitPose || !g_units) return;
    const float* p = Where(entity);
    if (!p) return;
    const uint8_t* rec = (const uint8_t*)p - 48 - 0x2B0;
    for (int off = 0; off < 0x308; off += 4)
    {
        uint32_t h = *(const uint32_t*)(rec + off);
        if (!LiveUnit(h)) continue;
        const float* m = g_unitPose(h, 0);
        if (!m) continue;
        float dx = m[12] - p[0], dy = m[13] - p[1], dz = m[14] - p[2];
        if (dx * dx + dy * dy + dz * dz < 1.0f)
        {
            g_unitOff = off;
            g_api->log(mod, "hive: a UnitComponent record holds its unit's handle at +0x%X (handle %08x, pose (%.1f, %.1f, %.1f))", off, h, m[12], m[13], m[14]);
            return;
        }
    }
    g_unitOff = -2;
    g_api->log(mod, "hive: no unit handle found in the Hive grenade's record: the proximity pop cannot see it fly");
}
/* in the game's guidance map ([game.dll+0x3326BD8], its map at +0x840): what SetGuidanceTarget writes for */
static int Guided(uint32_t entity)
{
    uintptr_t gt = *(const uintptr_t*)(g_game + 0x3326BD8u);
    uint32_t idx;
    return gt && MapFind((const uint8_t*)gt + 0x840, entity, &idx);
}

/* ---------- enemies ---------- */
#define MAX_ENEMIES 2048
static uint32_t g_enemy[MAX_ENEMIES], g_enemyNet[MAX_ENEMIES];
static int g_enemies;
static EntityToNetworkFn g_toNetFwd;
static uint32_t NetOf(uint32_t entity)
{
    /* 0.4.4: asked of the game when needed (0.4.3's log: every enemy's spawn event carried 0x7FFF, its id comes later) */
    if (g_toNetFwd && entity) return g_toNetFwd(entity);
    for (int i = 0; i < g_enemies; i++) if (g_enemy[i] == entity) return g_enemyNet[i];
    return 0x7FFF;
}
static struct { uint64_t resource; int8_t enemy; } g_kind[1024];   /* resource -> has an AiEnemy record (cache) */
/* 0.4.52: Super Earth's own AI is never a target, nor near enough to pop the Hive. SEAF troops have an AiEnemy record
 * like the enemies (HellForge's SDK offers no faction), so they are left out by entity resource, the hash of their unit
 * path: the SEAF trooper (cha_battlefront_seaf, the only Super Earth entity among build 25480438's 146 AiEnemy
 * resources), and cha_seaf and cha_civilian in case a mission spawns them as AI. */
static const uint64_t kFriendlyAi[] = {
    0x75F7E96AF7DCD303ull,   /* content/fac_super_earth/cha_seaf/cha_battlefront_seaf */
    0x7A3637CD33A54E4Cull,   /* content/fac_super_earth/cha_seaf/cha_seaf */
    0x7158BDA99C81E326ull,   /* content/fac_super_earth/cha_civilian/cha_civilian */
};
static int IsFriendlyAi(uint64_t resource)
{
    for (size_t i = 0; i < sizeof kFriendlyAi / sizeof kFriendlyAi[0]; i++)
        if (kFriendlyAi[i] == resource) return 1;
    return 0;
}
static int IsEnemyResource(uint64_t resource)
{
    if (IsFriendlyAi(resource)) return 0;
    uint32_t h = (uint32_t)(resource ^ (resource >> 29)) & 1023u;
    for (uint32_t i = 0; i < 1024; i++)
    {
        uint32_t k = (h + i) & 1023u;
        if (g_kind[k].resource == resource) return g_kind[k].enemy;
        if (!g_kind[k].resource)
        {
            static const HfField kAi = HF_FIELD(AiEnemy, combat_speed);
            HfLiveValue v;
            g_kind[k].resource = resource;
            g_kind[k].enemy = (int8_t)(g_api->get_live(g_mod, (HfRef)resource, &kAi, &v) != 0);
            /* each AI kind once, so a friendly one still targeted can be named and added to kFriendlyAi */
            if (g_kind[k].enemy) g_api->log(g_mod, "hive: target kind %016llX (AI, may be targeted)", (unsigned long long)resource);
            return g_kind[k].enemy;
        }
    }
    return 0;
}
/* 0.4.62: enemy structures (fabricators, bug holes, Illuminate spawners: whatever has an AiSpawner or Bughole record),
 * the targets when no enemy is in range. Not AI, so the AiEnemy test never listed them. */
#define MAX_STRUCTS 512
static uint32_t g_struct[MAX_STRUCTS];
static int g_structs;
static struct { uint64_t resource; int8_t yes; } g_skind[512];
static int IsStructureResource(uint64_t resource)
{
    if (!resource || IsFriendlyAi(resource)) return 0;
    uint32_t h = (uint32_t)(resource ^ (resource >> 29)) & 511u;
    for (uint32_t i = 0; i < 512; i++)
    {
        uint32_t k = (h + i) & 511u;
        if (g_skind[k].resource == resource) return g_skind[k].yes;
        if (!g_skind[k].resource)
        {
            static const HfField kSpawner = HF_FIELD(AiSpawner, queue_limit);
            static const HfField kHole = HF_FIELD(Bughole, emission_radius);
            HfLiveValue v;
            int sp = g_api->get_live(g_mod, (HfRef)resource, &kSpawner, &v) != 0;
            int bh = !sp && g_api->get_live(g_mod, (HfRef)resource, &kHole, &v) != 0;
            g_skind[k].resource = resource;
            g_skind[k].yes = (int8_t)(sp || bh);
            if (sp || bh) g_api->log(g_mod, "hive: structure kind %016llX (%s): a target when no enemy is near", (unsigned long long)resource, sp ? "spawner" : "bug hole");
            return g_skind[k].yes;
        }
    }
    return 0;
}
static void DropStruct(uint32_t entity)
{
    for (int i = 0; i < g_structs; i++)
        if (g_struct[i] == entity) { g_struct[i] = g_struct[--g_structs]; return; }
}
static void DropEnemy(uint32_t entity)
{
    DropStruct(entity);
    for (int i = 0; i < g_enemies; i++)
        if (g_enemy[i] == entity) { --g_enemies; g_enemy[i] = g_enemy[g_enemies]; g_enemyNet[i] = g_enemyNet[g_enemies]; return; }
}

/* the up to six nearest live enemies to a point */
/* 0.4.12: the pinged enemy. The game keeps a tag word per entity (TagManager: +0x18 map of entities, +0x38 u64 each)
 * and syncs tags with rpc_set_tag, so a ping on an enemy is taken to set a tag bit: the enemy that most recently gained a
 * bit it did not have when first seen is the pinged one, until that bit goes again (or PING_MS). Every change is logged,
 * to pin down the ping's bit. In co-op a teammate's rpc_set_tag / rpc_add_teammate_marker naming an enemy does the same. */
#define PING_MS 30000u
static uintptr_t g_tagSlot;
static uint64_t g_tagBase[32768], g_tagLast[32768];
static uint8_t g_tagHave[32768];
static uint32_t g_pinged;
static uint64_t g_pingBits;
static DWORD g_pingedAt;
static int TagOf(uint32_t entity, uint64_t* out)
{
    uint8_t* t = g_tagSlot ? *(uint8_t* const*)g_tagSlot : NULL;
    uint32_t idx;
    if (!t || !MapFind(t + 0x18, entity, &idx)) return 0;
    const uint64_t* tags = *(const uint64_t* const*)(t + 0x38);
    if (!tags) return 0;
    *out = tags[idx];
    return 1;
}
static void WatchTags(HfMod* mod, DWORD now)
{
    if (g_pinged && (now - g_pingedAt > PING_MS)) g_pinged = 0;
    for (int i = 0; i < g_enemies; i++)
    {
        uint32_t id = g_enemy[i];
        uint64_t w;
        if (id >= 32768 || !TagOf(id, &w)) continue;
        if (!g_tagHave[id]) { g_tagHave[id] = 1; g_tagBase[id] = g_tagLast[id] = w; continue; }
        if (w == g_tagLast[id]) continue;
        uint64_t gained = w & ~g_tagBase[id];
        static int told;
        if (told++ < 40) g_api->log(mod, "hive: enemy %u's tag word %016llx -> %016llx (first seen %016llx)%s", id, (unsigned long long)g_tagLast[id],
                                    (unsigned long long)w, (unsigned long long)g_tagBase[id], gained & ~g_tagLast[id] ? ": taken as pinged" : "");
        if (gained & ~g_tagLast[id]) { g_pinged = id; g_pingBits = gained & ~g_tagLast[id]; g_pingedAt = now; }
        else if (id == g_pinged && !(w & g_pingBits)) g_pinged = 0;
        g_tagLast[id] = w;
    }
}
static int PingRpc(HfMod* mod, const HfRpcEvent* e, void* user)
{
    (void)user;
    uint32_t net = 0xFFFFFFFFu;
    HfRpc_set_tag st;
    HfRpc_add_teammate_marker tm;
    if (hf_rpc_set_tag_read(e, &st) == 0) net = (uint32_t)st.entity;
    else if (hf_rpc_add_teammate_marker_read(e, &tm) == 0) net = (uint32_t)tm.entity;
    else return HF_RPC_KEEP;
    for (int i = 0; i < g_enemies; i++)
        if (NetOf(g_enemy[i]) == net)
        {
            g_pinged = g_enemy[i]; g_pingBits = 0; g_pingedAt = GetTickCount();
            static int told;
            if (told++ < 12) g_api->log(mod, "hive: a teammate marked enemy %u (network %u): the pinged target", g_enemy[i], net);
            break;
        }
    return HF_RPC_KEEP;
}

static int Nearest(const float* at, uint32_t* out)
{
    float best[6];
    int n = 0;
    for (int i = 0; i < g_enemies; i++)
    {
        uint32_t id = g_enemy[i];
        const float* p = Where(id);
        if (!p || (g_valid && !g_valid(NULL, id, NULL))) { --g_enemies; g_enemy[i] = g_enemy[g_enemies]; g_enemyNet[i] = g_enemyNet[g_enemies]; i--; continue; }
        float dx = p[0] - at[0], dy = p[1] - at[1], dz = p[2] - at[2], d = dx * dx + dy * dy + dz * dz;
        if (d > TARGET_RANGE * TARGET_RANGE) continue;
        int k = n < 6 ? n++ : 6;
        if (k == 6) { if (d >= best[5]) continue; k = 5; }
        while (k > 0 && best[k - 1] > d) { best[k] = best[k - 1]; out[k] = out[k - 1]; k--; }
        best[k] = d;
        out[k] = id;
    }
    if (n) return n;
    /* 0.4.62: no enemy in range: the nearest structures, one missile each in turn */
    for (int i = 0; i < g_structs; i++)
    {
        uint32_t id = g_struct[i];
        const float* p = Where(id);
        if (!p) { g_struct[i] = g_struct[--g_structs]; i--; continue; }
        float dx = p[0] - at[0], dy = p[1] - at[1], dz = p[2] - at[2], d = dx * dx + dy * dy + dz * dz;
        if (d > TARGET_RANGE * TARGET_RANGE) continue;
        int k = n < 6 ? n++ : 6;
        if (k == 6) { if (d >= best[5]) continue; k = 5; }
        while (k > 0 && best[k - 1] > d) { best[k] = best[k - 1]; out[k] = out[k - 1]; k--; }
        best[k] = d;
        out[k] = id;
    }
    if (n)
    {
        static int told;
        if (told++ < 12) g_api->log(g_mod, "hive: no enemy within %d m: %d structure%s targeted (nearest entity %u, valid target to the game: %s)", (int)TARGET_RANGE, n,
                                    n == 1 ? "" : "s", out[0], g_valid ? (g_valid(NULL, out[0], NULL) ? "yes" : "no") : "?");
    }
    return n;
}

/* ---------- the burst's missiles and their targets ---------- */
static uint32_t g_targets[6];
static int g_ntargets;
static float g_launchFlat[6][3];      /* 0.4.11: each missile's flat launch direction (out to its side) */
#define CLIMB_DEG 40.0f       /* 0.4.11: launched flat, then pitched up to this */
#define CLIMB_MS 300u         /* over this long (held until the homing takes over at GUIDANCE_DELAY) */
static float g_fallback[6][3];         /* with no enemy near: points 25 m out along each missile's launch line */
static DWORD g_catchUntil;
static int g_assigned, g_burstLogged;
static struct { uint32_t missile, enemy; float fallback[3]; DWORD until, born; float last[3]; int seen; float flat[3]; } g_track[64];
#define TURN_RATE 10.0f   /* 0.4.2: radians a second the mod turns a missile's velocity toward its target (about 570 degrees) */
#define MISSILE_SPEED 40.0f   /* m/s: its speed is held here (0.4.1's log: 59 m/s at 0.3 s and rising, too fast to turn) */
#define LAUNCH_MS 200u        /* the fan launch flies straight this long before homing */

static void Aim(uint32_t missile, uint32_t enemy, const float* fallback)
{
    const float* p = enemy ? Where(enemy) : NULL;
    float point[3];
    if (p) { point[0] = p[0]; point[1] = p[1]; point[2] = p[2] + 0.8f; }
    else memcpy(point, fallback, sizeof point);
    g_guide(NULL, missile, point);
}

/* 0.3.8: a W.A.S.P. missile entity is set up as the launcher's lock-on leaves it: its guidance target (the SeekingMissile
 * manager's instance +0xC, an entity) is the enemy, then its engine goes on and it is launched (as a silo remote's link
 * does). Returns what was done, for the log. */
static const char* LockOn(uint32_t missile, uint32_t enemy, const float* fallback)
{
    uint8_t* mgr = g_missiles ? *(uint8_t* const*)g_missiles : NULL;
    uint32_t idx;
    if (!mgr || !MapFind(mgr + 0x20, missile, &idx)) return "not in the seeking-missile manager";
    uint8_t* inst = *(uint8_t* const*)(mgr + 0x50);
    if (!inst) return "the manager has no instances";
    /* 0.4.3: the instance's +0x00 holds 0x7FFF ("no network id") on every spawned missile and the game then aims at a
     * far point; it is taken to be the target's network handle (the SDK names +0x08 the guiding remote's): the enemy's
     * network id goes there, and the game's own seeking flies the missile */
    uint32_t net = enemy ? NetOf(enemy) : 0x7FFF;
    if (net != 0x7FFF) g_api->write((uintptr_t)(inst + (size_t)idx * 0x38), &net, 4);
    if (g_guide && Guided(missile)) Aim(missile, enemy, fallback);
    if (g_engine) g_engine(mgr, missile, 1);
    if (g_launch) g_launch(mgr, missile);
    return enemy ? "locked on and launched" : "launched at a point (no enemy near)";
}

/* 0.4.19: the hold. The Hive owns no record that sets it, so the Helldiver's side is watched: for HOLD_WATCH_MS after a
 * Hive or a Melta Mine is readied (its entity spawns in the hand), every animation variable of the local Helldiver's
 * unit that changes value is logged, with the names the game looked variables up by. A Melta Mine run against a Hive
 * run shows the variable that picks the hold. */
#define HOLD_WATCH_MS 2000u
#define HOLD_DIAG 0   /* 0.4.23: the hold diagnostics (0.4.19 .. 0.4.22) found what they were for: off */
typedef int32_t (*AnimFindVarFn)(uint32_t unit, uint32_t name);
typedef void (*AnimSetVarFn)(uint32_t unit, int32_t index, float value);
static AnimFindVarFn g_findVar;
static AnimSetVarFn g_setVar;
static volatile uint32_t g_avatarUnit;
static volatile DWORD g_holdAt;
static volatile int g_holdKind;   /* 1 the Hive, 2 the Melta Mine */
static float g_varLast[1024];
static uint8_t g_varHave[1024];
/* 0.4.21: no variable changes when a Melta Mine is readied (0.4.20's log), so the hold is an animation event:
 * helldivers2.exe+0x201860 (unit, event) hands the unit's state machine an event (its no-machine error path is
 * FindVariable's; +0x201710 beside it only asks whether one exists). Events sent to the local Helldiver are logged:
 * those within HOLD_WATCH_MS of a readying all (40 a readying at most), the rest once each. */
typedef uint64_t (*AnimEventFn)(uint32_t unit, uint32_t event);
static AnimEventFn g_animEvent;
static uint64_t AnimEventHook(uint32_t unit, uint32_t event)
{
    uint64_t r = g_animEvent(unit, event);
    if (unit != g_avatarUnit) return r;
    int watching = g_holdAt && GetTickCount() - g_holdAt <= HOLD_WATCH_MS;
    if (watching)
    {
        static DWORD window;
        static int per;
        if (window != g_holdAt) { window = g_holdAt; per = 0; }
        if (per++ < 40)
            g_api->log(g_mod, "hive: hold watch: event %08x sent to the Helldiver %.2f s after a %s was readied (returned %llu)", event,
                       (GetTickCount() - g_holdAt) / 1000.0f, g_holdKind == 2 ? "Melta Mine" : "Hive", (unsigned long long)r);
        return r;
    }
    static uint32_t seen[1024];
    static volatile LONG n;
    for (LONG i = 0; i < n && i < 1024; i++) if (seen[i] == event) return r;
    LONG k = InterlockedIncrement(&n) - 1;
    if (k < 1024) seen[k] = event;
    g_api->log(g_mod, "hive: hold watch: event %08x sent to the Helldiver (first time, no grenade just readied)", event);
    return r;
}
/* 0.4.22: no event reached the Helldiver through +0x201860 (0.4.21's log), so ten of the Unit table's animation
 * functions that take only whole numbers (unit, then up to three more) are hooked alike: calls on the local Helldiver
 * are logged (all just after a readying, 60 a readying at most; the rest once per function and second argument), and
 * the first 3 calls of each on any unit, to show the hook is live */
typedef uint64_t (*Anim4Fn)(uint64_t a, uint64_t b, uint64_t c, uint64_t d);
static const uint32_t kAnimFns[10] = {0x201710, 0x201860, 0x201B70, 0x202E60, 0x202F50, 0x202FD0, 0x203060, 0x203670, 0x203A80, 0x203B20};
static Anim4Fn g_anim[10];
static void AnimNote(int i, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t r)
{
    static volatile LONG any[10];
    if (InterlockedIncrement(&any[i]) <= 3)
        g_api->log(g_mod, "hive: hold watch: +0x%X live: unit %08x, %08llx, %llx, %llx -> %llx", kAnimFns[i], (unsigned)a, (unsigned long long)(uint32_t)b,
                   (unsigned long long)c, (unsigned long long)d, (unsigned long long)r);
    if (g_holdAt && GetTickCount() - g_holdAt <= HOLD_WATCH_MS)
    {
        /* every unit in the window: in first person the hands are a unit of their own */
        static DWORD window;
        static volatile LONG per;
        if (window != g_holdAt) { window = g_holdAt; per = 0; }
        if (InterlockedIncrement(&per) <= 80)
            g_api->log(g_mod, "hive: hold watch: +0x%X on unit %08x%s %.2f s after a %s was readied: %08x, %llx, %llx -> %llx", kAnimFns[i], (unsigned)a,
                       (uint32_t)a == g_avatarUnit ? " (the Helldiver)" : "", (GetTickCount() - g_holdAt) / 1000.0f, g_holdKind == 2 ? "Melta Mine" : "Hive",
                       (unsigned)(uint32_t)b, (unsigned long long)c, (unsigned long long)d, (unsigned long long)r);
        return;
    }
    if ((uint32_t)a != g_avatarUnit || !g_avatarUnit) return;
    static uint64_t seen[2048];
    static volatile LONG n;
    uint64_t key = ((uint64_t)i << 32) | (uint32_t)b;
    for (LONG k = 0; k < n && k < 2048; k++) if (seen[k] == key) return;
    LONG k = InterlockedIncrement(&n) - 1;
    if (k < 2048) seen[k] = key;
    if (k < 600) g_api->log(g_mod, "hive: hold watch: +0x%X on the Helldiver (first time): %08x, %llx, %llx -> %llx", kAnimFns[i], (unsigned)(uint32_t)b,
                            (unsigned long long)c, (unsigned long long)d, (unsigned long long)r);
}
#define ANIM_HOOK(i) static uint64_t AnimHook##i(uint64_t a, uint64_t b, uint64_t c, uint64_t d) { uint64_t r = g_anim[i](a, b, c, d); AnimNote(i, a, b, c, d, r); return r; }
ANIM_HOOK(0) ANIM_HOOK(1) ANIM_HOOK(2) ANIM_HOOK(3) ANIM_HOOK(4) ANIM_HOOK(5) ANIM_HOOK(6) ANIM_HOOK(7) ANIM_HOOK(8) ANIM_HOOK(9)
static void* const kAnimHooks[10] = {(void*)AnimHook0, (void*)AnimHook1, (void*)AnimHook2, (void*)AnimHook3, (void*)AnimHook4,
                                     (void*)AnimHook5, (void*)AnimHook6, (void*)AnimHook7, (void*)AnimHook8, (void*)AnimHook9};
static const char* const kAnimHeads[10] = {"48 89 5C 24 08 57 48 83 EC 20 8B FA", "48 89 5C 24 08 57 48 83 EC 20 8B FA",
    "48 89 5C 24 08 48 89 6C 24 10 48 89", "48 89 5C 24 08 57 48 83 EC 20 8B FA", "48 89 5C 24 08 57 48 83 EC 20 8B DA",
    "48 89 5C 24 08 57 48 83 EC 20 8B FA", "48 89 5C 24 08 48 89 74 24 10 57 48", "48 89 5C 24 08 48 89 6C 24 10 48 89",
    "48 89 5C 24 08 48 89 74 24 10 57 48", "48 89 5C 24 08 57 48 83 EC 20 8B FA"};
static int32_t FindVarHook(uint32_t unit, uint32_t name)
{
    int32_t r = g_findVar(unit, name);
    /* 0.4.20: the game looks its variables up every frame (0.4.19's log), so each name is logged once, with whether a
     * grenade had just been readied when it was first asked for */
    if (unit != g_avatarUnit || r < 0) return r;
    static uint32_t seen[512];
    static volatile LONG n;
    for (LONG i = 0; i < n && i < 512; i++) if (seen[i] == name) return r;
    LONG k = InterlockedIncrement(&n) - 1;
    if (k < 512) seen[k] = name;
    int watching = g_holdAt && GetTickCount() - g_holdAt <= HOLD_WATCH_MS;
    g_api->log(g_mod, "hive: hold watch: the Helldiver's animation variable %08x is index %d%s", name, r,
               watching ? (g_holdKind == 2 ? " (first asked for just after a Melta Mine was readied)" : " (first asked for just after a Hive was readied)") : "");
    return r;
}
static void SetVarHook(uint32_t unit, int32_t index, float value)
{
    g_setVar(unit, index, value);
    if (unit != g_avatarUnit || index < 0 || index >= 1024) return;
    int was = g_varHave[index];
    float old = g_varLast[index];
    g_varLast[index] = value;
    g_varHave[index] = 1;
    if (!g_holdAt || GetTickCount() - g_holdAt > HOLD_WATCH_MS || (was && old == value)) return;
    /* at most 3 lines a variable each readying (aim and movement change every frame) */
    static uint8_t per[1024];
    static DWORD window;
    if (window != g_holdAt) { memset(per, 0, sizeof per); window = g_holdAt; }
    if (per[index] >= 3) return;
    per[index]++;
    static volatile LONG told;
    if (InterlockedIncrement(&told) <= 1500)
        g_api->log(g_mod, "hive: hold watch (%s readied %.2f s ago): variable %d %s%.3f -> %.3f", g_holdKind == 2 ? "Melta Mine" : "Hive",
                   (GetTickCount() - g_holdAt) / 1000.0f, index, was ? "" : "(first seen) ", was ? old : 0.0f, value);
}
static int IsHive(uint32_t entity)
{
    for (int k = 0; k < 16; k++) if (g_nades[k].id == entity) return 1;
    uint8_t* d = g_descOf ? g_descOf(entity) : NULL;
    return d && g_entity && *(const uint64_t*)d == g_entity;
}
static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)event;
    if ((g_entity && s->resource == g_entity) || s->resource == HF_ENTITY_G40K_MELTA_MINE)
    {
        /* 0.4.26: the hold byte set as the Hive is created (0.4.23 set it 1 ms later, from the tick: likely after the
         * game had chosen the hold), and each new Hive's and Melta Mine's explosive instance logged, to compare */
        uint8_t* xi = ExplosiveInstance(s->entity);
        {
            static int dumped;
            if (dumped++ < 8)
            {
                char hex[64 * 2 + 1] = "";
                if (xi) for (int b = 0; b < 64; b++) sprintf(hex + b * 2, "%02x", xi[b]);
                g_api->log(mod, "hive: hold: a %s's explosive instance as it spawns: %s", s->resource == HF_ENTITY_G40K_MELTA_MINE ? "Melta Mine" : "Hive",
                           xi ? hex : "(not in the explosive manager yet)");
            }
        }
        (void)xi;   /* 0.4.30: the hold is the G-16's again: nothing set */
        uint32_t u = g_avatar ? UnitOf(g_avatar, NULL) : 0;
        if (u) g_avatarUnit = u;
        g_holdKind = s->resource == HF_ENTITY_G40K_MELTA_MINE ? 2 : 1;
        g_holdAt = GetTickCount();
        static int told;
        if (told++ < 20) g_api->log(mod, "hive: hold watch: a %s spawned (entity %u), the Helldiver's unit %08x: watching its animation variables",
                                    g_holdKind == 2 ? "Melta Mine" : "Hive", s->entity, (unsigned)g_avatarUnit);
    }
    if (IsEnemyResource(s->resource) && s->entity < 32768) g_tagHave[s->entity] = 0;
    if (IsEnemyResource(s->resource) && g_enemies < MAX_ENEMIES) { g_enemy[g_enemies] = s->entity; g_enemyNet[g_enemies] = s->network; g_enemies++; }
    DropStruct(s->entity);   /* 0.4.62: an id used again */
    if (IsStructureResource(s->resource) && g_structs < MAX_STRUCTS) g_struct[g_structs++] = s->entity;
    if (g_entity && s->resource == g_entity)
    {
        static int told;
        if (told++ < 6) g_api->log(mod, "hive: a Hive grenade spawned: entity %u, authority %u, in the transform table: %s", s->entity, s->authority,
                                   Where(s->entity) ? "yes" : "no (the proximity pop cannot follow it)");
        FindUnitHandle(mod, s->entity);
        {
            static int told;
            uint32_t raw = 0, h = UnitOf(s->entity, &raw);
            const float* m = h && g_unitPose ? g_unitPose(h, 0) : NULL;
            if (told++ < 4)
                g_api->log(mod, "hive: grenade %u: EntityDescriptor %s, unit %08x -> handle %08x, pose %s (%.1f, %.1f, %.1f)", s->entity,
                           g_descOf ? "found" : "NOT FOUND", raw, h, m ? "read" : "NOT read", m ? m[12] : 0.0, m ? m[13] : 0.0, m ? m[14] : 0.0);
        }
        if (s->authority)
            for (int k = 0; k < 16; k++)
                if (!g_nades[k].id) { memset(&g_nades[k], 0, sizeof g_nades[k]); g_nades[k].id = s->entity; g_nades[k].at = GetTickCount(); break; }
    }
    if (s->resource == WASP_MISSILE || s->resource == WASP_FN_MISSILE || (g_missileEnt && s->resource == g_missileEnt))
    {
        static int ours, real;
        int mine = g_catchUntil && (LONG)(GetTickCount() - g_catchUntil) <= 0;
        if (mine ? ours++ < 12 : real++ < 12)
            for (int k = 0; k < 48; k++)
                if (!g_watch[k].id) { g_watch[k].id = s->entity; g_watch[k].at = GetTickCount(); g_watch[k].ours = (uint8_t)mine; g_watch[k].step = 0; break; }
        if (!mine && real <= 12) g_api->log(mod, "hive: a W.A.S.P. missile not from a Hive spawned: entity %u (resource %016llx), network %u, authority %u",
                                            s->entity, (unsigned long long)s->resource, s->network, s->authority);
        if (mine && ours <= 12) g_api->log(mod, "hive: Hive missile %u: network %u, authority %u", s->entity, s->network, s->authority);
    }
    if (!g_catchUntil || (LONG)(GetTickCount() - g_catchUntil) > 0) return;
    int wasp = s->resource == WASP_MISSILE || s->resource == WASP_FN_MISSILE || (g_missileEnt && s->resource == g_missileEnt);
    if (g_burstLogged <= 3)
        g_api->log(mod, "hive: after the burst, entity %u spawned: resource %016llx%s", s->entity, (unsigned long long)s->resource,
                   wasp ? " (a W.A.S.P. missile)" : "");
    if (!wasp) return;
    int i = g_assigned++ % 6;
    uint32_t enemy = g_ntargets ? g_targets[i % g_ntargets] : 0;
    const char* how = LockOn(s->entity, enemy, g_fallback[i]);
    for (int k = 0; k < 64; k++)
        if (!g_track[k].missile || (LONG)(GetTickCount() - g_track[k].until) > 0)
        {
            g_track[k].missile = s->entity;
            g_track[k].enemy = enemy;
            memcpy(g_track[k].fallback, g_fallback[i], sizeof g_track[k].fallback);
            memcpy(g_track[k].flat, g_launchFlat[i], sizeof g_track[k].flat);
            g_track[k].until = GetTickCount() + TRACK_MS;
            g_track[k].born = GetTickCount();
            break;
        }
    if (g_burstLogged <= 3) g_api->log(mod, "hive: missile %u -> enemy %u: %s; in the guidance map: %s", s->entity, enemy, how,
                                       Guided(s->entity) ? "yes" : "no");
}

/* target points kept up to date as enemies move: on the game thread, from events that come often in a fight */
static void Refresh(void)
{
    return;   /* 0.4.0: the per-frame tick flies the missiles (FlyMissiles) */
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last < 100) return;
    last = now;
    for (int k = 0; k < 64; k++)
    {
        if (!g_track[k].missile) continue;
        if ((LONG)(now - g_track[k].until) > 0 || !Guided(g_track[k].missile)) { g_track[k].missile = 0; continue; }
        Aim(g_track[k].missile, g_track[k].enemy, g_track[k].fallback);
    }
}
static void Held(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfWeaponEvent* w = (const HfWeaponEvent*)event;
    if (w->avatar != g_avatar)
    {
        g_avatar = w->avatar;
        g_avatarUnit = g_avatar ? UnitOf(g_avatar, NULL) : 0;
        g_api->log(mod, "hive: the local Helldiver is entity %u (unit %08x)", g_avatar, (unsigned)g_avatarUnit);
    }
}
static void Killed(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)mod; (void)user;
    const HfKillEvent* k = (const HfKillEvent*)event;
    DropEnemy(k->victim);
    for (int i = 0; i < 64; i++)
        if (g_track[i].missile && g_track[i].enemy == k->victim)
        {
            /* its enemy died: the next nearest, if any */
            const float* p = Where(g_track[i].missile);
            uint32_t closest[6];
            int n = p ? Nearest(p, closest) : 0;
            uint32_t pick = n ? closest[0] : 0;
            for (int c = 0; c < n; c++)   /* 0.4.12: the nearest that no other missile is chasing, if there is one */
            {
                int taken = 0;
                for (int j = 0; j < 64; j++) if (j != i && g_track[j].missile && g_track[j].enemy == closest[c]) { taken = 1; break; }
                if (!taken) { pick = closest[c]; break; }
            }
            if (g_pinged == k->victim) g_pinged = 0;
            g_track[i].enemy = pick;

        }
    Refresh();
}
static void Damaged(HfMod* mod, const HfEventInfo* event, void* user) { (void)mod; (void)event; (void)user; Refresh(); }

/* 0.4.61: the TED-63 Dynamite's loadout package, held for the session: the dynamite's fuse ability (now the Hive's armed
 * ability) plays its flashing light from it (dynamite_flash_5_sec), which 0.4.60 ran without: no spark, and no light. */
#define DYNAMITE_PACKAGE 0x3C14455D53DB72FEull
static int DynamitePackage(HfMod* mod)
{
    static int state = -1;
    if (state == HF_PACKAGE_RESIDENT) return 1;
    int s = g_api->load_package(mod, DYNAMITE_PACKAGE);
    if (s != state)
        g_api->log(mod, "hive: the TED-63 Dynamite's package %016llx (its flashing fuse): %s", (unsigned long long)DYNAMITE_PACKAGE,
                   s == HF_PACKAGE_RESIDENT ? "in" : s == HF_PACKAGE_LOADING ? "loading" : "REFUSED");
    state = s;
    return s == HF_PACKAGE_RESIDENT;
}

static int WaspPackage(HfMod* mod)
{
    static int state;
    if (state == HF_PACKAGE_RESIDENT) return 1;
    int s = g_api->load_package(mod, WASP_PACKAGE);
    if (s != state)
        g_api->log(mod, "hive: the W.A.S.P. Launcher's package %016llx: %s", (unsigned long long)WASP_PACKAGE,
                   s == HF_PACKAGE_RESIDENT ? "in" : s == HF_PACKAGE_LOADING ? "loading" : "REFUSED");
    state = s;
    return s == HF_PACKAGE_RESIDENT;
}

/* ---------- the pop ---------- */
static void Pop(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfExplosionEvent* e = (const HfExplosionEvent*)event;
    Refresh();
    if (!g_pop || e->type != g_pop) return;
    static int logged;
    int log = logged++ < 8;
    HfSession s;
    memset(&s, 0, sizeof s);
    g_api->session(mod, &s);
    if (s.role == HF_SESSION_JOINER) { if (log) g_api->log(mod, "hive: burst in a friend's game: the host fires the missiles"); return; }
    const char* why = NULL;
    void* system = g_projectiles ? *(void* const*)g_projectiles : NULL;
    if (g_api->game_state(mod) != HF_STATE_MISSION) why = "not in a mission";
    else if (!g_fire) why = "FireProjectile not offered by this HellForge";
    else if (!WaspPackage(mod)) why = "the W.A.S.P.'s package is not in yet";
    else if (!system || !*((const uint8_t*)system + 0x28)) why = "the projectile system is not running";
    if (why) { if (log) g_api->log(mod, "hive: burst, no missiles: %s", why); return; }

    /* the throw's direction, flat: burst point minus thrower; left is it turned 90 degrees about +z (up) */
    float fx = 1.0f, fy = 0.0f;
    const float* t = Where(e->owner);
    if (t)
    {
        float dx = e->position[0] - t[0], dy = e->position[1] - t[1], l = sqrtf(dx * dx + dy * dy);
        if (l > 0.5f && l < 500.0f) { fx = dx / l; fy = dy / l; }
    }
    float lx = -fy, ly = fx;
    g_ntargets = Nearest(e->position, g_targets);
    if (g_pinged && Where(g_pinged) && (!g_valid || g_valid(NULL, g_pinged, NULL)))
    {
        g_targets[0] = g_pinged;   /* 0.4.12: a pinged enemy takes every missile */
        g_ntargets = 1;
        g_api->log(mod, "hive: enemy %u is pinged: all six missiles go for it", g_pinged);
    }
    g_assigned = 0;
    g_burstLogged++;
    g_catchUntil = GetTickCount() + CATCH_MS;
    static const float kSpread[3] = {-0.45f, 0.0f, 0.45f};   /* radians either way of straight out to the side */
    int n = 0, spawned = 0;
    for (int side = 0; side < 2; side++)
    {
        float sx = side ? -lx : lx, sy = side ? -ly : ly;
        for (int i = 0; i < 3; i++, n++)
        {
            float a = kSpread[i];
            /* 0.4.8: up and out first (about 60 degrees up, splayed to its side), the homing taking over after the
             * missile's guidance delay */
            float hx = sx * cosf(a) + fx * sinf(a), hy = sy * cosf(a) + fy * sinf(a);
            float dx = hx, dy = hy, dz = 0.0f;   /* 0.4.11: flat out to the side; FlyMissiles pitches it up to CLIMB_DEG */
            {
                float hl = sqrtf(hx * hx + hy * hy);
                g_launchFlat[n][0] = hx / (hl > 0 ? hl : 1); g_launchFlat[n][1] = hy / (hl > 0 ? hl : 1); g_launchFlat[n][2] = 0.0f;
            }
            float l = sqrtf(dx * dx + dy * dy + dz * dz);
            float dir[3] = {dx / l, dy / l, dz / l};
            float pos[3] = {e->position[0] + sx * 0.3f, e->position[1] + sy * 0.3f, e->position[2] + 1.0f};
            for (int k = 0; k < 3; k++) g_fallback[n][k] = pos[k] + dir[k] * 25.0f;
            uint32_t made = 0;
            if (g_spawn)
            {
                /* RequestEntitySpawn's 0x58 bytes: +0 1, +4 network id (0x7FFF none), +8 the pose (rows: right, forward
                 * along the missile's launch line, up, position), +0x48 a spawn context (0x8A0 bytes, left empty) */
                static uint8_t ctx[0x8A0];
                uint8_t spawn[0x58];
                memset(spawn, 0, sizeof spawn);
                memset(ctx, 0, sizeof ctx);
                uint32_t one = 1, net = 0x7FFF;
                float rx = dir[1], ry = -dir[0], rl = sqrtf(rx * rx + ry * ry);
                if (rl < 1e-4f) { rx = 1.0f; ry = 0.0f; rl = 1.0f; }
                rx /= rl;
                ry /= rl;
                /* up = right x forward */
                float ux = ry * dir[2], uy = -rx * dir[2], uz = rx * dir[1] - ry * dir[0];
                float pose[16] = {rx, ry, 0, 0, dir[0], dir[1], dir[2], 0, ux, uy, uz, 0, pos[0], pos[1], pos[2], 1};
                void* cp = ctx;
                memcpy(spawn, &one, 4);
                memcpy(spawn + 4, &net, 4);
                memcpy(spawn + 8, pose, sizeof pose);
                memcpy(spawn + 0x48, &cp, sizeof cp);
                g_spawn(&made, g_missileEnt ? g_missileEnt : WASP_MISSILE, spawn);
            }
            if (made) spawned++;
            else g_fire(system, WASP_PROJECTILE, pos, dir, e->owner, 0, 0);
        }
    }
    if (log)
        g_api->log(mod, "hive: burst at (%.1f, %.1f, %.1f): %d W.A.S.P. missiles spawned, %d artillery shots instead; %d enemies within %.0f m to lock on",
                   e->position[0], e->position[1], e->position[2], spawned, 6 - spawned, g_ntargets, (double)TARGET_RANGE);
}

/* 0.4.16: the rest of the Melta Mine's Equipment, Wieldable and Throwable records, the bytes no field names (the throw
 * animation is not among the named fields), copied into the Hive's own records. Kept: the Hive's throw tuning (launch
 * distance, spin) and any 8-byte word naming the Hive or the G-16 itself, or the Melta Mine itself. Every byte that
 * differs is logged. */
static void MeltaRecords(HfMod* mod)
{
    /* 0.4.17: grenades have no Equipment or Wieldable records (0.4.16's log), so the hold is elsewhere. Every component
     * the SDK knows is tried: where the Hive and the Melta Mine both have a readable record, its differences are logged,
     * and in the hold / attach / throw records (kCopy) copied. */
#define kAll kAllComponents
    static const char* const kCopy[] = {"AttachableComponentData", "EquipmentComponentData", "WieldableComponentData", "ThrowableComponentData"};
    int told = 0;
    for (size_t c = 0; c < sizeof kAll / sizeof kAll[0]; c++)
    {
        uint32_t ss = 0, ds = 0, gs = 0;
        uintptr_t src = g_api->component_record(kAll[c], HF_ENTITY_G40K_MELTA_MINE, &ss);
        uintptr_t dst = g_api->component_record(kAll[c], g_entity, &ds);
        uintptr_t g16 = g_api->component_record(kAll[c], HF_ENTITY_G16_IMPACT, &gs);
        if (!src && !dst && !g16) continue;
        /* 0.4.18: every record the Hive owns takes the Melta Mine's differences (the hold is in one the SDK does not
         * name), except those that make it the Hive: its model, packages, blast, customisation, behaviour, health */
        static const char* const kKeep[] = {"UnitComponentData", "LoadoutPackageComponentData", "ExplosiveComponentData",
                                            "WeaponCustomizationComponentData", "BehaviorComponentData", "HealthComponentData",
                                            "UnitComponent", "LoadoutPackageComponent", "ExplosiveComponent", "CustomizationComponent",
                                            "WeaponCustomizationComponent", "BehaviorComponent", "HealthComponent"};
        int copy = 1;
        for (size_t k = 0; k < sizeof kKeep / sizeof kKeep[0]; k++) if (!strcmp(kAll[c], kKeep[k])) copy = 0;
        (void)kCopy;
        g_api->log(mod, "hive: %s: the Hive's %s, the Melta Mine's %s, the G-16's %s", kAll[c], dst ? "own" : "-", src ? "readable" : "shared/none",
                   g16 ? "readable" : "shared/none");
        if (!src || !dst || ss != ds || ss > 8192) continue;
        uint8_t* d = (uint8_t*)dst;
        const uint8_t* sp = (const uint8_t*)src;
        int changed = 0, kept = 0, diffs = 0;
        for (uint32_t o = 0; o < ss; o += 8)
        {
            uint32_t n = ss - o < 8 ? ss - o : 8;
            if (!memcmp(d + o, sp + o, n)) continue;
            diffs++;
            uint64_t dv = 0, sv = 0;
            memcpy(&dv, d + o, n);
            memcpy(&sv, sp + o, n);
            int self = dv == g_entity || dv == HF_ENTITY_G16_IMPACT || sv == HF_ENTITY_G40K_MELTA_MINE;
            int tuned = !strcmp(kAll[c], "ThrowableComponentData") && ((o + n > 0x10 && o < 0x30) || (o + n > 0x154 && o <= 0x154));
            /* 0.4.19: Throwable +0x154 stays the G-16's (1; the Melta Mine's 0): taken to be its going off on impact, so a
             * Hive the height pop misses still bursts where it lands */
            if (told++ < 260)
                g_api->log(mod, "hive:   %s +0x%03X: Hive %016llx, Melta Mine %016llx%s", kAll[c], o, (unsigned long long)dv, (unsigned long long)sv,
                           !copy ? "" : self ? " (names an entity: kept)" : tuned ? " (throw tuning: kept)" : " (copied)");
            if (!copy || self || tuned) { kept++; continue; }
            g_api->write((uintptr_t)(d + o), sp + o, n);
            changed++;
        }
        g_api->log(mod, "hive: %s: %d words differ, %d copied from the Melta Mine, %d kept", kAll[c], diffs, changed, kept);
    }
}
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    {
        /* 0.4.43: the counts as the Hive's Throwable record holds them (the SDK marks those offsets unverified) */
        uint32_t sz = 0;
        uint64_t e = g_weapon ? g_api->weapon_entity(g_weapon) : 0;
        uintptr_t t = e ? g_api->component_record("ThrowableComponentData", e, &sz) : 0;
        if (t && sz >= 0x70)
            g_api->log(mod, "hive: counts in its Throwable record: start %u, carried %u, from a resupply %u", *(const uint32_t*)(t + 0x64),
                       *(const uint32_t*)(t + 0x68), *(const uint32_t*)(t + 0x6C));
    }
    {
        /* 0.4.41: the RL-77 Airburst rocket's row (312) beside a plain rocket's (the Rocket Sentry's 320): the words that
         * differ, to read its proximity reach for PROX_RANGE */
        static int once;
        if (!once++ && g_api->size > offsetof(HfApi, projectile_row) && g_api->projectile_row)
        {
            const uint8_t* a = (const uint8_t*)g_api->projectile_row(312);
            const uint8_t* b = (const uint8_t*)g_api->projectile_row(320);
            if (a && b)
                for (int o = 0; o < 272; o += 4)
                {
                    uint32_t x, y;
                    memcpy(&x, a + o, 4);
                    memcpy(&y, b + o, 4);
                    float fx, fy;
                    memcpy(&fx, &x, 4);
                    memcpy(&fy, &y, 4);
                    if (x != y) g_api->log(mod, "prox: projectile row +0x%02X: RL-77 Airburst %08x (%g), Rocket Sentry %08x (%g)", o, x, (double)fx, y, (double)fy);
                }
            else g_api->log(mod, "prox: projectile rows 312 / 320 not readable");
        }
    }
    {
        /* 0.4.26: the Shear's attachments and levels (the user's ask): its WeaponCustomization record beside the
         * Scythe's (+0x00 defaults {slot, item} x 10, +0x50 slots, +0x78 optics unit, +0x80 magazine, +0x88 secondary
         * magazine, +0xA0 muzzle, +0xA8 crosshair), and every record each owns, logged once */
        static int once;
        if (!once++)
        {
            static const struct { uint64_t e; const char* n; } kGuns[] = {{0x7E3145A5BAA4B948ull, "LAS-22 Shear"}, {0x27EE1ED8F6FB6356ull, "LAS-5 Scythe"}};
            for (int g = 0; g < 2; g++)
            {
                uint32_t st = 0;
                uintptr_t r = g_api->component_record("WeaponCustomizationComponentData", kGuns[g].e, &st);
                char hex[0x100 * 2 + 1] = "";
                if (r) for (uint32_t b = 0; b < st && b < 0x100; b++) sprintf(hex + b * 2, "%02x", ((const uint8_t*)r)[b]);
                g_api->log(mod, "shear: %s WeaponCustomization (%u bytes): %s", kGuns[g].n, st, r ? hex : "shared or none");
                for (size_t c = 0; c < sizeof kAllComponents / sizeof kAllComponents[0]; c++)
                {
                    uint32_t s2 = 0;
                    if (g_api->component_record(kAllComponents[c], kGuns[g].e, &s2)) g_api->log(mod, "shear: %s has its own %s (%u bytes)", kGuns[g].n, kAllComponents[c], s2);
                }
            }
        }
    }
    (void)event; (void)user;
    static int once;
    if (once) return;
    once = 1;
    if (g_weapon && g_pop)
    {
        g_entity = g_api->weapon_entity(g_weapon);
        static const HfField kExplosion = HF_FIELD(Explosive, explosion);
        HfValue v = HF_U32(g_pop);
        g_api->set_live(mod, (HfRef)g_entity, &kExplosion, &v, 0);
        /* 0.4.31: the G-16's own overhand throw again (the user): the Melta Mine's Throwable record is no longer copied */
        (void)MeltaRecords;
    }
    WaspPackage(mod);   /* held from now on, so the first burst has it */
    DynamitePackage(mod);
    DynamiteFuse(mod);
    {
        /* 0.4.7: the trail. The SeekingMissile record's +0x70 and +0xA0 are resource ids; each seeking missile's are
         * logged, to find a more visible trail (the Spear's) to give the Hive's missile */
        static const uint64_t kMissiles[] = {0x14CC0DB942F6D7F2ull, 0x1597AF7289E1BE93ull, 0x1A4323835B84CEA7ull, 0x527470C9D5F2B3C7ull,
                                             0x8053DA4358971392ull, 0x8B68E624D1AB3344ull, 0xA1470A4DAB237264ull};
        for (size_t i = 0; i < sizeof kMissiles / sizeof kMissiles[0]; i++)
        {
            uint32_t stride = 0;
            uintptr_t rec = g_api->component_record("SeekingMissileComponentData", kMissiles[i], &stride);
            if (!rec)
            {
                /* shared or missing: read through get_live-able fields only */
                g_api->log(mod, "hive: seeking missile %016llx: no record of its own to read", (unsigned long long)kMissiles[i]);
                continue;
            }
            uint64_t a70 = *(const uint64_t*)(rec + 0x70), aA0 = *(const uint64_t*)(rec + 0xA0), a68 = *(const uint64_t*)(rec + 0x68),
                     a78 = *(const uint64_t*)(rec + 0x78), a98 = *(const uint64_t*)(rec + 0x98), aA8 = *(const uint64_t*)(rec + 0xA8);
            float pref = *(const float*)(rec + 0x4C);
            g_api->log(mod, "hive: seeking missile %016llx: preferred speed %.0f; +0x68 %016llx +0x70 %016llx +0x78 %016llx +0x98 %016llx +0xA0 %016llx +0xA8 %016llx",
                       (unsigned long long)kMissiles[i], pref, (unsigned long long)a68, (unsigned long long)a70, (unsigned long long)a78,
                       (unsigned long long)a98, (unsigned long long)aA0, (unsigned long long)aA8);
        }
    }
    if (g_missileEnt)
    {
        /* 0.4.55: the live game's Hive missile effect (particles 0xB0DE09DBB0D6F242, packed with its missile in build
         * 26926980; shipped in data/5795e99a988d10b7.patch_0, the W.A.S.P.'s bundle, which the mod keeps loaded) in place
         * of the W.A.S.P.'s missile_trail_small_01 (e9451de605ee694e) at the SeekingMissile record's +0x70 */
        uint32_t stride = 0;
        uintptr_t rec = g_api->component_record("SeekingMissileComponentData", g_missileEnt, &stride);
        if (rec && stride > 0x78)
        {
            uint64_t was = *(const uint64_t*)(rec + 0x70), trail = HIVE_TRAIL;
            if (was == WASP_TRAIL) g_api->write(rec + 0x70, &trail, 8);
            g_api->log(mod, "hive: missile trail %016llx -> %016llx%s", (unsigned long long)was, (unsigned long long)*(const uint64_t*)(rec + 0x70),
                       was == WASP_TRAIL ? " (the live Hive's)" : " (not the W.A.S.P.'s trail: left)");
        }
        else g_api->log(mod, "hive: the Hive missile has no SeekingMissile record of its own: trail left");
    }
    if (g_missileEnt)
    {
        static const struct { HfField f; const char* name; int turn; } kTune[] = {
            {HF_FIELD(SeekingMissile, starting_speed), "starting speed", 0}, {HF_FIELD(SeekingMissile, minimum_speed), "minimum speed", 0},
            {HF_FIELD(SeekingMissile, preferred_speed), "preferred speed", 0}, {HF_FIELD(SeekingMissile, acceleration), "acceleration", 0},
            {HF_FIELD(SeekingMissile, turn_rate_at_max_angle), "turn rate at the blend angle", 1},
            {HF_FIELD(SeekingMissile, turn_rate_aligned), "turn rate on target", 1}};
        /* 0.4.8: a clean climb up and out before the homing: no random veer (deviation), a guidance delay, and a start
         * speed of LAUNCH_SPEED so the climb shows */
        {
            static const HfField kDev = HF_FIELD(SeekingMissile, deviation_enabled), kDelay = HF_FIELD(SeekingMissile, guidance_delay),
                                 kStart = HF_FIELD(SeekingMissile, starting_speed);
            HfValue dev = HF_U8(0), delay = HF_F32(GUIDANCE_DELAY), start = HF_F32(LAUNCH_SPEED);
            int a = g_api->set_live(mod, (HfRef)g_missileEnt, &kDev, &dev, 0), b = g_api->set_live(mod, (HfRef)g_missileEnt, &kDelay, &delay, 0);
            g_api->log(mod, "hive: the Hive missile: random spread off (%s), guidance delay %.2f s (%s)", a ? "set" : "REFUSED", (double)GUIDANCE_DELAY,
                       b ? "set" : "REFUSED");
            (void)kStart; (void)start;
            /* 0.4.12: the missile's own contact fuse arms after the climb (its Explosive arming delay) */
            static const HfField kArm = HF_FIELD(Explosive, arming_delay);
            HfValue arm = HF_F32(GUIDANCE_DELAY);
            int c = g_api->set_live(mod, (HfRef)g_missileEnt, &kArm, &arm, 0);
            g_api->log(mod, "hive: the Hive missile's arming delay %.2f s (%s)", (double)GUIDANCE_DELAY, c ? "set" : "REFUSED: it may go off in the climb");
        }
        for (size_t i = 0; i < sizeof kTune / sizeof kTune[0]; i++)
        {
            HfLiveValue v;
            if (!g_api->get_live(mod, (HfRef)g_missileEnt, &kTune[i].f, &v)) { g_api->log(mod, "hive: missile %s not readable", kTune[i].name); continue; }
            double was = v.now.number, now = was * (kTune[i].turn ? TURN_SCALE : SPEED_SCALE);
            if (i == 0) now = LAUNCH_SPEED;   /* the starting speed: quick enough for the climb to show */
            HfValue nv = HF_F32(now);
            int r = g_api->set_live(mod, (HfRef)g_missileEnt, &kTune[i].f, &nv, 0);
            g_api->log(mod, "hive: the Hive missile's %s %.2f -> %.2f (%s)", kTune[i].name, was, now, r ? "set" : "REFUSED");
        }
    }
}

static void Loaded(HfMod* mod, HfEvent event, void* user)
{
    {
        /* 0.4.20: UnitAnimationSetVariable is not in this HellForge's map (0.4.19: "not a mapped function"), so it is
         * hooked by its address, helldivers2.exe+0x201DF0, when its code reads as reviewed */
        static int once;
        if (!once++ && HOLD_DIAG)
        {
            uintptr_t at = (uintptr_t)GetModuleHandleA(NULL) + 0x201DF0u;
            int ok = g_api->code_matches(at, "48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20 0F 28 F2 8B FA");
            int r = ok ? g_api->hook(mod, at, (void*)SetVarHook, (void**)&g_setVar) : 1;
            g_api->log(mod, "hive: hold watch: set variable (helldivers2.exe+0x201DF0) %s", !ok ? "NOT as reviewed: not hooked" : r == 0 ? "hooked" : "REFUSED");
            int in = 0;
            for (int i = 0; i < 10; i++)
            {
                uintptr_t at2 = (uintptr_t)GetModuleHandleA(NULL) + kAnimFns[i];
                if (g_api->code_matches(at2, kAnimHeads[i]) && g_api->hook(mod, at2, kAnimHooks[i], (void**)&g_anim[i]) == 0) in++;
                else g_api->log(mod, "hive: hold watch: +0x%X not hooked (not as reviewed, or refused)", kAnimFns[i]);
            }
            g_api->log(mod, "hive: hold watch: %d of 10 animation functions hooked", in);
            (void)AnimEventHook;
        }
    }
    (void)event; (void)user;
    g_game = (uintptr_t)GetModuleHandleA("game.dll");
    XformInit();
    g_fire = (FireProjectileFn)g_api->function(mod, "FireProjectile");
    g_guide = (SetGuidanceTargetFn)g_api->function(mod, "SetGuidanceTarget");
    g_valid = (IsValidTargetFn)g_api->function(mod, "IsValidTarget");
    g_projectiles = g_api->global(mod, "ProjectileSystem");
    g_spawn = (RequestEntitySpawnFn)g_api->function(mod, "RequestEntitySpawn");
    g_launch = (LaunchMissileFn)g_api->function(mod, "LaunchMissile");
    g_engine = (SetMissileEngineFn)g_api->function(mod, "SetMissileEngine");
    g_missiles = g_api->global(mod, "SeekingMissileManager");
    g_remove = (RemoveEntityFn)g_api->function(mod, "RemoveEntity");
    g_toNet = (EntityToNetworkFn)g_api->function(mod, "EntityToNetwork");
    g_toNetFwd = g_toNet;
    g_unitPose = (UnitWorldPoseFn)g_api->function(mod, "UnitWorldPose");
    if (!g_unitPose)
    {
        /* 0.4.7: HellForge does not offer it by name. helldivers2.exe+0x27C8F10 is the engine's Unit table itself (slot 0
         * UnitLocalPosition 0x1FC450, slot +0x90 UnitWorldPose 0x1FD220, read from the exe's memory image); its slot is
         * used only when it holds exe+0x1FD220 and that code starts as reviewed. 0.4.6 read the table's first slot as a
         * pointer to the table and found nothing. */
        ResolvePose(mod);
    }
    g_units = g_api->global(mod, "UnitRegistry");
    g_descOf = (EntityDescriptorFn)g_api->function(mod, "EntityDescriptor");
    g_unitObj = (UnitFromHandleFn)g_api->function(mod, "UnitFromHandle");
    g_hasNode = (UnitHasNodeFn)g_api->function(mod, "UnitHasNode");
    g_node = (UnitNodeFn)g_api->function(mod, "UnitNode");
    g_setRot = (UnitSetLocalRotationFn)g_api->function(mod, "UnitSetLocalRotation");
    ResolveNodeFns(mod);
    g_canGet = (CanGetResourceFn)g_api->function(mod, "CanGetResource");
    g_api->log(mod, "hive: the cap twist's functions %s %s %s, resource check %s", g_hasNode ? "yes" : "NO", g_node ? "yes" : "NO",
               g_setRot ? "yes" : "NO", g_canGet ? "yes" : "NO");
    g_api->log(mod, "hive: UnitFromHandle (tall targets' middles): %s", g_unitObj ? "found" : "NOT FOUND");
    g_api->log(mod, "hive: EntityToNetwork %s, UnitWorldPose %s, the unit registry's slot %p", g_toNet ? "found" : "NOT FOUND",
               g_unitPose ? "found" : "NOT FOUND", (void*)g_units);
    g_entities = g_api->global(mod, "EntityManager");
    g_tagSlot = g_api->global(mod, "TagManager");
    g_explosives = g_api->global(mod, "ExplosiveManager");
    g_inventories = g_api->global(mod, "InventoryManager");
    {
        size_t size = 0;
        uintptr_t base = g_api->module_base("game.dll", &size);
        int ok = base && g_api->code_matches(base + 0x835C80u, "41 56 41 57 48 83 EC 30 8B 52 08 44 8B 0D");
        /* 0.4.30: the Melta Mine hold abandoned (the user): game.dll+0x835E50 is no longer patched */
        (void)PatchHold;
        /* 0.4.26: not hooked: 0.4.25 crashed the moment a Hive was readied (HellForge said the hook was in, but the
         * original's pointer it hands back stayed NULL and the first call through it jumped to 0) */
        (void)ok; (void)HoldChooseHook;
    }
    g_api->log(mod, "hive: the explosive manager (the Melta Mine hold): %s", g_explosives ? "found" : "NOT FOUND");
    g_api->log(mod, "hive: the tag manager (ping detection): %s", g_tagSlot ? "found" : "NOT FOUND");
    {
        static int ticking;
        if (!ticking && g_api->size > offsetof(HfApi, on_game_thread)) ticking = g_api->on_game_thread(mod, Tick, NULL);
        g_api->log(mod, "hive: per-frame tick (the proximity pop, missile diagnostics): %s; RemoveEntity %s",
                   ticking ? "on" : "REFUSED (no proximity pop)", g_remove ? "found" : "NOT FOUND (the grenade stays after a mid-air pop)");
    }
    if (!g_missiles && g_game) g_missiles = g_game + 0x3326DF0u;
    g_api->log(mod, "hive: RequestEntitySpawn %s, LaunchMissile %s, SetMissileEngine %s, the seeking-missile manager's slot %p",
               g_spawn ? "found" : "NOT FOUND (artillery shots instead)", g_launch ? "found" : "NOT FOUND", g_engine ? "found" : "NOT FOUND",
               (void*)g_missiles);
    if (!g_projectiles && g_game) g_projectiles = g_game + 0x347CEA8u;
    g_api->log(mod, "hive: FireProjectile %s, SetGuidanceTarget %s, IsValidTarget %s, the projectile system's slot %p",
               g_fire ? "found" : "NOT FOUND", g_guide ? "found" : "NOT FOUND (no lock-on)", g_valid ? "found" : "not found",
               (void*)g_projectiles);
}

static void Describe(uint32_t id, int ours, float age)
{
    const float* p = Where(id);
    uint8_t* mgr = g_missiles ? *(uint8_t* const*)g_missiles : NULL;
    uint32_t idx;
    char inst[0x38 * 2 + 1] = "-";
    float row[3] = {0, 0, 0};
    int in = mgr && MapFind(mgr + 0x20, id, &idx);
    if (in)
    {
        uint8_t* rows = *(uint8_t* const*)(mgr + 0x48);
        uint8_t* insts = *(uint8_t* const*)(mgr + 0x50);
        if (rows) memcpy(row, rows + (size_t)idx * 0xC0 + 0x48, sizeof row);
        if (insts) for (int b = 0; b < 0x38; b++) sprintf(inst + b * 2, "%02x", insts[(size_t)idx * 0x38 + b]);
    }
    g_api->log(g_mod, "hive: %s missile %u at %.1f s: transform %s(%.1f, %.1f, %.1f), manager %s row (%.1f, %.1f, %.1f), instance %s",
               ours ? "Hive" : "real W.A.S.P.", id, (double)age, p ? "" : "NONE ", p ? p[0] : 0.0f, p ? p[1] : 0.0f, p ? p[2] : 0.0f,
               in ? "index" : "NOT IN", row[0], row[1], row[2], inst);
}

/* quaternion (x, y, z, w) helpers; a missile flies along its +y */
static void QRotate(const float* q, const float* v, float* out)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]), tz = 2 * (x * v[1] - y * v[0]);
    out[0] = v[0] + w * tx + (y * tz - z * ty);
    out[1] = v[1] + w * ty + (z * tx - x * tz);
    out[2] = v[2] + w * tz + (x * ty - y * tx);
}
static void QMul(const float* a, const float* b, float* out)   /* a then... out = a * b */
{
    float r[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                  a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    float l = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
    for (int i = 0; i < 4; i++) out[i] = r[i] / (l > 0 ? l : 1);
}
/* turns q so that its +y points closer to dir, by at most max radians */
static void TurnToward(float* q, const float* dir, float max)
{
    static const float kY[3] = {0, 1, 0};
    float f[3];
    QRotate(q, kY, f);
    float d = f[0] * dir[0] + f[1] * dir[1] + f[2] * dir[2];
    if (d > 0.99999f) return;
    float ax = f[1] * dir[2] - f[2] * dir[1], ay = f[2] * dir[0] - f[0] * dir[2], az = f[0] * dir[1] - f[1] * dir[0];
    float al = sqrtf(ax * ax + ay * ay + az * az);
    if (al < 1e-6f) { ax = 0; ay = 0; az = 1; al = 1; }
    float angle = acosf(d < -1 ? -1 : d);
    if (angle > max) angle = max;
    float sn = sinf(angle / 2) / al;
    float r[4] = {ax * sn, ay * sn, az * sn, cosf(angle / 2)};
    QMul(r, q, q);
}

/* the rotation (x, y, z, w) whose +y is fwd and whose +z leans to world up */
__attribute__((unused)) static void LookQuat(const float* fwd, float* q)
{
    float rx = fwd[1], ry = -fwd[0], rz = 0.0f;                 /* right = fwd x (0, 0, 1) */
    float rl = sqrtf(rx * rx + ry * ry);
    if (rl < 1e-4f) { rx = 1; ry = 0; rl = 1; }
    rx /= rl; ry /= rl;
    float ux = ry * fwd[2] - rz * fwd[1], uy = rz * fwd[0] - rx * fwd[2], uz = rx * fwd[1] - ry * fwd[0];   /* up = right x fwd */
    /* columns: right, fwd, up */
    float m00 = rx, m01 = fwd[0], m02 = ux, m10 = ry, m11 = fwd[1], m12 = uy, m20 = rz, m21 = fwd[2], m22 = uz;
    float t = m00 + m11 + m22;
    if (t > 0) { float r = sqrtf(t + 1) * 2; q[3] = 0.25f * r; q[0] = (m21 - m12) / r; q[1] = (m02 - m20) / r; q[2] = (m10 - m01) / r; }
    else if (m00 > m11 && m00 > m22) { float r = sqrtf(1 + m00 - m11 - m22) * 2; q[3] = (m21 - m12) / r; q[0] = 0.25f * r; q[1] = (m01 + m10) / r; q[2] = (m02 + m20) / r; }
    else if (m11 > m22) { float r = sqrtf(1 + m11 - m00 - m22) * 2; q[3] = (m02 - m20) / r; q[0] = (m01 + m10) / r; q[1] = 0.25f * r; q[2] = (m12 + m21) / r; }
    else { float r = sqrtf(1 + m22 - m00 - m11) * 2; q[3] = (m10 - m01) / r; q[0] = (m02 + m20) / r; q[1] = (m12 + m21) / r; q[2] = 0.25f * r; }
}
/* turns unit vector v toward unit vector d by at most max radians */
__attribute__((unused)) static void TurnVec(float* v, const float* d, float max)
{
    float c = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
    if (c > 0.99999f) { memcpy(v, d, 3 * sizeof(float)); return; }
    float angle = acosf(c < -1 ? -1 : c);
    if (angle <= max) { memcpy(v, d, 3 * sizeof(float)); return; }
    /* the part of d across v, normalised: v turns in the plane of v and d */
    float px = d[0] - c * v[0], py = d[1] - c * v[1], pz = d[2] - c * v[2], pl = sqrtf(px * px + py * py + pz * pz);
    if (pl < 1e-6f) { px = 0; py = 0; pz = 1; pl = 1; }
    float cs = cosf(max), sn = sinf(max);
    float n[3] = {v[0] * cs + px / pl * sn, v[1] * cs + py / pl * sn, v[2] * cs + pz / pl * sn};
    memcpy(v, n, sizeof n);
}

static void FlyMissiles(HfMod* mod, DWORD now, float dt)
{
    uint8_t* mgr = g_missiles ? *(uint8_t* const*)g_missiles : NULL;
    if (!mgr) return;
    uint8_t* rows = *(uint8_t* const*)(mgr + 0x48);
    uint8_t* insts = *(uint8_t* const*)(mgr + 0x50);
    if (!rows || !insts) return;
    void* world = g_entities ? *(void* const*)g_entities : NULL;
    for (int k = 0; k < 64; k++)
    {
        uint32_t id = g_track[k].missile;
        if (!id) continue;
        uint32_t idx;
        if (!MapFind(mgr + 0x20, id, &idx))
        {
            /* 0.4.1: gone from the manager without going off where anyone could see (0.4.0's log: most vanished within
             * 0.6 s, on the ground or on something): it hit, so the W.A.S.P. impact goes off where it was last */
            if (g_track[k].seen && now - g_track[k].born >= (DWORD)(GUIDANCE_DELAY * 1000.0f))   /* 0.4.12: no blast in the climb */
            {
                int r = g_api->spawn_explosion(mod, g_missileBlast ? g_missileBlast : WASP_IMPACT, g_track[k].last);
                if (g_missileHit) g_api->spawn_explosion(mod, g_missileHit, g_track[k].last);
                static int gone;
                if (gone++ < 12) g_api->log(mod, "hive: missile %u hit something at (%.1f, %.1f, %.1f): W.A.S.P. impact %s", id, g_track[k].last[0],
                                            g_track[k].last[1], g_track[k].last[2], r ? "requested" : g_api->last_log(mod));
            }
            g_track[k].missile = 0;
            continue;
        }
        float* inst = (float*)(insts + (size_t)idx * 0x38);
        if (g_track[k].enemy)
        {
            /* 0.4.12: a re-targeted missile (its enemy died) is locked onto the new one */
            uint32_t net = NetOf(g_track[k].enemy);
            if (net != 0x7FFF && *(const uint32_t*)inst != net) g_api->write((uintptr_t)inst, &net, 4);
        }
        {
            /* 0.4.11: the climb. Until the homing starts (GUIDANCE_DELAY) the missile is steered: out flat to its side,
             * pitching up to CLIMB_DEG over CLIMB_MS; its speed is kept. Flight row: +0x14 / +0x38 rotation, +0x28
             * velocity; instance +0x24 rotation. */
            DWORD age = now - g_track[k].born;
            float fl = g_track[k].flat[0] * g_track[k].flat[0] + g_track[k].flat[1] * g_track[k].flat[1];
            if (age < (DWORD)(GUIDANCE_DELAY * 1000.0f) && fl > 0.5f)
            {
                uint8_t* row = rows + (size_t)idx * 0xC0;
                float t = age >= CLIMB_MS ? 1.0f : (float)age / (float)CLIMB_MS;
                float pitch = CLIMB_DEG * 0.0174533f * t;
                float d[3] = {g_track[k].flat[0] * cosf(pitch), g_track[k].flat[1] * cosf(pitch), sinf(pitch)};
                float q[4];
                LookQuat(d, q);
                memcpy(row + 0x14, q, sizeof q);
                memcpy(row + 0x38, q, sizeof q);
                memcpy((uint8_t*)inst + 0x24, q, sizeof q);
            }
        }
        float pos[3];
        memcpy(pos, (uint8_t*)inst + 0x18, sizeof pos);
        memcpy(g_track[k].last, pos, sizeof pos);
        g_track[k].seen = 1;
        /* the target: its enemy's body, else the point out along its launch line */
        float tgt[3];
        const float* q = g_track[k].enemy ? Where(g_track[k].enemy) : NULL;
        if (q) { tgt[0] = q[0]; tgt[1] = q[1]; tgt[2] = q[2] + 0.8f; }
        else memcpy(tgt, g_track[k].fallback, sizeof tgt);
        float mid[3];
        int tall = q && Middle(g_track[k].enemy, q, mid) && mid[2] - q[2] > 1.5f;
        if (tall)
        {
            memcpy(tgt, mid, sizeof mid);
            /* 0.4.13: the game's seeking flies at a target's root (a Bile Titan's: the ground under it), so after the
             * climb the mod turns a missile toward a tall target's middle, harder than the game turns it back */
            if (now - g_track[k].born >= (DWORD)(GUIDANCE_DELAY * 1000.0f))
            {
                uint8_t* row = rows + (size_t)idx * 0xC0;
                float qq[4], d[3] = {mid[0] - inst[6], mid[1] - inst[7], mid[2] - inst[8]};
                float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                if (dl > 0.01f)
                {
                    for (int c = 0; c < 3; c++) d[c] /= dl;
                    memcpy(qq, (uint8_t*)inst + 0x24, sizeof qq);
                    TurnToward(qq, d, BIG_TURN * (dt > 0 && dt < 0.1f ? dt : 0.016f));
                    memcpy(row + 0x14, qq, sizeof qq);
                    memcpy(row + 0x38, qq, sizeof qq);
                    memcpy((uint8_t*)inst + 0x24, qq, sizeof qq);
                }
            }
            static int told;
            if (told++ < 6) g_api->log(mod, "hive: missile %u's target %u is tall: aiming at its middle (%.1f m above its root)", id, g_track[k].enemy, mid[2] - q[2]);
        }
        /* 0.4.3: no velocity or rotation overrides: with its target's network handle set (LockOn) the game's seeking
         * flies it. Its +0x00 is logged at 0.3 s with the row, to see whether the game keeps the handle. */
        {
            /* the flight row (0xC0 bytes): dumped once at 0.3 s for the first missiles, to find its velocity */
            static int dumped;
            if (dumped < 6 && now - g_track[k].born > 300)
            {
                char hex[0xC0 * 2 + 1];
                const uint8_t* row = rows + (size_t)idx * 0xC0;
                for (int b = 0; b < 0xC0; b++) sprintf(hex + b * 2, "%02x", row[b]);
                g_api->log(mod, "hive: missile %u at 0.3 s: target handle %u (enemy %u, network %u), flight row %s", id, *(const uint32_t*)inst,
                           g_track[k].enemy, NetOf(g_track[k].enemy), hex);
                dumped++;
            }
        }
        if (g_guide && Guided(id)) g_guide(NULL, id, tgt);
        float* xf = Xform(id);                                        /* the model and its trail follow the flight */
        if (xf)
        {
            memcpy(xf + 12, pos, sizeof pos);
            memcpy(xf + 8, (uint8_t*)inst + 0x24, 4 * sizeof(float));
        }
        if (xf) memcpy(xf + 8, (uint8_t*)inst + 0x24, 4 * sizeof(float));
        float dx = tgt[0] - pos[0], dy = tgt[1] - pos[1], dz = tgt[2] - pos[2];
        int hit = dx * dx + dy * dy + dz * dz <= MISSILE_FUSE * MISSILE_FUSE && now - g_track[k].born >= (DWORD)(GUIDANCE_DELAY * 1000.0f);
        int spent = now - g_track[k].born >= MISSILE_LIFE_MS;
        if (!hit && !spent) continue;
        int r = g_api->spawn_explosion(mod, g_missileBlast ? g_missileBlast : WASP_IMPACT, pos);
        if (hit && g_missileHit) g_api->spawn_explosion(mod, g_missileHit, pos);   /* 0.4.54: its direct hit */
        if (world && g_remove) g_remove(world, id);
        static int logged;
        if (logged++ < 12) g_api->log(mod, "hive: missile %u %s at (%.1f, %.1f, %.1f): W.A.S.P. impact %s", id, hit ? "reached its target" : "ran out of time",
                                      pos[0], pos[1], pos[2], r ? "requested" : g_api->last_log(mod));
        g_track[k].missile = 0;
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)dt; (void)user;
    DWORD now = GetTickCount();
    FlyMissiles(mod, now, dt);
    WatchTags(mod, now);
    {
        /* 0.4.28: what the hold patch has been asked, logged as it changes */
        static LONG asked, hive;
        static int told;
        if ((g_holdAsked != asked || g_holdHive != hive) && told < 12)
        {
            asked = g_holdAsked;
            hive = g_holdHive;
            told++;
            g_api->log(mod, "hive: the hold patch has been asked %ld times, %ld of them for a Hive (the Melta Mine's hold)", asked, hive);
        }
    }
    for (int k = 0; k < 48; k++)
    {
        if (!g_watch[k].id) continue;
        static const DWORD kAt[3] = {100, 600, 1500};
        DWORD age = now - g_watch[k].at;
        if (g_watch[k].step < 3 && age >= kAt[g_watch[k].step]) { Describe(g_watch[k].id, g_watch[k].ours, age / 1000.0f); g_watch[k].step++; }
        if (g_watch[k].step >= 3) g_watch[k].id = 0;
    }
    if (g_scanState >= 1) FlashScan(mod);   /* 0.4.68: the scan's progress and results, with or without a Hive out */
    for (int k = 0; k < 16; k++)
    {
        uint32_t id = g_nades[k].id;
        if (!id) continue;
        float live[3];
        if (!LivePos(id, live))
        {
            /* 0.4.1: not in the transform table yet, or gone (it burst on impact): give it up to 3 s to appear */
            if (now - g_nades[k].at > 3000) g_nades[k].id = 0;
            continue;
        }
        const float* p = live;
        FuseEffects(mod);
        DynamitePackage(mod);
        FlashScan(mod);
        if (!g_nades[k].capDone) g_nades[k].capDone = TwistCap(mod, id, g_nades[k].at, now);
        if (!g_nades[k].thrownAt)
        {
            /* 0.4.27: thrown the moment the inventory no longer holds it (0.4.26: thrown straight down it stayed within
             * THROW_GAP of the Helldiver, counted as held, and never went off) - once it has been seen held */
            {
                uint32_t held = HeldExplosive();
                if (held == id) g_nades[k].seenHeld = 1;
                else if (held != 0xFFFFFFFFu && g_nades[k].seenHeld)
                {
                    g_nades[k].thrownAt = now;
                    float me[3];
                    g_nades[k].releaseZ = g_avatar && LivePos(g_avatar, me) ? me[2] + HAND_HEIGHT : p[2];
                    static int said;
                    if (said++ < 8) g_api->log(mod, "hive: grenade %u left the hand (the inventory holds %u now), %.2f s after it was readied: the pop arms in %u ms",
                                               id, held, (now - g_nades[k].at) / 1000.0f, POP_ARM_MS);
                }
            }

            float me[3];
            if (g_avatar && LivePos(g_avatar, me))
            {
                float gx = p[0] - me[0], gy = p[1] - me[1], gz = p[2] - me[2], gap = sqrtf(gx * gx + gy * gy + gz * gz);
                if (gap > THROW_GAP && gap < 60.0f)
                {
                    g_nades[k].thrownAt = now;
                    g_nades[k].releaseZ = me[2] + HAND_HEIGHT;
                    static int said;
                    if (said++ < 8) g_api->log(mod, "hive: grenade %u thrown (%.1f m from the Helldiver, %.2f s after it was readied): the pop arms in %u ms",
                                               id, gap, (now - g_nades[k].at) / 1000.0f, POP_ARM_MS);
                }
            }
            else if (g_nades[k].haveLast && dt > 0.0f)
            {
                float dx = p[0] - g_nades[k].last[0], dy = p[1] - g_nades[k].last[1], dz = p[2] - g_nades[k].last[2];
                float speed = sqrtf(dx * dx + dy * dy + dz * dz) / dt;
                if (speed > THROW_SPEED && speed < 200.0f)
                {
                    g_nades[k].thrownAt = now;
                    g_nades[k].releaseZ = g_nades[k].last[2];
                    static int said;
                    if (said++ < 8) g_api->log(mod, "hive: grenade %u thrown at %.2f s after it was readied (%.1f m/s): the pop arms in %u ms", id,
                                               (now - g_nades[k].at) / 1000.0f, speed, POP_ARM_MS);
                }
            }
            memcpy(g_nades[k].last, p, sizeof g_nades[k].last);
            g_nades[k].haveLast = 1;
            if (!g_nades[k].thrownAt) continue;   /* still in the hand */
        }
        {
            /* 0.4.3: the user threw a Hive right over a bug and it did not pop: log what the tracker sees */
            static int told;
            static DWORD lastTold;
            if (told < 40 && now - lastTold >= 200)
            {
                float best = 1e9f;
                for (int i = 0; i < g_enemies; i++)
                {
                    const float* q = Where(g_enemy[i]);
                    if (!q) continue;
                    float dx = q[0] - p[0], dy = q[1] - p[1], dz = (q[2] + 0.8f) - p[2], dd = dx * dx + dy * dy + dz * dz;
                    if (dd < best) best = dd;
                }
                g_api->log(mod, "hive: grenade %u at %.2f s: tracked at (%.1f, %.1f, %.1f), nearest enemy %.1f m (of %d known)", id,
                           (now - g_nades[k].at) / 1000.0f, p[0], p[1], p[2], best < 1e8f ? sqrtf(best) : -1.0f, g_enemies);
                told++;
                lastTold = now;
            }
        }
        /* 0.4.5 (the user's rule): the pop is by height, not by enemies. From POP_ARM after the throw, once the grenade is
         * falling and less than POP_HEIGHT above the floor, it pops in the air. There is no floor query, so the floor is
         * estimated: the feet of the enemy standing nearest it sideways (within FLOOR_NEAR), else the thrower's feet
         * (the throw point, which the grenade's record keeps, less HAND_HEIGHT). */
        int pop = 0;
        {
            float floorZ = g_nades[k].releaseZ - HAND_HEIGHT, bestSide = FLOOR_NEAR * FLOOR_NEAR;   /* 0.4.10: from the release point */
            for (int i = 0; i < g_enemies; i++)
            {
                const float* q = Where(g_enemy[i]);
                if (!q) continue;
                float dx = q[0] - p[0], dy = q[1] - p[1], side = dx * dx + dy * dy;
                if (side < bestSide) { bestSide = side; floorZ = q[2]; }
            }
            float lastZ = g_nades[k].lastZ;
            g_nades[k].lastZ = p[2];
            int falling = lastZ != 0.0f && p[2] < lastZ - 0.001f;
            /* 0.4.19: a floor taken from the thrower's feet that the grenade has already dropped well below (thrown down
             * off high ground) is not the floor: no height pop */
            int belowThrower = bestSide >= FLOOR_NEAR * FLOOR_NEAR && p[2] < floorZ - 0.3f;
            (void)falling; (void)belowThrower;
            /* 0.4.41 (the user: the height rule was too inconsistent; the RL-77 Airburst rocket's way): a proximity fuse.
             * Armed POP_ARM_MS after the throw, it pops as soon as an enemy's body (its middle for a tall one, else 0.8 m
             * over its feet) is within PROX_RANGE; otherwise on landing, at rest or at the fuse (below) */
            if (0 && now - g_nades[k].thrownAt >= POP_ARM_MS)   /* 0.4.54: no proximity pop: the Hive is on a fuse */
            {
                float best = PROX_RANGE * PROX_RANGE;
                uint32_t who = 0;
                for (int i = 0; i < g_enemies; i++)
                {
                    const float* q = Where(g_enemy[i]);
                    if (!q) continue;
                    float c[3] = {q[0], q[1], q[2] + 0.8f}, mid[3];
                    float sx = q[0] - p[0], sy = q[1] - p[1];
                    if (sx * sx + sy * sy > 400.0f) continue;   /* 20 m sideways: not worth the body's middle */
                    if (Middle(g_enemy[i], q, mid) && mid[2] - q[2] > 1.5f) memcpy(c, mid, sizeof c);
                    float dx = c[0] - p[0], dy = c[1] - p[1], dz = c[2] - p[2], dd = dx * dx + dy * dy + dz * dz;
                    if (dd < best) { best = dd; who = g_enemy[i]; }
                }
                if (who)
                {
                    pop = 1;
                    static int said;
                    if (said++ < 8) g_api->log(mod, "hive: grenade %u: enemy %u within %.1f m: popped (proximity)", id, who, sqrtf(best));
                }
            }
        }
        if (!pop)
        {
            /* 0.4.24: never a dud (the user's 0.4.23 test: thrown downhill it landed softly and rolled for 7 s, the G-16's
             * impact fuse never firing). A thrown Hive that has moved less than REST_MOVE in REST_MS, or is still about
             * TIMEOUT_MS after the throw, pops where it is. */
            /* 0.4.54: the fuse alone (the real Hive): no pop at rest, only HIVE_FUSE_S after the throw */
            if (!g_nades[k].restAt) { g_nades[k].restAt = now; memcpy(g_nades[k].restRef, p, sizeof g_nades[k].restRef); }
            else if (0 && now - g_nades[k].restAt >= REST_MS)
            {
                float dx = p[0] - g_nades[k].restRef[0], dy = p[1] - g_nades[k].restRef[1], dz = p[2] - g_nades[k].restRef[2];
                float moved = sqrtf(dx * dx + dy * dy + dz * dz);
                if (moved < REST_MOVE && now - g_nades[k].thrownAt >= 600) pop = 2;
                g_nades[k].restAt = now;
                memcpy(g_nades[k].restRef, p, sizeof g_nades[k].restRef);
            }
            if (now - g_nades[k].thrownAt >= (DWORD)((HIVE_FUSE_S + 1.0f) * 1000.0f)) pop = 3;   /* 0.4.56: the game's fuse pops it; this only if it did not */
            if (pop)
            {
                static int said;
                if (said++ < 8) g_api->log(mod, "hive: grenade %u %s: popped where it is", id, pop == 2 ? "has come to rest" : "outlived its fuse (the game's did not fire)");
            }
        }
        if (!pop) continue;
        float at[3] = {p[0], p[1], p[2]};
        int r = g_api->spawn_explosion(mod, g_pop, at);
        void* world = g_entities ? *(void* const*)g_entities : NULL;
        if (r && world && g_remove) g_remove(world, id);
        static int logged;
        if (logged++ < 8) g_api->log(mod, "hive: grenade %u low over the floor at (%.1f, %.1f, %.1f): popped (%s)%s", id, at[0], at[1], at[2],
                                     r ? "requested" : g_api->last_log(mod), r && world && g_remove ? ", grenade removed" : "");
        g_nades[k].id = 0;
    }
}

void hive_tick(void) {}

/* 0.4.54: the wiki's numbers on the Hive's own damage rows, and its fuse: the G-16 copy no longer goes off on impact
 * (Throwable +0x154, 1 on the G-16, taken in 0.4.19 to be its impact trigger), and its game fuse is set a little past
 * the mod's (the mod pops it at HIVE_FUSE_S; the game's fuse is the fallback) */
static void SetDamage(HfMod* mod, uint32_t id, const char* what, int dmg, uint32_t ap, uint32_t demo, uint32_t stagger, uint32_t push)
{
    if (!id) return;
    static const HfField kStd = HF_FIELD(DamageInfo, standard_damage), kDur = HF_FIELD(DamageInfo, durable_damage),
                         kDemo = HF_FIELD(DamageInfo, demolition), kStag = HF_FIELD(DamageInfo, stagger), kPush = HF_FIELD(DamageInfo, push_force);
    static const HfField kAp[4] = {HF_FIELD_AT(DamageInfo, armor_penetration, 0), HF_FIELD_AT(DamageInfo, armor_penetration, 1),
                                   HF_FIELD_AT(DamageInfo, armor_penetration, 2), HF_FIELD_AT(DamageInfo, armor_penetration, 3)};
    HfValue d = HF_I32(dmg), a = HF_U32(ap), de = HF_U32(demo), st = HF_U32(stagger), pu = HF_U32(push);
    int ok = 0, n = 0;
    ok += g_api->set_live(mod, (HfRef)id, &kStd, &d, 0) != 0; n++;
    ok += g_api->set_live(mod, (HfRef)id, &kDur, &d, 0) != 0; n++;
    for (int i = 0; i < 4; i++) { ok += g_api->set_live(mod, (HfRef)id, &kAp[i], &a, 0) != 0; n++; }
    ok += g_api->set_live(mod, (HfRef)id, &kDemo, &de, 0) != 0; n++;
    ok += g_api->set_live(mod, (HfRef)id, &kStag, &st, 0) != 0; n++;
    ok += g_api->set_live(mod, (HfRef)id, &kPush, &pu, 0) != 0; n++;
    g_api->log(mod, "hive: %s damage %u: %d, AP%u, demolition %u, stagger %u, push %u: %d of %d set", what, id, dmg, ap, demo, stagger, push, ok, n);
}
static void Tune(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    SetDamage(mod, g_popDamage, "pop", 100, 2, 10, 10, 7);
    SetDamage(mod, g_missileDamage, "missile blast", 400, 3, 30, 25, 50);
    SetDamage(mod, g_missileHitDamage, "missile direct hit", 150, 4, 30, 35, 25);
    uint64_t e = g_weapon ? g_api->weapon_entity(g_weapon) : 0;
    uint32_t sz = 0;
    uintptr_t t = e ? g_api->component_record("ThrowableComponentData", e, &sz) : 0;
    if (t && sz > 0x158)
    {
        uint32_t was = *(const uint32_t*)(t + 0x154), zero = 0;
        (void)zero;   /* 0.4.56: the G-12's own value, left as it is */
        g_api->log(mod, "hive: Throwable +0x154 %u (the G-12's)", was);
    }
    else g_api->log(mod, "hive: no Throwable record of its own yet (%p): impact trigger left", (void*)t);
    if (e)
    {
        static const HfField kFuse = HF_FIELD(Explosive, explosion_delay);
        HfValue f = HF_F32(HIVE_FUSE_S);
        int r = g_api->set_live(mod, (HfRef)e, &kFuse, &f, 0);
        g_api->log(mod, "hive: the game's fuse %.1f s: %s", (double)HIVE_FUSE_S, r ? "set" : "REFUSED");
    }
}

int hive_init(const HfApi* hf, HfMod* mod)
{
    g_api = hf;
    g_mod = mod;
    if (hf->version < 17 || hf->size <= offsetof(HfApi, add_explosion))
    {
        hf->log(mod, "hive: needs HellForge mod SDK 17 (own explosion types): the BE-3 Hive is not added");
        return 1;
    }
    HfExplosion x;
    memset(&x, 0, sizeof x);
    x.size = sizeof x;
    /* 0.4.8 (the user's ask): the pop is the smallest blast the game has, dealing no damage: a copy of the Helldiver
     * Dummy pop (147) at 0.1 / 0.3 / 0.3 m, with a damage row of its own scaled to 0.0001 (HfDamage scales standard and
     * durable damage; 0 would mean unchanged) */
    HfDamage dmg;
    memset(&dmg, 0, sizeof dmg);
    dmg.size = sizeof dmg;
    dmg.base = HF_DAMAGE_G16_IMPACT_DETONATION;
    dmg.name = "giblett/helldrivers/hive_pop_damage";
    dmg.scale = 1.0f;   /* 0.4.54: set to the wiki's 100 when the tables are ready (Tune) */
    uint32_t popDamage = hf->add_damage(mod, &dmg);
    g_popDamage = popDamage;
    x.base = HF_EXPLOSION_P33_MISSILE_PISTOL_IMPACT;   /* 0.4.9: the Dummy pop showed nothing */
    x.name = "giblett/helldrivers/hive_pop";
    x.damage = popDamage;
    x.inner_radius = 1.0f;   /* 0.4.54: the wiki's 1 / 2 / 2 m */
    x.outer_radius = 2.0f;
    x.shockwave_radius = 2.0f;
    g_pop = hf->add_explosion(mod, &x);
    hf->log(mod, "hive: the pop: explosion %u, a copy of the P-33 Missile Pistol impact (154) at 1 / 2 / 2 m, damage %u%s", g_pop, popDamage,
            popDamage ? "" : " - the damage row was REFUSED (the pop deals its base's damage)");

    {
        /* 0.4.54: the missiles' own blast and direct hit (were the W.A.S.P.'s impact, 373) */
        HfDamage md = {sizeof md, HF_DAMAGE_STAX3_W_A_S_P_LAUNCHER_AND_1_OTHER, "giblett/helldrivers/hive_missile_damage", 1.0f};
        g_missileDamage = hf->add_damage(mod, &md);
        HfExplosion mb = {sizeof mb, WASP_IMPACT, "giblett/helldrivers/hive_missile_blast", g_missileDamage, 2.5f, 5.0f, 7.5f, 0};
        g_missileBlast = g_missileDamage ? hf->add_explosion(mod, &mb) : 0;
        HfDamage hd = {sizeof hd, HF_DAMAGE_STAX3_W_A_S_P_LAUNCHER_AND_1_OTHER, "giblett/helldrivers/hive_missile_hit_damage", 1.0f};
        g_missileHitDamage = hf->add_damage(mod, &hd);
        HfExplosion mh = {sizeof mh, HF_EXPLOSION_P33_MISSILE_PISTOL_IMPACT, "giblett/helldrivers/hive_missile_hit", g_missileHitDamage, 0.3f, 0.6f, 0.6f, 0};
        g_missileHit = g_missileHitDamage ? hf->add_explosion(mod, &mh) : 0;
        hf->log(mod, "hive: missile blast %u (damage %u), direct hit %u (damage %u)", g_missileBlast, g_missileDamage, g_missileHit, g_missileHitDamage);
    }
    HfWeapon w;
    memset(&w, 0, sizeof w);
    w.size = sizeof w;
    w.base = HF_ITEM_G12_HIGH_EXPLOSIVE;   /* 0.4.60: the G-12 again (the G-16 copy of 0.4.59 still went off on contact); its spark replaced (DynamiteFuse) */
#ifdef HIVE_DYNAMITE_TEST   /* 0.4.64 test: the dynamite's own model, to see whether its flash plays on the Hive at all */
    w.unit = "content/fac_helldivers/equipment/throwables/dynamite/dynamite";
#else
    w.unit = HIVE_UNIT;
#endif
    w.designation = "BE-3";
    w.name = "Hive";
    w.description = "A thrown weapon system that deploys a swarm of micro-missiles. The missiles will autonomously lock on to targets and "
                    "strike them. Disengaging the safety of the device waives the Ministry of Defence from any liability.";
    w.own_all = 1;
    g_weapon = hf->add_weapon(mod, &w);
    hf->log(mod, "hive: BE-3 Hive weapon %08x (G-12 High Explosive copy, unit " HIVE_UNIT "), pop explosion %u; missiles: the W.A.S.P.'s "
            "projectile %u through FireProjectile", g_weapon, g_pop, WASP_PROJECTILE);
    if (!g_weapon || !g_pop) { hf->log(mod, "hive: something above was refused: the BE-3 Hive is not added"); return 1; }

    uint64_t entity = hf->weapon_entity(g_weapon);
    {
        static const HfField kExplosion = HF_FIELD(Explosive, explosion);
        HfValue v = HF_U32(g_pop);
        int r = entity ? hf->set_field(mod, (HfRef)entity, &kExplosion, &v) : 1;
        hf->log(mod, "hive: the grenade's explosion set to %u at definition: %s", g_pop, r == 0 ? "queued" : "REFUSED");
        /* 0.4.56: the game's own fuse, HIVE_FUSE_S from the throw (the G-12's is 3.5 s) */
        static const HfField kFuse = HF_FIELD(Explosive, explosion_delay);
        HfValue f = HF_F32(HIVE_FUSE_S);
        int q = entity ? hf->set_field(mod, (HfRef)entity, &kFuse, &f) : 1;
        hf->log(mod, "hive: its fuse %.1f s at definition: %s", (double)HIVE_FUSE_S, q == 0 ? "queued" : "REFUSED");
    }
    {
        /* 0.4.36: the G-16 Impact's own overhand throw (0.4.31), but its launch curve reaches HIVE_THROW_M as before
         * 0.4.31 (the user: the G-16's 20 m was too far) */
        static const HfField kDistMax = HF_FIELD(Throwable, launch_distance_max);
        HfValue d = HF_F32(HIVE_THROW_M);
        int r = hf->set_field(mod, (HfRef)entity, &kDistMax, &d);
        hf->log(mod, "hive: the G-16's throw, launch curve to %.0f m: %s", (double)HIVE_THROW_M, r == 0 ? "queued" : "REFUSED");
    }
    {
        /* 0.4.54 (the wiki): 4 carried, 4 at the start, 2 from each resupply */
        static const HfField kStart = HF_FIELD(Throwable, starting_count), kMax = HF_FIELD(Throwable, max_count),
                             kSupply = HF_FIELD(Throwable, count_from_supply);
        HfValue three = HF_U32(HIVE_CARRIED), two = HF_U32(HIVE_FROM_SUPPLY);
        int a = hf->set_field(mod, (HfRef)entity, &kMax, &three);
        int b = hf->set_field(mod, (HfRef)entity, &kStart, &three);
        int c = hf->set_field(mod, (HfRef)entity, &kSupply, &two);
        hf->log(mod, "hive: counts: carried %u (%s), at the start %u (%s), from a resupply %u (%s)", HIVE_CARRIED, a == 0 ? "queued" : "REFUSED",
                HIVE_CARRIED, b == 0 ? "queued" : "REFUSED", HIVE_FROM_SUPPLY, c == 0 ? "queued" : "REFUSED");
    }
    {
        HfEntity m;
        memset(&m, 0, sizeof m);
        m.size = sizeof m;
        m.base = WASP_MISSILE;
        m.name = "giblett/helldrivers/hive_missile";
        m.own_all = 1;
        g_missileEnt = hf->add_entity(mod, &m);
        hf->log(mod, "hive: the Hive's own W.A.S.P. missile: entity %016llx%s", (unsigned long long)g_missileEnt,
                g_missileEnt ? "" : " - REFUSED (the W.A.S.P.'s own missile is spawned, untuned)");
    }
    if (hf->size >= offsetof(HfApi, rpc_listen) + sizeof hf->rpc_listen && hf->rpc_listen)
    {
        hf->rpc_listen(mod, HF_RPC_SET_TAG, PingRpc, NULL, 0);
        hf->rpc_listen(mod, HF_RPC_ADD_TEAMMATE_MARKER, PingRpc, NULL, 0);
    }
    hf->subscribe(mod, HF_ON_EXPLOSION, Pop, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->subscribe(mod, HF_ON_KILL, Killed, NULL, 0);
    hf->subscribe(mod, HF_ON_WEAPON, Held, NULL, 0);
    if (HOLD_DIAG)
    {
        int a = hf->hook_function(mod, "UnitAnimationFindVariable", (void*)FindVarHook, (void**)&g_findVar, 0);
        hf->log(mod, "hive: hold watch hooks: find variable %s (set variable: at the game's load)", a == 0 ? "in" : "REFUSED");
    }
    hf->subscribe(mod, HF_ON_DAMAGE, Damaged, NULL, 0);
    hf->on(mod, HF_EVENT_GAME_LOADED, Loaded, NULL);
    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Tune, NULL);
    hive_icon_start(hf, mod);   /* 0.4.39: its own HUD silhouette (hive_icon.c) */
    return 0;
}
