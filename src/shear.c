/* Helldrivers Warbond: the LAS-22 Shear as a HellForge weapon (0.4.27, the user's ask: more attachments and levels).
 *
 * Until 0.4.26 the Shear was the game's own cut LAS-22 (entity 7E3145A5BAA4B948, loadout 7DE53646) listed as an item: it
 * has the Scythe's five attachment slots (0.4.26's log) but no mastery track, so no levels and no unlocks. A HellForge
 * weapon gets its base's attachments and a mastery of its own (docs/modding/content.md "Mastery"), so the Shear is now
 * add_weapon's copy of the LAS-5 Scythe (loadout E673DCC8: its attachments and levels) with
 *   - its model: a copy of the Shear's unit (hellforge-data.json, package giblett/helldrivers/las22_shear), and
 *   - its behaviour: at entities-ready the Shear's own records (beam, weapon data, heat, reload, loadout entry, the
 *     packages that load its model) are copied byte for byte over the copy's own, the Scythe's WeaponCustomization (the
 *     mastery) kept; 0.4.28: its WeaponCustomization head is the Shear's, offering sights and grips only.
 * The warbond sells it by its unit name, as before. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"

#define SHEAR_ENTITY 0x7E3145A5BAA4B948ull   /* the game's cut LAS-22 Shear */
#define SCYTHE_ITEM 0xE673DCC8u              /* LAS-5 Scythe's loadout id (arsenal.tsv) */
#define SHEAR_UNIT "giblett/helldrivers/las22_shear"

static const HfApi* g_sapi;
static uint32_t g_shear;

static void ShearReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    static int once;
    if (once++ || !g_shear) return;
    uint64_t e = g_sapi->weapon_entity(g_shear);
    static const char* const kCopy[] = {"BeamWeaponComponentData", "WeaponDataComponentData", "WeaponHeatComponentData",
                                        "WeaponReloadComponentData", "LoadoutEntryComponentData", "LoadoutPackageComponentData"};
    for (size_t c = 0; c < sizeof kCopy / sizeof kCopy[0]; c++)
    {
        uint32_t ss = 0, ds = 0;
        uintptr_t src = g_sapi->component_record(kCopy[c], SHEAR_ENTITY, &ss);
        uintptr_t dst = e ? g_sapi->component_record(kCopy[c], e, &ds) : 0;
        if (!src || !dst || ss != ds)
        {
            g_sapi->log(mod, "shear: %s: the Shear's %s, the copy's %s: not copied", kCopy[c], src ? "found" : "MISSING", dst ? "found" : "MISSING");
            continue;
        }
        int diff = 0;
        for (uint32_t b = 0; b < ss; b++) if (((const uint8_t*)src)[b] != ((const uint8_t*)dst)[b]) diff++;
        g_sapi->write(dst, (const void*)src, ss);
        g_sapi->log(mod, "shear: %s: the Shear's record copied (%u bytes, %d differed from the Scythe's)", kCopy[c], ss, diff);
    }
    {
        /* 0.4.28 (the user's ask; 0.4.27 crashed in a mission, taken to be the Scythe's heat sinks on the Shear): the
         * Shear's own default attachments and attachment models (WeaponCustomization +0x00 .. +0xA8: defaults
         * {slot, item} x 10, the slot list at +0x50, the attachment units from +0x78), and only sights (slot 2) and
         * grips (slot 1, the underbarrel) offered. The copy's mastery package, past +0xA8, stays its own. */
        uint32_t ss = 0, ds = 0;
        uintptr_t src = g_sapi->component_record("WeaponCustomizationComponentData", SHEAR_ENTITY, &ss);
        uintptr_t dst = e ? g_sapi->component_record("WeaponCustomizationComponentData", e, &ds) : 0;
        if (src && dst && ss == ds && ss >= 0xA8)
        {
            uint8_t head[0xA8];
            memcpy(head, (const void*)src, sizeof head);
            static const uint32_t kSlots[10] = {2, 1, 0, 0, 0, 0, 0, 0, 0, 0};
            memcpy(head + 0x50, kSlots, sizeof kSlots);
            g_sapi->write(dst, head, sizeof head);
            g_sapi->log(mod, "shear: WeaponCustomization: the Shear's default attachments and models; offered: sights and grips only");
        }
        else g_sapi->log(mod, "shear: WeaponCustomization: the Shear's %s, the copy's %s: attachments left as the Scythe's", src ? "found" : "MISSING",
                         dst ? "found" : "MISSING");
    }
}

int shear_init(const HfApi* hf, HfMod* mod)
{
    g_sapi = hf;
    HfWeapon w;
    memset(&w, 0, sizeof w);
    w.size = sizeof w;
    w.base = SCYTHE_ITEM;
    w.unit = SHEAR_UNIT;
    w.designation = "LAS-22";
    w.name = "Shear";
    w.description = "A rapid-cycling laser rifle that sweeps a cutting beam across its targets. Never needs reloading, but "
                    "overheats if fired too long.";
    w.own_all = 1;
    g_shear = hf->add_weapon(mod, &w);
    hf->log(mod, "shear: LAS-22 Shear as a weapon of its own: loadout %08x (a copy of the LAS-5 Scythe with the Shear's model and records)%s",
            g_shear, g_shear ? "" : " - REFUSED");
    if (!g_shear) return 1;
    hf->on(mod, HF_EVENT_ENTITIES_READY, ShearReady, NULL);
    return 0;
}
