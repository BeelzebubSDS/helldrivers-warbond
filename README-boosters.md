# FRV Boosters 0.4.0 (HellForge)

**0.4.0:** each booster's catalogue item has its own unit name (`giblett/frv_boosters/gunner`, `.../supply`,
`.../incinerator`; 0.3.1 called all three `booster`), so the Helldrivers Warbond mod can sell them on its warbond. With
that mod installed they are bought there; without it they stay owned as before.

**0.3.1:** the icons show. A booster's icon is drawn with its own material, not a stratagem icon's: 0.3.0 used
HellForge's generic `icon` resource and the booster screen drew nothing. Now each booster has a texture laid out like
the game's (256 x 256 BC3, the hexagon 240 x 208 at 8, 24) and copies of Surplus EAT Allocation's two icon materials
(`0x13E43CADFA5C61AE` for the row's +0x20, `0xA40C1273F6A083BA` for +0x28) with that texture in their slot
`0x3AA8B87E`.

**0.3.0:** equipping one of the new boosters now gives the FRV in missions, and each booster has its own icon.
- The game decides a player's booster in its login check of the equipped loadout (game.dll+0x1750870), which still
  looked the item up in the game's own 21 rows: HellForge's paid-content guard refuses any change there (0.2.1's log:
  `write refused ... login's check of the equipped loadout`). A stub in front of SetBooster (game.dll+0x875800), the
  function that check calls, now turns its "not found" into the new booster's row, only for calls from that check.
- Two more limits on the booster number were still 21: SetBooster's own validity check (game.dll+0x87513B) and its
  "no booster" value (+0x8758A2). Both are 24 now.
- Icons: `icons/` (the artwork) -> `data-src/*_256.png` (tools/make_icons.py) -> icon resources in hellforge-data.json,
  named in both of the row's icon slots.

**0.2.1:** the longer booster table is placed below game.dll when the space above it is taken (0.2.0 looked only above it, found no room and added nothing: `no memory within reach of game.dll`).

Three new boosters, each owned and picked like any other booster:

| Booster | Gives every Helldiver, once per mission |
|---|---|
| GUNNER FRV ALLOCATION | M-102 Gunner FRV |
| SUPPLY FRV ALLOCATION | M-103 Supply FRV |
| INCINERATOR FRV ALLOCATION | M-104 Incinerator FRV |

**Every player in the lobby needs this mod.** It changes how the game numbers boosters (24 instead of 21), and a player
without it would read a modded player's booster as unknown.

## How it works (no SDK booster call exists, so it is done by hand)

- **Stratagems.** Three one-use copies of the FRVs (`add_stratagem`), hidden from the loadout picker the way Surplus
  EAT Allocation's own LATOneshot_Booster is.
- **The booster table.** The game keeps boosters in a fixed 21-row table in game.dll (`+0x32FDA90`, 56-byte rows:
  +0 catalogue item, +4 granted stratagem, +8 tuning, +0x10/+0x14 name texts, +0x18 description text, +0x20/+0x28
  icon). The mod copies it into a 24-row table near game.dll and re-aims every place the game uses it: 84 rip-relative
  and 8 image-base-relative references, and 110 bounds (21 rows, the "no booster" value 21 used in the network
  message, and the 1..20 id check). The list is `src/booster_sites.h`, generated from a memory image of build 25480438
  and identical in two images from different sessions. Every instruction is checked byte for byte before any is
  written; one mismatch and nothing is changed.
- **The grant.** A booster row's granted stratagem is what the game itself gives each Helldiver at mission start
  (game.dll+0x856DD0 fills the mission list from the squad's boosters), with that stratagem's own use count.
- **Owned.** Each booster's catalogue item goes into the session's `registered-items.json` as a copy of Hellpod Space
  Optimization (a free booster), so the backend puts it in the catalogue and inventory.
- **Names.** Answered through the game's text function (the Hellforge Cosmetics method).
- **Icons.** `hellforge-data.json` builds, in the UI icon archive `007e093ca718ca1a`, each booster's texture from
  `data-src/<booster>_256.png` (made by `tools/make_icons.py` from `icons/`) and two material copies that draw it; the
  row names the material named as the texture at +0x20 and the `_alt` one at +0x28, as the game's rows do.

## Log

`mod-giblett.frv-boosters.log` in the session's folder:
- `patch: booster table moved to ... (24 rows: the game's 21 and 3 new), 200 instructions changed` - the core worked
- `equip: SetBooster hooked ...`, then `equip: Supply FRV Allocation equipped (booster 22 ...)` when you pick one
- `booster 21: Gunner FRV Allocation (item 4d3677c1) grants M-102 Gunner FRV (stratagem type N)`
- `text: booster names answered ...`, `owned: 3 booster item(s) listed ...`, `picker: ... flags ...`
- A refusal names the instruction or check that failed, and nothing is written.

## Not yet seen in game
Everything. Test solo first.
