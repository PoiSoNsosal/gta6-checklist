# GTA 6 · True 100% — checklist for VISE (v2.2.0, C++)

English | [Русский](README.md)

A **VISE** plugin (`.asi`, C ABI 1.10) that turns 100 % completion of GTA 6 (PC build of the Xbox Series version)
into a checklist you can use in game: **8781 items in 9 tabs** — Missions, Weapons, Vehicles, Animals,
Collections, Robberies, Gyms, Activities, Clothing — plus **429 sub-tasks** and merged clothing duplicates
(8269 visible items).

## Features

- **In-game overlay (F3)**: tabs, group filters, search (RU ↔ EN keyboard layout with **Tab**), “missable”,
  “point of no return” and “hide done / hide undone” filters, “nearest” sort.
- **Cards**: description, where to find, appearance conditions, warnings, sub-tasks, coordinates + **GPS** button
  (sets the game waypoint); badges `MISSABLE`, `POINT OF NO RETURN`, `SIDE`, `Chapter N`, `! NOTE`.
- **Auto-marks**: collectibles from the save/game hash, weapon pickup in inventory, wardrobe purchases,
  robbery stats (`Rob*`), story progress via VISE story flow nodes, animals, plus a **save sync** helper
  (`scripts\save_sync`, optional, writes marks from the story save).
- **Warnings & notifications**: 12 notification categories, toast + optional game notice when a mission becomes
  available or you approach a mission with a warning, event and nearby-item toasts; sounds.
- **Map tab**: all items with coordinates, nearest-first, GPS.
- **Settings tab**: 6 palettes, language Русский / English (all card descriptions and UI strings are translated),
  notification categories, “Sync with save”, JSON export/import (`Documents\GTA6 Checklist`), update check (GitHub).
- Tags: `GTA 6`, `100%`, `checklist`, `tracker`, `VISE`.

## Installation

1. Download `gta6-checklist-v2.2.0.zip` from [Releases](../../releases) (or `dist/`) and unpack it.
2. Run `install.bat` (or `install.ps1`) and point it to your **VISE runner folder** (the folder with
   `vise_core.dll` / your runner exe: LarpMoreBetter, VIctory-Bogdy, LarpCity, ReVIctory, VIctory, Darner, Clancy…).
3. Start the game. **F3** opens the checklist.

Requirements: VISE 0.9.1+ (tested on VISE 0.9.10 and 1.0.1), Windows x64, GTA 6 PC build.

## Controls

| Key | Action |
| --- | --- |
| **F3** | open / close the checklist |
| mouse / wheel | hover, click, scroll |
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

- Map data & marker layer: **[Jean Ropke — GTAVIMap](https://jeanropke.github.io/GTAVIMap/)**; map imagery © Rockstar Games.
- Some tracker ideas (map notes, gray marks, hover cards, filter presets) are inspired by
  **LootGoblin Tracker** by Matotoru.
- Guides and data: GTABase, IGN, PowerPyx, GTA Wiki and the GTA 6 community.

## License

MIT — see [LICENSE](LICENSE).
