# Graylight Salvage (Unreal Engine 5)

An Unreal Engine 5 port of the browser game in `/play`. It's a C++ project with no Blueprints and no imported assets. The map, enemies, loot and UI are all built in code from the engine's basic shapes, so the whole game is in plain text files.

The web game at the repo root is unchanged, and this folder doesn't affect GitHub Pages.

## What's in it

The same loop and numbers as the browser version:

- **Hideout:** a stash sorted by value, sell one item or sell all loot, a trader (bandage, medkit, SMG, rifle, DMR), a loadout picker, up to 3 meds taken from the stash, stats, and a reset that needs two clicks. Progress is saved to a `gls-save` save slot.
- **Raid:** first-person with mouse look, hitscan guns (pistol, Vex SMG, Kestrel rifle, Longreach DMR) with spread, recoil, aim-down-sights zoom and double-damage headshots. The DMR uses a scope overlay. You can reload and heal with bandages or medkits.
- **Map:** "Graylight Airbase", a 120 x 90 m desert military base built for PvP and looting. It has a runway and apron, three hangars with the best loot, a fuel depot, a tent city, an HQ with a comms mast (where the elite starts), barracks rows, a motor pool and a container maze, all inside a HESCO perimeter with watchtowers. The four extracts are the runway end, the main gate, the west breach and the east road.
- **Weapon light:** there's no flashlight by default. A weapon light is a loot item; while one is in your backpack it's mounted on your gun (T toggles it). Extract with it and it's brought along next raid.
- **Loot:** crates, cabinets and safes roll by rarity, using the same tables. Searching reveals one item every 0.45 s. Ammo boxes go straight into spare rounds. The backpack holds 16 items, and you can drop items into a pile.
- **Enemies:** armed scavengers, melee walkers and 1 elite. Scavengers use the browser's patrol, hunt and fight logic (vision cone, reaction time, strafing, bursts and reloads) and drop their gun and pack. Walkers chase and claw at close range. With the MOAB character art copied in (see `[GLSEnemyArt]` in DefaultGame.ini), they use the Rogue/Green soldier and Desert walker models; otherwise placeholder bodies.
- **Extraction:** 2 of the 4 exits open each raid, marked with teal beams. You hold inside one for 7 s. The raid lasts 8 minutes, and if you die or run out of time you lose everything you carried.
- **Summary:** shows your net haul or losses, kills and time in the zone, then returns you to the hideout.

## Controls

| Key | Action |
| --- | --- |
| W A S D | Move |
| Mouse | Look |
| Left mouse | Fire |
| Right mouse | Aim |
| Shift | Sprint |
| R | Reload |
| E | Search a container, or close it |
| F | Take all |
| Tab or I | Backpack |
| H | Heal |
| T | Weapon light on or off (if you found one) |
| P or Esc | Pause (in the editor, Esc stops Play, so use P) |

## Open and build it

You need:

- **Unreal Engine 5.4 or newer (tested building on 5.8)** from the Epic Games Launcher.
- **A C++ compiler.** On Windows, that's Visual Studio 2022 with the "Game development with C++" workload, including the Windows SDK and the "Unreal Engine installer" component. On a Mac, it's Xcode.

Steps:

1. Copy or clone this `unreal` folder somewhere outside OneDrive or iCloud. A short path such as `C:\Games\GraylightSalvage` works best.
2. If your engine is not 5.8, right-click `GraylightSalvage.uproject` and choose **Switch Unreal Engine version**, then pick yours.
3. Double-click `GraylightSalvage.uproject`. When it says the modules are missing or built with a different engine version and asks to rebuild them, click **Yes**. The first build takes a few minutes.
4. When the editor opens, press **Play**. You should see the hideout over a slow fly-over of the zone. Click **Deploy to the zone**, then click in the viewport to capture the mouse.

If the rebuild fails, right-click the `.uproject`, choose **Generate Visual Studio project files**, open `GraylightSalvage.sln`, set the configuration to **Development Editor**, and build. The Output window will show the real compiler error, which you can paste back to Claude.

### Starting map

The project starts on the engine's empty `/Engine/Maps/Entry` map, and the game mode builds everything at runtime. If your editor can't find that map, use **File > New Level > Empty Level**, save it as `Content/Maps/Raid`, and then set it as the Editor Startup Map and Game Default Map in **Project Settings > Maps & Modes**. The game mode is already set project-wide.

## Military Camp art pack (optional)

The map can use meshes from the Fab "Military Camp" pack instead of grey boxes. The pack is licensed to you and is about 8 GB, so it isn't in git: copy its `MC_Environment` folder into `unreal/Content/`, or add it from Fab in the editor. Which mesh goes where is set in `Config/DefaultGame.ini` under `[/Script/GraylightSalvage.GLSArtSettings]`. Collision still comes from the plan's boxes, so gameplay is the same either way, and anything missing falls back to the cubes.

## CGr Weapon Pack (optional)

First-person arms and guns come from the Fab "CGr Weapon Pack Vol 1" (`Content/CGrWeaponPackVol`, not in git). The pack's headless mannequin arms and weapon meshes are driven from C++: animations loop for idle, walk and sprint, play once for fire, reload and equip, and the pack's shot sounds, muzzle flashes and impact effects are spawned from code. The mapping for each gun is in `Config/DefaultGame.ini` under `[/Script/GraylightSalvage.GLSWeaponArt]`, including the hip and aim-down-sights offsets you'll want to tune. A gun without art uses the cube gun.

## Code map

All code is in `Source/GraylightSalvage/`.

| File | What it does |
| --- | --- |
| `GLSArtSettings` | Which art-pack meshes replace the cubes (read from `DefaultGame.ini`) |
| `GLSWeaponArt` | Per-gun arms, weapon mesh, animations, sounds and effects (read from `DefaultGame.ini`) |
| `GLSData` | Items, guns, trader, loot tables and rarity colors, ported 1:1. Also holds the helpers that build meshes from basic shapes. |
| `GLSLevelBuilder` | The seeded map (same mulberry32 RNG as the browser), walls, cover, spawn points, sun, sky and fog |
| `GLSGameMode` | Hideout actions, deploy, the raid timer, extraction, loot actions and the end-of-raid summary |
| `GLSCharacter` | The player: movement speeds, hitscan firing, recoil, aiming, reload, heal and the gun viewmodel |
| `GLSEnemy` | Scavenger and elite AI, moved by capsule sweeps (no navmesh needed) |
| `GLSLootContainer` | Crates, cabinets, safes, bodies and dropped piles |
| `GLSExtractZone` | Exit disc, beam and light |
| `GLSPlayerController` | Key polling and the Slate menus (hideout, summary, pause, loot and backpack panels) |
| `GLSHUD` | Canvas HUD: health, ammo, timer, extract markers, minimap, crosshair, hit markers and prompts |
| `GLSGameInstance`, `GLSSaveGame` | Save and load |

## Known gaps

This port was written without an Unreal editor to test against, so expect to fix a compile error or two on the first build. Tuning such as light brightness, mouse sensitivity and fog density will need a pass once it runs.

Placeholders that you'd replace for a real game:

- There's no audio.
- Tracers and impacts are debug lines, which don't show up in Shipping builds. They could be replaced with Niagara effects.
- Characters and guns are built from cubes. They could be swapped for real meshes and animations.
- Input is read by polling keys instead of using Enhanced Input assets.
- The browser's touch controls aren't ported.
