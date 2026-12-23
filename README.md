# Helldrivers Warbond 0.4.71 (HellForge)

The game's **Helldrivers** warbond for HellForge, bought with medals in the Acquisition Center. Arrowhead charges for
this warbond on the live game, so the mod follows HellForge's account sync: a player who has not bought it and synced
sees the mod as PREMIUM: LOCKED, with the LAS-22 Shear and the FRV boosters locked.

| Page | Item | Medals |
|---|---|---|
| 1 | KDM-763 Pacesetter armour (Kinetic Displacement Mitigation) | 45 |
| 1 | KDM-763 Pacesetter helmet | 30 |
| 1 | LAS-22 Shear | 35 |
| 1 | FRV Support: Gunner and Incinerator boosters | 45 each |
| 1 | Vector of Victory cape | 8 |
| 1 | Vector of Victory banner | 2 |
| 2 (opens at 160) | KDM-73 Dragoon armour (Kinetic Displacement Mitigation) | 55 |
| 2 | KDM-73 Dragoon helmet | 45 |
| 2 | BE-3 Hive grenade | 45 |
| 2 | HELLDRIVER title | 20 |
| 2 | Podium of Prosperity cape | 25 |
| 2 | FRV Support: Supply booster | 55 |
| 2 | Podium of Prosperity banner | 7 |

Every player in a lobby needs this mod: the boosters change how the game numbers boosters.

## Needs
- HellForge 0.5.0-beta or later.
- **Hellforge Cosmetics 1.2.15** or later, or none: 1.2.14 and older paint their HELLFORGE card over the Podium of
  Prosperity banner and their HELLFORGER title over HELLDRIVER.
- **Cut Content Adder**: turn its "Helldriver Warbond [Armors & Capes]" and "LAS-22 Shear" options off. It hands those
  items out for free, so the warbond would show them as already claimed.
- No Steam copy of HELLDIVERS 2: everything taken from the live game ships inside the mod.

## The LAS-22 Shear
The game's own Shear, with a customise page. It levels up on its own (25 levels) and has the LAS-5 Scythe's sights,
underbarrels and weapon paints at the Scythe's levels and prices. Its three heat sinks are its own (Standard, Extended, Rapid)
and are all available as soon as you own the Shear. It has no muzzle choice; neither does the Scythe.

## The BE-3 Hive
A copy of the G-12 High Explosive on a 3 s fuse, with Arrowhead's own Hive model and HUD icon from the live game. When
it is readied its arming cap twists. When it pops (100 damage, AP2) it looses six W.A.S.P. missiles with the live
Hive's missile trail. Each missile homes on the nearest enemy within 40 m (400 blast at AP3, plus a 150 AP4 direct
hit), or on the nearest enemy structure (fabricators, bug holes, spawners) when no enemy is in range. SEAF troops and
civilians are never targeted. You carry 4 and get 2 from each resupply.

The live Hive's flashing arming light is not in yet. It is a particle effect (0xA7C86CBBEFC68877) played at the
model's `fx_socket`, and mods cannot spawn particles. The diagnostic builds are searching for the game data that
plays it.

## How it works
- **Items:** build 25480438 already holds every item except the boosters, but none is in the catalogue. The mod
  registers each as a copy of a catalogue item of the same kind, and `hellforge-warbonds.json` sells them.
- **Boosters** (`src/frv_boosters.c`, `src/fb_patch.c`): see `README-boosters.md`.
- **The Shear's customise page** (`src/shear.c`): HellForge already serves the Shear a mastery package copied from the
  Scythe's. The mod points the Shear's record at it, and swaps the Scythe's heat sinks for the Shear's.
- **The Hive** (`src/hive.c`, `src/hive_icon.c`): the model is `models/be3_hive.glb`, made by
  `tools/make_real_hive_model.py` from filediver's export of unit 0xE979A7ADA13B26FD. Its textures are in `data-src/`.
  `data/5795e99a988d10b7.patch_0` holds the live missile and flash effects. That patch is the game's own bytes, so do
  not run Prepare for sharing on the mod.

## Log
`mod-giblett.helldrivers-warbond.log` in the session folder. Hive lines start with `hive:`, the Shear's with `shear:`.

## Significant changes
- **0.4.71:** the Hive launches its missiles every session. Whether it did depended on the order the game loaded its data
  in. The memory scan of 0.4.67 to 0.4.69 is gone.
- **0.4.70:** the LAS-22 Shear can be customised and levels up.
- **0.4.69:** diagnostic builds (0.4.67 on) scan game memory for whatever plays the flashing lights. 0.4.66's own glow
  never drew: a HellForge shader does not draw as a material on a model.
- **0.4.66:** the cap twist works again on HellForge 0.5, which stopped offering two of the functions it used.
- **0.4.63:** HellForge 0.5 support: the Super Credit pickups are gone, because 0.5 refuses them and dropped the whole
  warbond.
- **0.4.62:** with no enemy in range, the Hive's missiles go for enemy structures.
- **0.4.60:** the Hive's fuse spark is gone (it uses the dynamite's fuse ability).
- **0.4.57:** the Hive's arming cap twists as in the live game.
- **0.4.56:** the Hive is built on the G-12 (a real 3 s fuse) instead of the G-16 Impact, and has the live HUD icon.
- **0.4.55:** the Hive's missiles have the live Hive's missile trail.
- **0.4.54:** prices, pages and Hive stats follow the wiki.
- **0.4.52:** the Hive leaves SEAF troops alone.
- **0.4.50:** Arrowhead's own Hive model ships inside the mod, so no Steam copy of the game is needed.
- **0.4.48:** the warbond is premium, following the account sync.
- **0.4.25:** the HELLDRIVER title.
- **0.4.5:** the Hive's missiles lock on to enemies.
- **0.3.0:** the BE-3 Hive.
- **0.2.0:** the FRV boosters join this mod (remove the old `frv-boosters-*.zip`). The warbond gets its own card art.
