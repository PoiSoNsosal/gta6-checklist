# GTA 6 · True 100% — checklist for VISE (v2.2.0, C++)

English | [Русский](README.md)

A **VISE** plugin (`.asi`, C ABI 1.11, VISE 1.2.0+) that turns 100 % completion of GTA 6 (PC build of the Xbox Series version)
into a checklist you can use in game: **8781 items in 10 tabs** — Missions, Weapons, Vehicles, Animals,
Collections, Robberies, Gyms, Challenges (80), Activities (771), Clothing — plus Map and Settings tabs,
**429 sub-tasks** and merged clothing duplicates (8269 visible items).

## Features

- **In-game overlay (F3)**: tabs, group filters, search (RU ↔ EN keyboard layout with **Tab**), “missable”,
  “point of no return” and “hide done / hide undone” filters, “nearest” sort.
- **Cards**: description, where to find, appearance conditions, warnings, sub-tasks, coordinates + **GPS** button
  (sets the game waypoint); badges `MISSABLE`, `POINT OF NO RETURN`, `SIDE`, `Chapter N`, `! NOTE`.
- **Auto-marks**: collectibles from the save/game hash, weapon pickup in inventory, wardrobe purchases,
  robbery stats (`Rob*`), story progress via VISE story flow nodes, animals, plus a **save sync** helper
  (`scripts\save_sync`, optional, writes marks from the story save — animals, vehicles, missions, inventory,
  challenges).
- **Warnings & notifications**: 12 notification categories, toast + optional game notice when a mission becomes
  available or you approach a mission with a warning, event and nearby-item toasts; sounds.
- **Item photos (2.2.0)**: 2336 items (collectibles, unique weapons, animals, clothing accessories,
  **all vehicles**, etc.) show a photo in the expanded card with natural aspect ratio (max side 480 px,
  no stretching, centered) — stored in `scripts\checklist_photos\<id>.jpg` (outside the .asi).
  Vehicles: 312 LootGoblin Tracker studio renders + 318 class-based silhouette placeholders.
- **Challenges & Activities (2.2.0)**: the «Испытания» tab now keeps only the 80 game challenges
  (`ch_*` groups); stunt jumps, races, fishing, hunting, shooting range etc. moved to the new
  «Активности» (Activities) tab (9th, 771 items, 15 `t_*` groups). Clothing moved to tab 10, Map to 11,
  Settings to 12. Item IDs 1..8781 and save blob v8 are unchanged; old `.state` v1 migrates to v2.
  The tab bar auto-fits font/padding so all 12 tabs fit; map filters cover tabs 1–7 and 9.
- **Interactive map tab (2.2.0)**: GTAVIMap (Jean Ropke) base map in 4 tile levels (L0 overview … L3 z16,
  2517 tiles 1024x1024), zoom up to x34, 3520 markers with GTAVIMap icons (light dots with 4 px thinning
  when > 700 markers are on screen), drag, hover tooltip, click — marker card (photo, description,
  Mark / GPS / Open buttons), filters for tabs 1–7 and 9 (Activities), "Hide found", search; found markers
  turn grey. Tiles: `scripts\checklist_map\map_L<k>_<c>_<r>.jpg`. Smooth loading: at most 1 new tile per
  frame, LRU <= 12, negative failure cache, coarser-level placeholder; excess photo canvases are destroyed
  immediately (<= 15 of VISE's 16 live canvases).
- **Mouse wheel & AutoHotkey (2.2.0)**: a global `WH_MOUSE_LL` hook catches wheel events from both a real
  mouse and AHK emulation (`Click, WheelUp/WheelDown`, Num8/Num2): zoom on the map, scroll by 3 items in lists.
- **Settings tab**: 6 palettes, language Русский / English (all card descriptions and UI strings are translated),
  notification categories, “Sync with save”, JSON export/import (`Documents\GTA6 Checklist`), update check (GitHub).
- Tags: `GTA 6`, `100%`, `checklist`, `tracker`, `VISE`.

## Installation

1. Download `gta6-checklist-v2.2.0.zip` from [Releases](../../releases) and unpack it (the archive is not stored
   in the repository: it is ~112 MB, above GitHub's 100 MB file limit; it is built locally into `dist/`).
2. Run `install.bat` (or `install.ps1`) and point it to your **VISE runner folder** (the folder with
   `vise_core.dll` / your runner exe: LarpMoreBetter, VIctory-Bogdy, LarpCity, ReVIctory, VIctory, Darner, Clancy…).
   It copies `plugins\checklist.asi`, `scripts\sounds`, `scripts\save_sync`, `scripts\checklist_photos` (2336 photos)
   and `scripts\checklist_map` (2517 map tiles), backs up the old plugin/data to `scripts\.data\backup-before-2.2.0-*`,
   disables an old `scripts\checklist.luau` and registers the save-sync watcher in `HKCU\Run`. Close the game first.
3. Start the game. **F3** opens the checklist.

**Update from any previous version:** close the game, run **`update-2-2-0.bat`** (or `update.ps1 -GameDir <folder>`).
It backs up the old `checklist.asi` and `scripts\.data` files, keeps your progress/settings/theme/map marks
(`scripts\.data\checklist_cpp.state`, `checklist_theme.ini`, `mapmarks.json`; an old v1 `.state` migrates on the
first launch), updates the plugin, sounds and `save_sync`, syncs photos and map tiles (removes stale `*.jpg`,
including old `map_<c>_<r>.jpg`), restarts only its own save-sync watcher, refuses to touch files while the game
is running (if `checklist.asi` is locked), and warns if VISE is older than 1.2.0.

**Uninstall:** close the game and run **`uninstall.bat`** (or `uninstall.ps1 -GameDir <folder> -Yes`). It removes
`plugins\checklist.asi`, the mod's sounds, `scripts\checklist_photos`, `scripts\checklist_map`, `scripts\save_sync`,
the `HKCU\Run` entry and its `%LOCALAPPDATA%\VISE\custom_menu_cmd.json` sync request. Your progress/settings in
`scripts\.data` are kept by default; pass `-RemoveData` to delete them too. `scripts\checklist.luau.disabled` is left
for you to remove manually.

Requirements: VISE 1.2.0+ (ABI 1.11; built with the VISE 1.2.0 SDK and verified with the 1.2.0 offline host), Windows x64, GTA 6 PC build.

The archive `gta6-checklist-v2.2.0.zip` (~112 MB, without `source/`/`dist/`) contains `install.bat`/`install.ps1`,
`update-2-2-0.bat`/`update.ps1`, `uninstall.bat`/`uninstall.ps1`, `checklist-install-lib.ps1`, `plugins\checklist.asi`,
`scripts\sounds`, `scripts\save_sync`, `scripts\checklist_photos`, `scripts\checklist_map`, `README.md`, `README_EN.md`,
`CHANGELOG.md`, `LICENSE`, `docs\screenshots`. Photos and map tiles are generated by `source/gen/gen_photos.py` and
`source/gen/gen_map_tiles.py`; they ship in the archive and are not stored in the git repository (binary size).

## Controls

| Key | Action |
| --- | --- |
| **F3** | open / close the checklist |
| mouse / wheel | hover, click; wheel — scroll lists / zoom the map (also +/−/Num8/Num2) |
| **Enter** | expand card / search |
| **Tab** | switch RU/EN layout in search (and language in Settings) |
| **Esc** | back / close |
| Space | toggle item / sub-task |

## Other ports — experimental

The mod is an ordinary VISE plugin: it takes `scripts\.data`, sounds and theme paths from `vise_core.dll`,
so it installs on any runner with VISE. Expected to work: tabs, marks, auto-marks, overlay.
May not work: `save_sync` and the save blob in the game save. Please report in
[Issues](../../issues) on which port you tested it and what is broken.

## English

The interface and all card descriptions are translated to English: switch
**Settings → language: Русский / English**. Missing translations fall back to Russian.

## Credits

- Map data, marker layer & map icons: **[Jean Ropke — GTAVIMap](https://jeanropke.github.io/GTAVIMap/)**; map imagery © Rockstar Games.
- Some tracker ideas (map notes, gray marks, hover cards, filter presets) are inspired by
  **LootGoblin Tracker** by Matotoru.
- Guides and data: GTABase, IGN, PowerPyx, GTA Wiki and the GTA 6 community.

## License

MIT — see [LICENSE](LICENSE).
