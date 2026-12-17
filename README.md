# Helldrivers Warbond 0.4.69 (HellForge)

**0.4.69 (diagnostic):** the memory scan logs each place as soon as it finds one, and its progress every 5 s (0.4.68
found 3 places in its first 4 GB, which were lost when the game closed 30 s in).

**0.4.68 (diagnostic):** 0.4.67's memory scan had not finished 24 s in, and wrote its results only with a Hive out. It
now reads only the game's heaps, skips most places on one lookup, logs its progress every 10 s, and writes its results
as soon as it finishes.

**0.4.67 (diagnostic):** 0.4.66's light joint turned on as planned but drew nothing: a shader material does not draw on
a model's mesh. The live Hive's flash is particle effect 0xA7C86CBBEFC68877 (2 s, built like the dynamite's
dynamite_flash_5_sec); neither unit, no component record and not game.dll names these effects. So with the first Hive in
the hand the mod reads the game's memory once, in the background, for the ids of the dynamite's three flashes and the
Hive's, and logs each place it finds them ("hive: flash scan"), to find the data that plays them and on which joint.

**0.4.66:** the BE-3 Hive blinks a red arming light on its cap from the moment it arms until it goes off. The live
Hive's (and the dynamite's) flash is a particle effect, which a mod cannot spawn, so the light is the Hive's own: a
small glow on the model at `fx_socket` (tools/add_hive_light.py), drawn by a HellForge shader (shaders/hive_light.hlsl,
2.5 blinks a second), hidden until the mod shows it at the arming. HellForge 0.5 no longer offers UnitHasNode and
UnitNode by name, which had silently stopped the cap twist; both are now taken from the engine's Unit table. The
0.4.64 and 0.4.65 tests (the Hive drawn as the dynamite) lost the Hive and are gone. Note: a mod with a shader counts as
unchecked for HellForge's mod sync, so friends get it through a Steam friend or by pressing TRUST.

**0.4.63:** the two 100 Super Credit pickups are gone from the warbond: HellForge 0.5.0-beta refuses Super Credits as
warbond items (and the "forgeCredits" key), and the refusal dropped the whole warbond.

**0.4.62:** with no enemy within 40 m, the Hive's missiles go for enemy structures instead: anything spawned with an
AiSpawner or Bughole record (fabricators, bug holes, Illuminate spawners), nearest first. Each structure kind is logged
once ("hive: structure kind").

**0.4.61:** 0.4.60's dynamite fuse ability took the spark away but showed no light: its effect (dynamite_flash_5_sec)
lives in the dynamite's loadout package, which nothing loaded. The mod now loads and holds that package
(0x3C14455D53DB72FE) for the session.

**0.4.60:** back on the G-12 (0.4.59's G-16 copy still went off on contact). 0.4.59's log showed the G-12's and
G-16's records differ in the Explosive record's armed ability (1215 against 1218), the ability a grenade runs once set
off: the Hive's now runs the TED-63 Dynamite's, whose fuse is its flashing light, in place of the G-12's spark.

**0.4.59:** the Hive is a G-16 Impact copy again (the G-12 base carried its fuse spark, which is in none of its records:
0.4.57 and 0.4.58 found no effect there to change). Once its records exist (entities ready) it is put on a fuse: its
Explosive record's 3 s fuse and no impact explosion, its Throwable +0x154 the G-12's. The log lists every word the
G-12's and G-16's records differ in, beside the Hive's.

**0.4.58:** the fuse effect's slot is found from the TED-63 Dynamite (its fuse effect is its flashing light,
dynamite_flash_*_sec): wherever the dynamite's records name it, the Hive's own record takes the live Hive's flashing
light in place of the G-12's spark. 0.4.57's search (loaded particles in the Hive's records) found none.

**0.4.57:** the Hive arms as in the live game: readied, its arming cap turns (the live clip's keys, played by the mod on
the model's new `arming_cap` joint; tools/make_real_hive_model.py now splits the cap off LOD 0 from the skinned export).
The G-12's fuse effects (particle references in the Hive's records that the G-16's lack) become the live Hive's
flashing light (0xA7C86CBBEFC68877, shipped beside the missile effect in data/5795e99a988d10b7.patch_0); the log lists
every particle reference it found.

**0.4.56:** the BE-3 Hive is built on the G-12 High Explosive (a fuse grenade) instead of the G-16 Impact, which went
off on contact: the game's own fuse sets it off 3 s after the throw (the mod pops it only if that fails, a second
later), and it takes the G-12's physics. Its HUD icon is the live game's (weapon_throwable_wasp_grenade_icon_hud,
0x4B64034701FD6A1E, from Steam build 26926980; BC1 80 x 72, as the game has it).

**0.4.55:** the Hive's missiles wear the live game's Hive missile effect (particles 0xB0DE09DBB0D6F242 from Steam build
26926980, built into data/5795e99a988d10b7.patch_0, the W.A.S.P.'s bundle) in place of the W.A.S.P.'s small trail. The
patch is the game's bytes: do not run Prepare for sharing on the mod.

**0.4.54:** the BE-3 Hive and the warbond follow the wiki (helldivers.wiki.gg, BE-3 Hive and Helldrivers Essential
Warbond). The Hive is on a 3 s fuse (no proximity, impact or at-rest pop); its pop deals 100 (1 / 2 m, AP2), each
missile's blast 400 (2.5 / 5 / 7.5 m, AP3) plus a 150 AP4 direct hit; it looks for targets within 40 m; 4 carried and
at the start, 2 from a resupply; an 11 m throw like the G-48's; the game's armoury description. The warbond's prices
and pages are the game's: page 2 opens at 160 medals, FRV Support: Supply moves to page 2, and each page has its
100 Super Credits (Forge Credits on HellForge).

**0.4.53:** the Hive's base_data texture is bc3, not bc7, so older HellForge builds (which know rgba8, bc1, bc3, bc4
and bc5 only) install the mod instead of refusing it ("format is rgba8, bc1, bc3, bc4, bc5").

**0.4.52:** the BE-3 Hive no longer targets SEAF troops, and they do not pop it: Super Earth's AI (the SEAF trooper,
plus cha_seaf and civilians) is left out of its enemy list by entity resource. The log names each AI kind the Hive may
target once ("hive: target kind ..."), so a SEAF variant still targeted can be added.

**0.4.51:** mod icon (icon.png, the yellow crash-test head) on HellForge's Mods page.

**0.4.50:** the real BE-3 Hive ships inside the mod, so no player needs HELLDIVERS 2 from Steam for it. Its mesh
(LOD 0 to 4 and shadows, the closed drum, the game's own frame) is models/be3_hive.glb, made by
tools/make_real_hive_model.py from filediver's export; its base_data, two id-mask layers and colour LUT (exact
half-float values, tools/hive_real_lut_rows.json) are the game's own, decoded into data-src/. HellForge builds them on
the Liberator material template with the G-16's physics, as the Meshy model was built.

**0.4.49:** the BE-3 Hive is Arrowhead's own model now, taken from the game as Steam has it (unit 0xE979A7ADA13B26FD,
with its bones, state machine and two animations; package 24faedcdaeeaceaa in the live build). Its body material is
in a format HellForge cannot read, so it is rebuilt as a copy of the Liberator's material (the same template) with the
Hive's own base_data, id masks and colour LUT. The Meshy model and its textures are gone. HellForge fetches the
Steam resources once (GET THEM FROM STEAM on the Mods page).

**0.4.48:** Arrowhead now charges for the Helldrivers warbond (700 Super Credits), so the mod follows the account sync:
the manifest's `premium` list names the warbond's item (`item:122823521`), and the warbond card takes the premium look.
A player who has not bought it and synced sees the mod as PREMIUM: LOCKED, with the Shear and the FRV boosters locked.

**0.4.47:** back to the hand-made booster table (fb_patch.c, as in 0.4.43, which ran on the 0.6 nightly) and the
warbond's three booster cells, bought as before; add_booster is not used. Kept from 0.4.45: the FRV stratagem copies'
own "selectable" bit cleared, so the stratagem picker shows one set of FRVs, and Resupply's shared cooldown type read
through get_live.

**0.4.46:** the FRV SUPPORT boosters are every player's again, and off the warbond. HellForge 0.6 left 0.4.45's three
booster cells out ("the game's catalogue has no such item": add_booster's items are not in the catalogue the warbonds
are built from), and the progression's bought list read 0 purchases, so the gate hid all three boosters.

**0.4.45:** the warbond sells each FRV SUPPORT booster's own item (mixId: its add_booster name's id), so its cell shows
the booster's name and icon (0.4.44's token items had no booster row: dots). A booster shows in the picker once its
warbond item is in the player's purchases (the progression's bought list; HasCatalogueItem was refused). The FRV
stratagem copies leave the stratagem picker: their own rows' "selectable" bit is cleared (stratagem_row gives a mod's
own rows only, so the old code that read LATOneshot_Booster's row never ran), and Resupply's cooldown type is read
through get_live.

**0.4.44:** the FRV SUPPORT boosters through HellForge's own booster call (SDK 21, add_booster, the 0.6 nightly) when
it has one: no more moved booster table, SetBooster stub or text hook there (they stay for older HellForge). The
warbond's three booster items are now purchase tokens: each booster shows in the loadout's picker only once its token
is held (the game's HasCatalogueItem); its row grants the FRV stratagem and keeps the booster's own icon materials.

**0.4.43:** the BE-3 Hive: 3 carried (and at the start), 2 from each resupply (its Throwable record's counts).

**0.4.42:** the HUD icon, properly: a grenade's encyclopedia record names its icon material directly (the G-16's
897F70D97E28705F), not an atlas sprite. hellforge-data.json copies that material with the user's icon in slot
0x3AA8B87E (giblett/helldrivers/be3_hive/hud_icon, archive 007e093ca718ca1a), and src/hive_icon.c makes the Hive's
record name it. The atlas search and its page are gone.

# Helldrivers Warbond 0.4.41 (HellForge)

**0.4.41:**
- **Proximity fuse** (the user: the height rule was too inconsistent; the RL-77 Airburst rocket's way): armed 0.25 s
  after the throw, the Hive pops as soon as an enemy's body is within 6 m; otherwise on landing, at rest or at the
  3 s fuse. The RL-77's projectile row is logged against a plain rocket's, to match its reach.
- **HUD icon:** 0.4.40 never found the G-16's atlas record (it looked only in private read-write memory); every
  readable region is searched now, and where the G-16's sprite id is named is logged.

# Helldrivers Warbond 0.4.40 (HellForge)

**0.4.40:** the Hive's HUD silhouette is the user's own icon (data-src/hive_hud_icon_src.png, traced to
data-src/hive_hud_silhouette.png), drawn at the G-16's height and its own proportions.

# Helldrivers Warbond 0.4.39 (HellForge)

**0.4.39:** the BE-3 Hive's own HUD silhouette: a simple mug shape (drum, two caps, the handle loop;
tools/make_hive_icon.py -> data-src/hive_hud_silhouette.png, in the HUD atlas's archive d88cc00669d53c0c). The game
never reads a mod's atlas, so src/hive_icon.c borrows a sprite of the game's atlas that nothing names (every atlas
sprite id looked for in memory), points its record at the Hive's page, and makes the Hive's encyclopedia record name it.

# Helldrivers Warbond 0.4.38 (HellForge)

**0.4.38:** the boosters' descriptions in the style of the game's EAT booster: "The M-10x ... FRV stratagem is available
to all Helldivers, with unlimited deployments on a cooldown shared by the squad."

# Helldrivers Warbond 0.4.37 (HellForge)

**0.4.37:**
- **Boosters renamed** FRV SUPPORT: GUNNER / SUPPLY / INCINERATOR: every Helldiver gets the FRV stratagem with
  unlimited uses, on a cooldown the squad shares (Resupply's cooldown type, row +0x94); descriptions to match.
- **BE-3 Hive description:** "Bursts mid-air over the target zone, launching a volley of seeker munitions that home in
  on hostiles within range."

# Helldrivers Warbond 0.4.36 (HellForge)

**0.4.36:** the model's turn eased back 20 degrees (ROT_Z 280), and the throw's launch curve back to 12 m (as before
0.4.31; still the G-16's overhand throw).

# Helldrivers Warbond 0.4.35 (HellForge)

**0.4.35:** the model turned 30 degrees anticlockwise about the vertical (ROT_Z 300) and moved 5 cm further from the
hand (OFFSET +0.248 m along game +Y).

# Helldrivers Warbond 0.4.34 (HellForge)

**0.4.34:** the model 5 cm further from the hand (OFFSET +0.198 m along game +Y).

# Helldrivers Warbond 0.4.33 (HellForge)

**0.4.33:** the model's half-length move reversed (+0.148 m along game +Y): 0.4.32's went the wrong way.

# Helldrivers Warbond 0.4.32 (HellForge)

**0.4.32:** the model moved half its length (0.148 m) further out along the drum, out of the hand
(tools/make_hive_model.py OFFSET).

# Helldrivers Warbond 0.4.31 (HellForge)

**0.4.31:** the model turned 180 degrees (ROT_Z 270: 0.4.30's 90 pointed the handle away from the hand), and the
G-16 Impact's own overhand throw back (no Melta Mine Throwable copy, no spin or launch-curve changes).

# Helldrivers Warbond 0.4.30 (HellForge)

**0.4.30:** the Melta Mine hold is abandoned (the user): the hold is the G-16's again (no hold patch, no explosive
changes; the Melta Mine's throw is kept). Instead the model is turned so the handle sits in the hand: 90 degrees about
the vertical, the drum forward of the fist, the handle bar's middle at the hand (tools/make_hive_model.py ROT_* and
OFFSET).

# Helldrivers Warbond 0.4.29 (HellForge)

**0.4.29:** the LAS-22 Shear is the game's own again, unchanged (item 7DE53646, as up to 0.4.26): the weapon copy of
0.4.27 / 0.4.28 crashed (in a mission, then on its customise page). src/shear.c is kept but not built.

# Helldrivers Warbond 0.4.28 (HellForge)

**0.4.28:**
- **Hold, patched at the decision:** game.dll+0x835E50 (where the hold event is picked from the held explosive) jumps
  to a stub that asks the mod whether the held explosive is a Hive; a Hive gets the Melta Mine's hold event, everything
  else the game's own test. (0.4.23 .. 0.4.27 changed the explosive's byte and data from the mod's events: too late.)
- **Shear: sights and grips only.** 0.4.27 crashed in a mission, taken to be the Scythe's heat sinks on the Shear: the
  Shear keeps its own default attachments and attachment models, and only sights and grips can be changed.

# Helldrivers Warbond 0.4.27 (HellForge)

**0.4.27:**
- **Thrown straight down:** a Hive counts as thrown the moment the Helldiver's inventory no longer holds it (0.4.26:
  dropped at the feet it stayed within 2.5 m, counted as held, and never went off).
- **Fuse 3 s:** a thrown Hive pops 3 s after the throw at the latest (was 6), or as soon as it comes to rest.
- **Hold:** the Hive's Explosive +0x158 / +0x15C take the Melta Mine's values (1, 1), taken to be where the game's hold
  flag comes from (setting the flag itself at spawn changed nothing).
- **LAS-22 Shear, levels and attachments:** now a HellForge weapon (src/shear.c): a copy of the LAS-5 Scythe (its
  attachments and a mastery track of its own) with a copy of the Shear's model (package giblett/helldrivers/las22_shear)
  and the Shear's beam, weapon data, heat, reload, loadout entry and package records. It is a new item: claim it again.

# Helldrivers Warbond 0.4.26 (HellForge)

**0.4.26:**
- **Crash fixed:** 0.4.25 crashed the moment a Hive was readied: the hold chooser's hook (game.dll+0x835C80) came back
  "in" but with a NULL original, and the first call through it jumped to 0. The hook is gone.
- **The hold, earlier:** the explosive's hold byte is set in the spawn event, as the Hive is created (0.4.23 set it a
  frame later, likely after the game had chosen), and kept while it is in the hand; cleared when thrown. A new Hive's
  and a new Melta Mine's explosive instance are logged, to compare if the hold still does not change.
- **Shear diagnostics:** the LAS-22 Shear's and LAS-5 Scythe's WeaponCustomization records and own components are
  logged, for adding attachments and levels.

# Helldrivers Warbond 0.4.25 (HellForge)

**0.4.25:** the HELLDRIVER player title (the game's cut title record 55, item D55385FB, a copy of catalogue title
436363760 as Hellforge Cosmetics registers its own) on page 2, 20 medals.

# Helldrivers Warbond 0.4.24 (HellForge)

**0.4.24:**
- **The hold, at the source:** setting the explosive's byte from the tick changed nothing (0.4.23), so the hold
  chooser (game.dll+0x835C80) is hooked: when the Helldiver's held explosive is a Hive, its byte +2 is set for that call
  only.
- **No more duds:** a thrown Hive that comes to rest (moves under 0.25 m in 0.3 s) or is still about 6 s after the
  throw pops where it is (0.4.23's dud rolled slowly downhill for 7 s without the G-16's impact fuse firing).

# Helldrivers Warbond 0.4.23 (HellForge)

**0.4.23: held like the Melta Mine.** 0.4.22's logs: the Melta Mine and the Hive send the Helldiver the same events
when readied except one pair, the hold (Melta Mine ff9aedab / a52f7402, grenades d770d637 / e93d7db2). game.dll
0x835C80 picks it from byte +2 of the held explosive's ExplosiveManager instance; while a Hive is in the hand that
byte is set, and put back when it is thrown. The hold diagnostics are off.

# Helldrivers Warbond 0.4.22 (HellForge)

**0.4.22:** no event reached the Helldiver through +0x201860 (0.4.21), so ten of the Unit table's whole-number
animation functions are hooked and logged: calls on the Helldiver, and every unit's for 2 s after a readying (the
first-person hands are a unit of their own).

# Helldrivers Warbond 0.4.21 (HellForge)

**0.4.21:** readying a Melta Mine changed no animation variable (0.4.20's log), so the hold is taken to be an animation
event: helldivers2.exe+0x201860 (unit, event) is hooked and the events sent to the local Helldiver are logged, all of
those just after a grenade is readied.

# Helldrivers Warbond 0.4.20 (HellForge)

**0.4.20:** hold diagnostics fixed: the set-variable hook by address (helldivers2.exe+0x201DF0; HellForge's map lacks
it), variable names logged once each, at most 3 value lines a variable per readying.

# Helldrivers Warbond 0.4.19 (HellForge)

**0.4.19:**
- **Fallback throw detection** at 10 m/s (was 14), for when the Helldiver's position is not known.
- **Goes off on impact again:** Throwable +0x154 stays the G-16's (0.4.16 copied the Melta Mine's 0), so a Hive the
  height pop misses still bursts where it lands.
- **No instant pop off high ground:** a floor estimated from the thrower's feet that the grenade has dropped below is
  not used; it bursts on impact instead.
- **Hold diagnostics:** the Helldiver's animation variables are logged for 2 s after a Hive or a Melta Mine is readied,
  to find the one that picks the Melta Mine's hold.

**0.4.18:** still a G-16 copy (the user's choice). The Hive owns 13 records but only 5 are types the SDK names, so the
hold is in one of the others: all 571 component names the game and the SDK know (src/hive_components.h, from
game.dll's strings) are tried, and every record the Hive owns takes the Melta Mine's differences except its model,
packages, blast, customisation, behaviour and health. Everything found is logged.

**0.4.17:** grenades have no Equipment or Wieldable records (0.4.16's log), so the Melta Mine's hold was not copied
(its throw was, from the Throwable record). Now every component the SDK knows is compared between the Hive and the
Melta Mine: Attachable (the hand attach offsets and animations), Equipment, Wieldable and Throwable differences are
copied, every other difference logged.

**0.4.16:**
- **Second ghosted skull fixed** (the +x side's), as the first: the clean skull pasted over it (tools/fix_hive_skull.py).
- **Held and thrown like the Melta Mine:** its Equipment fields (hand node, grip offset and type, draw / holster /
  pickup animations, timings, left hand) and Wieldable events are copied, and at entities-ready the rest of its
  Equipment, Wieldable and Throwable records byte for byte (the Hive's throw distance and spin kept; every difference
  logged).

**0.4.15:** Meshy's original model is back (0.4.14's 5,000-triangle one looked worse in game); 0.4.14's texture work
(the skull fix, 2048 soft-edged zone masks, 2048 base_data) is kept: it uses Meshy's UV layout, so it fits unchanged.

**0.4.14 (the Hive's look):**
- **Skull:** Meshy's colour map had the -x side's skull baked twice, slightly apart; the clean skull of the -z side is
  pasted over it (tools/fix_hive_skull.py).
- **Model:** 5,000 triangles (was 10,469), Meshy's UV layout kept (tools/bake_hive_lowpoly.py; a fresh unwrap gave the
  skulls half the pixels, so it is only an option, --reuv). The model file no longer carries Meshy's unused embedded
  maps (10 MB -> 0.2 MB).
- **Sharper:** the colour-zone masks at 2048 (were 1024) with soft, anti-aliased zone edges and the speckle of Meshy's
  noisy colour cleaned out; base_data (normal, occlusion, roughness) at 2048 (was 1536).

**0.4.13:**
- **Tall targets:** the game's seeking flies at a target's root, which for a Bile Titan is the ground under it. The mod
  now finds a target's middle (the box of its model's nodes) and, after the climb, turns missiles toward a tall
  target's middle itself; the fuse uses the middle too.
- **Climb fixed:** 0.4.11 wrote what it took for velocity into flight-row bytes that are settings (the same on every
  missile), sending some missiles far off; the climb now only sets the rotation.
- **Throw detection:** thrown once the grenade is 2.5 m from the local Helldiver (HF_ON_WEAPON), so running with it
  ready no longer counts; 14 m/s is the fallback.
- **Pop height:** 2 m.
- Ping detection confirmed working through the game's marker message (solo too).

**0.4.12:**
- **Unique targets:** each missile takes a different enemy of the six nearest (fewer enemies: shared evenly); when a
  missile's enemy dies it moves to the nearest one no other missile is chasing, and is locked onto it.
- **Ping:** a pinged enemy takes all six missiles. Detected from the enemy's tag word gaining a bit (logged, to confirm
  the ping's bit) and, in co-op, from a teammate's set-tag / marker RPC naming an enemy.
- **No blast in the climb:** the missiles' contact fuse arms after the 0.45 s climb (Explosive arming delay), and the
  mod's own fuse and impact blast wait for it too.

**0.4.11:**
- **Arming:** the pop arms 0.25 s after the throw (was 0.5 s).
- **Launch:** the missiles leave flat out to the left and right, then pitch up to 40 degrees over 0.3 s (the mod steers
  them until the homing takes over at 0.45 s).

**0.4.10:**
- **Pop only after the throw:** the grenade exists from the moment it is readied, so 0.4.9 popped it in the hand. The
  0.5 s arm now starts when the grenade first moves faster than 8 m/s (the throw), and the floor is estimated from where
  it left the hand.

**0.4.9:**
- **Height pop:** 0.4.8 found UnitWorldPose but no unit handle in the grenade's UnitComponent record, so its position
  stayed at the throw point. The grenade's unit now comes from HellForge's EntityDescriptor (+0xC, its unit's index).
- **Visible pop:** the Helldiver Dummy pop showed nothing; the pop is now the P-33 Missile Pistol impact, still with no
  damage (its own damage row: 0 standard / 0 durable).
- **Launch angle:** the missiles leave 40 degrees up, out to the left and right.

**0.4.8:**
- **Height pop, again:** 0.4.7's log showed the engine's Unit table slot still empty when the game loaded, so the grenade's
  live position was never read. UnitWorldPose is now taken at its own address (helldivers2.exe+0x1FD220) once its code
  matches, and retried at every Hive throw.
- **Missiles climb first:** they launch about 60 degrees up and out to each side, with the random weave off and a 0.45 s
  guidance delay, then home. Launch speed 8 m/s (0.4.7's was 2).
- **Tiny, harmless pop:** the pop is a copy of the Helldiver Dummy pop (the smallest blast) at 0.1 / 0.3 m radius, with
  its own damage row scaled to 0.0001.

**0.4.7:**
- **Height pop:** 0.4.6 never saw the grenade fly: it read helldivers2.exe+0x27C8F10 as a pointer to the engine's Unit
  table, but that address is the table (slot 0 UnitLocalPosition, slot +0x90 UnitWorldPose 0x1FD220, read from the
  exe's memory image). UnitWorldPose is now taken from that slot, only when it is exe+0x1FD220 and starts as reviewed.
- **Missiles slower, turning harder:** speeds and acceleration 20% of the W.A.S.P.'s (preferred 100 -> 20 m/s; 0.4.6's
  35 was still a bit quick), turn rates 3 times (15 / 18 -> 45 / 54).
- **Trails:** the log lists the effect slots (+0x68 .. +0xA8 of the SeekingMissile record) of the game's seven seeking
  missiles, to give the Hive's missile a more visible trail (the Spear's) next.

**0.4.6:** the Hive pops by height (the user's rule), not by nearby enemies: from 0.5 s after the throw, once it is
falling and less than 1.5 m above the floor, it pops in the air and looses its missiles; on impact it still pops. There
is no floor query in the SDK, so the floor is estimated: the feet of the enemy standing nearest it sideways (within 8 m),
else the thrower's feet (the throw point less 1.4 m). It needs the grenade's live position (0.4.5's engine Unit table
route); the log says when it pops and which floor it used.


**0.4.5:** the lock-on works (0.4.4: the game kept each enemy's network id in the missile's SeekingMissile instance
+0x00 and its own seeking tracked them); the missiles were too fast and turned too wide to land.
- The Hive spawns its own copy of the W.A.S.P. missile (add_entity of 14CC0DB942F6D7F2 with records of its own: one
  entity definition), whose speeds and acceleration are 35% of the W.A.S.P.'s and whose turn rates are 2.5 times them
  (read and set at load; the log names each value). The W.A.S.P. Launcher's own missiles are unchanged.
- The grenade's live position: HellForge did not offer UnitWorldPose by name, so it is taken from the engine's Unit
  table (EngineApi +0x18, slot +0x90), as the SDK documents it, and the record's unit handle is found as 0.4.4 meant to.

**0.4.4 (experimental):** 0.4.3's log answered both questions.
- **Grenade:** its tracked position never moved (the throw point for its whole flight): the table the mod reads is the
  UnitComponent manager, which keeps where the entity was made. The mod now finds, once, where that record holds the
  grenade's engine unit handle (checked against the engine's unit registry) and reads the unit's live world pose
  (UnitWorldPose), so the proximity pop sees the grenade fly.
- **Missiles:** the lock-on test never ran: every enemy's spawn event carried network id 0x7FFF (it is given later), so
  nothing was written. The enemy's network id is now asked of the game (EntityToNetwork) when the missile is locked on.

**0.4.3 (experimental):** a real lock-on test, and grenade tracking diagnostics.
- The W.A.S.P.'s fire path (game.dll 0x615940) spawns the entity its ProjectileWeapon record names at +0x248 (the
  missile) through a networked spawn. Every spawned missile's SeekingMissile instance held 0x7FFF ("no network id") at
  +0x00 and the game aimed it at a far point; +0x00 is taken to be its target's network handle, so each missile now gets
  its enemy's network id there and the game's own seeking flies it (0.4.2's velocity and rotation overrides are off).
  The log shows at 0.3 s whether the game kept the handle. Contact and target explosions stay as a fallback.
- The user threw a Hive right over a bug and it did not pop in the air: the log now shows, every 0.2 s, where the
  tracker thinks each grenade is and how far the nearest enemy is, to find out whether the grenade's tracked position
  follows its flight.

**0.4.2 (experimental):** the missiles home. 0.4.1 turned each missile's nose but the game kept its velocity (59 m/s
at 0.3 s and climbing), so they could not turn. From 0.4.1's flight-row dump the row holds the position (+0x08), the
rotation (+0x14, +0x38) and the velocity (+0x28). After a 0.2 s straight fan launch, each frame the velocity now turns
toward the missile's enemy at about 570 degrees a second and is held at 40 m/s, and the rotations follow it.

**0.4.1 (experimental):** 0.4.0's log: the models now follow the missiles, but the game's seeking ignores the aim point
for these spawned missiles (they kept climbing, to 410 m), most vanished within 0.6 s with nothing seen, and no grenade
ever popped in the air.
- The mod turns each missile's nose toward its enemy itself (its SeekingMissile rotation, 360 degrees a second, after a
  0.15 s straight launch).
- A missile that disappears (it hit the ground or something) goes off as the W.A.S.P. impact where it last was.
- Diagnostics: each missile's flight row is dumped once (to find its velocity), and each thrown Hive says whether the
  transform table has it (the proximity pop needs its position; it now waits up to 3 s for it to appear).

**0.4.0 (experimental):** the Hive flies its W.A.S.P. missiles itself. 0.3.9's log: the spawned missiles climbed away
(their SeekingMissile instance's aim point, +0x0C, was a far random point: they had no target) and their entity
transforms stayed at the spawn point, so the model and trail did not follow. Each frame now, for each Hive missile, its
aim point is its enemy's position, its entity transform takes the instance's position (+0x18) and rotation (+0x24), and
within 2 m of its target (or after 6 s) it goes off as the W.A.S.P.'s own missile impact (explosion 373) and is removed.

**0.3.9 (experimental):**
- **Pops in the air near enemies:** each thrown Hive is followed every frame (a game-thread tick); once it has flown
  0.25 s, an enemy within 6 m pops it where it is (its pop through spawn_explosion, which sets off the missiles as an
  impact does, and the grenade removed with RemoveEntity). With no enemy near it still pops on impact.
- **Missile diagnostics:** 0.3.8's six W.A.S.P. missile entities spawned and took their targets but nothing was seen.
  The log now follows the first Hive volleys and the first real W.A.S.P. volleys (fire one in the same session) at 0.1,
  0.6 and 1.5 s: position, the seeking-missile manager's row and instance, network id and authority, to show what the
  launcher sets up that a spawn lacks.

**0.3.8 (experimental):** the W.A.S.P.'s lock-on missiles themselves. 0.3.7's projectile 43 is the W.A.S.P.'s artillery
shot; its lock-on missiles are entities (14CC0DB942F6D7F2, with a SeekingMissile record). Each burst now spawns six of
them with the game's RequestEntitySpawn, sets each one's guidance target (the SeekingMissile manager's instance +0xC,
an entity) to one of the six nearest enemies, turns its engine on and launches it, as a silo remote does; a missile
whose target dies takes the next nearest. A spawn that makes nothing falls back to 0.3.7's artillery shot. The missiles
are spawned on the host only and not networked: in co-op the host sees them.

**0.3.7:** real W.A.S.P. missiles with lock-on. The Hive now fires the W.A.S.P. Launcher's own shot (projectile 43)
through the game's FireProjectile directly; hf->spawn_projectile is a checked wrapper of it that only takes the projectile
types HellForge's references list, and the W.A.S.P.'s is not one. The wrapper's own checks are kept: host, in a mission,
the W.A.S.P. package held and in, the projectile system running. Each W.A.S.P. missile entity that spawns in the second
after a burst gets a target point with the game's SetGuidanceTarget (the way a silo remote guides its missile), only if
it is in the game's guidance map: one of the six nearest live enemies (tracked from their spawns by their AiEnemy record,
dropped when killed), refreshed every 0.1 s while a fight is on. The rocket-row borrowing and homing rules of 0.3.5 /
0.3.6 are gone. The log names every entity spawned in the second after the first three bursts.

**0.3.6:** W.A.S.P. missiles, the Strat Pack's way (its Airburst Mortar Sentry borrows the W.A.S.P.'s burst).
spawn_projectile still fires the Rocket Sentry's type (320, one HellForge can spawn), but while a burst's missiles fly
that type's settings row is the W.A.S.P. missile's (row 43: its effect, flight, damage and impact; the type number at +0
kept), and then the rocket's bytes go back. The W.A.S.P. Launcher's package (0x5795E99A988D10B7) is held for the session
for its effects; until it is in, a burst fires plain rockets. A real Rocket Sentry firing in those few seconds shoots
W.A.S.P. missiles too.

**0.3.5:** the Hive's missiles are the A/MLS-4X Rocket Sentry's rockets (320). spawn_projectile takes only the 94
projectile types whose packages HellForge's references (mappings/references.json, inside HellForge.Core) list, and
neither the W.A.S.P.'s (43) nor the P-33's (152, 0.3.4) is one; of those 94 the rocket-like ones are 320, 82 (Eagle
110mm rocket pods) and 312 (RL-77 airburst). They home for 0.6 s around each burst, at their own damage.

**0.3.4:** the Hive again.
- **Missiles:** spawn_projectile takes only the projectile types in HellForge's catalogue (`HF_PROJECTILE_...`), and the
  W.A.S.P.'s (43) is not one (0.3.3's log). They are now the P-33 Missile Pistol's seeker missiles (152), with their
  damage x2.5 and homing, both rules on only for 0.6 s around each burst.
- **Held by the handle, bigger:** the model's origin (where the hand holds it) is now the middle of the handle bar, not
  the drum's centre, and the model is 2.2 times Meshy's: 30 x 26 x 22 cm, the handle 21.5 cm (tools/make_hive_model.py).
- **Lighter, smoother, shinier** (to the reference render): each zone's colour is its bright end with all the shading in
  base_data's occlusion channel, the greys lifted and warmed; base_data is RGBA8 (BC3 kept 5 bits of the occlusion and
  banded it); roughness x 0.7.

**0.3.3:** the Hive's missiles and throw.
- **No missiles:** 0.3.2's log: `spawn_projectile: projectile 369 is not one HellForge's catalogue knows the packages of`.
  HellForge spawns only projectile types whose packages it knows, so the missiles are now the W.A.S.P.'s own type (43).
  So the W.A.S.P. Launcher's own missiles are not steered, the homing rule is on only for 0.6 s around each burst's six
  spawns (a rule changes each shot once, as it leaves).
- **Throw:** the Melta Mine's end-over-end tumble (spin about X, -11 to -7), with a launch curve to 12 m (the Melta
  Mine's reaches 4.5 m, the G-16's 20).

**0.3.2:** the Hive's look. Its colour table now holds gamma-encoded colours as the game's own do (0.3.1 wrote linear
light, about five times too dark); its metal zones take the Liberator's gunmetal row (5) and the white skull its
painted row (0), so the metal shines; shading is against each zone's median, not its brightest; and the textures are
sharper (detail 2048, zone masks 1024 from a 2048 zone map by majority, not nearest pixel). See tools/make_hive_textures.py.

**0.3.1:** fixes from 0.3.0's first test.
- **White dots on the warbond:** HellForge's loader rewrites `registered-items.json` (without this mod's entries) each
  time a mod registers items, and 0.3.0's Hive made it do so half a second before the game read the catalogue; the
  entries were back 20 ms too late, so no warbond item was in the catalogue. One writer now lists every item (the
  boosters too) and is woken by each change to the file, so they are back within milliseconds.
- **The Hive hovered and never burst:** it had no collision body of its own; it now takes the G-16 Impact's
  (`physics` 0x7686544F539BB9B7, the unit 0.3.0's log named).
- **Decals all over the Hive:** the copied weapon material's decal sheet (the Liberator's markings) was drawn across
  the model's UVs; it now has an empty one.
- **Too small:** the model is 1.6 times larger (about 21.5 x 19 x 16 cm).
- **Its own pop:** set as a definition edit, so the grenade is built with it (0.3.0's live edit waited for a respawn).
- **Capes:** the kit table says BED85953 is Vector of Victory's cape and 144C1D6F Podium of Prosperity's; the labels
  (and their warbond places) are now right.

**0.3.0:** the **BE-3 Hive** (page 2, 40 medals). It bursts where it lands and looses six W.A.S.P. missiles from a metre
above the burst, three to either side across the throw, each homing on the nearest enemy (80 m, 540 degrees a second).
- A copy of the G-16 Impact with the Meshy canister model (`models/be3_hive.glb`) in a package of its own
  (`giblett/helldrivers/be3_hive`, loaded for the session). The weapon material takes zones, not a colour picture:
  `tools/make_hive_textures.py` turns Meshy's maps into 8 colour zones, a lookup table and base_data, with the colour's
  detail kept as shading (`data-src/hive_compare.png`: Meshy's colour left, the game's version right).
- Its pop is an explosion type of its own (the G-16's at 1 to 3 m), which the mod listens for. The missiles are a
  projectile type of their own (a copy of the W.A.S.P.'s, 43) with a homing rule. The throw's direction is the burst
  point minus the thrower's position (the game's transform table, as the Strat Pack's laser tank reads it).
- The host fires the missiles (the game spawns projectiles on the host); in co-op everyone sees them.
- This build has the G-16's default collision body; the log names the G-16's unit, which 0.4.0 uses for its collision.

**0.2.0:** the FRV boosters are part of this mod (the FRV Boosters mod is retired: remove `frv-boosters-*.zip`), and
the warbond has its own card art (`card.png`, 2048 x 1024). Every player in a lobby needs this mod: the boosters
change how the game numbers boosters.

The game's **Helldrivers** warbond (free to everyone on the live game), sold for medals in the Acquisition Center.

| Page | Item | Medals |
|---|---|---|
| 1 | KDM-763 Pacesetter armour (Kinetic Displacement Mitigation) | 40 |
| 1 | KDM-763 Pacesetter helmet | 25 |
| 1 | LAS-22 Shear | 60 |
| 1 | Gunner / Supply / Incinerator FRV Allocation boosters | 40 each |
| 1 | Vector of Victory banner | 5 |
| 1 | Vector of Victory cape | 15 |
| 2 (100 spent) | KDM-73 Dragoon armour (Kinetic Displacement Mitigation) | 45 |
| 2 | KDM-73 Dragoon helmet | 30 |
| 2 | Podium of Prosperity cape | 15 |
| 2 | Podium of Prosperity banner | 5 |

Still to come: the HELLDRIVER title.

## Needs
- **Hellforge Cosmetics 1.2.15** or later, or none: 1.2.14 and older paint their HELLFORGE card over the Podium of
  Prosperity banner and their HELLFORGER title over HELLDRIVER.
- **Cut Content Adder**: turn its "Helldriver Warbond [Armors & Capes]" and "LAS-22 Shear" options off. It hands those
  items out for free, so the warbond would show them as already claimed.

## How it works

The boosters (`src/frv_boosters.c`, `src/fb_patch.c`, `src/booster_sites.h`, `hellforge-data.json`) work as the
FRV Boosters mod did: the game's booster table moved to a 24-row copy, a SetBooster stub for the login's loadout check,
one-use FRV stratagems, icons from `icons/` via `tools/make_icons.py`. See `README-boosters.md`.

Build 25480438 already has every item above except the boosters; none is in the catalogue, so nobody could own them.
The mod lists each in the session's `registered-items.json` as a copy of a catalogue item of the same kind (Scope of
Authority's armour, helmet, cape and card templates; the LAS-5 Scythe for the Shear), and `hellforge-warbonds.json`
sells them by those unit names. An item a warbond sells is owned only once bought.

| Item | Game item | Notes |
|---|---|---|
| Pacesetter armour | 1E28F118 | named in the Transmog catalogue |
| Pacesetter helmet | 71E406E4 | Cut Content Adder's key; checked in game (log) |
| Dragoon armour | 1B8329AB | named in the Transmog catalogue |
| Dragoon helmet | F5CB7633 | Cut Content Adder's key; checked in game (log) |
| Podium of Prosperity cape | BED85953 | Cut Content Adder's key; checked in game (log) |
| Vector of Victory cape | 144C1D6F | Cut Content Adder's key; checked in game (log) |
| Vector of Victory banner | 02817BBE | card table row 82 |
| Podium of Prosperity banner | 0AC2166D | card table row 83 |
| LAS-22 Shear | 7DE53646 | HF_ITEM_LAS22_SHEAR |

## Log
`mod-giblett.helldrivers-warbond.log`: `catalogue: N item(s) listed ...`, then one `kit ...` line per armour, helmet and
cape saying what the game's kit table holds (`- as expected`, or a warning if a helmet and a cape are the other way
round; they are still sold and owned).

## Not yet seen in game
Everything.
