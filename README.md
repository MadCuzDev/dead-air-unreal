# Dead Air — Unreal port

Independent Unreal Engine 5.8 C++ remake of [Dead Air Remastered](https://github.com/MadCuzDev/dead-air-remastered). The original is unchanged; the Legacy submodule pins its exact source and assets.

## Status

The native port through commit 0fa60a7 was reported compiled, imported and launched locally on UE 5.8.4, with the Deck automation test passing. The source contains title/lobby, multiplayer round options, Weaver surface movement and 48-link gait, spatial claw contacts, original props and vertex materials, first-person receiver, Listener animation, audio and settings. Qwen subsequently reported the launch-routing tests and title screen working at 1d499d0. The menu has now been ported from Legacy/game/ui.gd, including its original fonts, coordinates, animated station camera and monster preview. This newer UI needs local build and interaction testing. See [migration checklist](Docs/Migration.md) for outstanding parity and test requirements.

## Windows setup

Install UE 5.8 (5.8.4 was used for the first successful build), Visual Studio C++ game development tools, Windows SDK and the .NET Framework Developer Pack 4.8.1 if UBT reports missing NetFxSDK.

Close the game and editor before rebuilding. From the repository root:

```powershell
git pull --ff-only
git submodule update --init --recursive
powershell -ExecutionPolicy Bypass -File .\Scripts\Setup.ps1 -EngineRoot "$env:USERPROFILE\Epic Games\UE_5.8" -NoLaunch
.\Scripts\Play.cmd
```

Use the actual engine directory if the launcher installed elsewhere. Setup copies the original mesh data, builds the editor module, imports assets (including synthesized claw sounds), and creates the map. Play.cmd with no arguments requests the title screen; Play.cmd Weaver 2 requests a hard Weaver listen-server shift directly. The game defaults to the title in standalone without explicit shift options. To diagnose startup, search Saved/Logs/DeadAir.log for `DeadAir: InitGame`, `DeadAir: InitGameState`, `DeadAir: State BeginPlay` and `DeadAir: HUD`. Screen 0 = shift, 1 = title, 2 = lobby, 3 = result. For a title launch, expect screen 1 at all four stages and three initialized relays. Play.cmd /editor opens the editor; Play.cmd /join 127.0.0.1:27606 connects directly. Before launching, Play.cmd compares the compiled module and the imported content against the sources they came from (Scripts/Rebuild.ps1) and refreshes whatever fell behind, so a `git pull` cannot leave you launching a build that predates the code you just pulled; `Play.cmd /check` reports that status without launching, `/rebuild` forces a refresh, and `/nobuild` starts the existing build untouched. A refresh needs the module file unlocked, so close any open game or editor window first. Menu text is drawn from the three typefaces staged under `Content/LegacyRaw/fonts`; if the menus show their panels, waveform and arrows but no words, that folder is missing its `.ttf` files (run Setup again), and a healthy start logs each one as `successfully added to font face map`.

## Original model fidelity

The pinned Godot submodule is authoritative. Setup/Rebuild call PrepareModels.ps1, which checks all 27 original mesh blobs against their Git object IDs and copies them without modifying a byte. The Weaver was generated at runtime in Godot; the same unmodified generator is now executed in a temporary Godot project to export its body, two jaws, shared cornea and six detailed links. The export captures SurfaceTool arrays before GPU upload, without changing geometry or RNG calls. It also invokes the original world.build_deck with its original seed to export station prop/primitive/light transforms, using the original Godot quad for the deck and hull surfaces. The export runs once and is cached until the source changes. Godot is not required to play the Unreal game after exporting. Set `DEADAIR_GODOT` if the executable is not found; your Godot 4.8 executable in Documents is detected automatically. No primitive placeholder is used for either monster.

The models retain source vertices, normals, indices, vertex colors and packed UV data with only axis/unit conversion. All 27 original model names, 10 Weaver mesh types, the original quad and the exact source layout are checked during import. The layout includes label metadata; world-space text, steam/halos and exact light intensity conversion are not yet matched. Unreal's vertex color storage, renderer, shaders and current IK implementation can differ; exact pixel parity is not yet validated. Run Setup and inspect both monsters and other players before declaring parity.

## Controls

WASD / mouse, Shift sprint, F flashlight, RMB focus/pin, E hold near relay + A/D tune or hold E near downed teammate, Q ping, Tab map. Esc opens the pause menu; F5/F6/F7 change/reset sensitivity, F8 reduced FX, F9 upscaling, F11 fullscreen. Use the title screen to choose monster and difficulty, start solo, open Host Co-op or Join Crew, read the field manual and difficulty help, and adjust settings (including the original 1–400% mouse slider). The lobby host starts the shift. F1/F2/F3 remain direct-development round shortcuts.

For multiplayer use matching commits and builds. The host listens on UDP 27606. Unreal and the old Godot edition are not wire-compatible. Direct IP only; no matchmaking, voice or external backend.

## DLSS

The optional Win64 adapter builds against the official NVIDIA DLSS plugin when present in Plugins/DLSS. Download the matching UE 5.8 archive from NVIDIA, then run:

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\InstallDLSS.ps1 -Archive "C:\path\to\official-UE5.8-DLSS.zip"
```

Re-run Setup.ps1. The installer copies vendor plugin directories and enables them in the local uproject. Do not commit licensed plugin binaries or local plugin-enable entries. With the plugin and compatible hardware, F9 cycles supported DLAA/DLSS modes as well as TSR. Without the plugin, it only offers TSR. The optional adapter has not been compiled with the vendor package yet. See [graphics notes](Docs/Graphics.md).

## Tests

```powershell
powershell -ExecutionPolicy Bypass -File .\Scripts\Test.ps1 -EngineRoot "$env:USERPROFILE\Epic Games\UE_5.8"
```

Test both monsters, all four difficulties, two clients, late joins, revive, all relay sites, exit and loss. See the legacy QA sources for detailed baseline behavior. Original credits and licenses are in Legacy/game.
