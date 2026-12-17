# Dead Air — Unreal port

Independent Unreal Engine 5.8 C++ remake of [Dead Air Remastered](https://github.com/MadCuzDev/dead-air-remastered). The original is unchanged; the Legacy submodule pins its exact source and assets.

## Status

The first native slice was compiled and launched locally on UE 5.8.4 at commit 9da1daa. The later source changes restore the title/lobby, multiplayer round options, Weaver surface movement and 48-link gait, spatial claw contacts, original props and vertex materials, first-person receiver, Listener animation, audio and settings. **The later changes have not been built or run in Unreal yet.** See [migration checklist](Docs/Migration.md) for outstanding parity and test requirements.

## Windows setup

Install UE 5.8 (5.8.4 was used for the first successful build), Visual Studio C++ game development tools, Windows SDK and the .NET Framework Developer Pack 4.8.1 if UBT reports missing NetFxSDK.

Close the game and editor before rebuilding. From the repository root:

```powershell
git pull --ff-only
git submodule update --init --recursive
powershell -ExecutionPolicy Bypass -File .\Scripts\Setup.ps1 -EngineRoot "$env:USERPROFILE\Epic Games\UE_5.8" -NoLaunch
.\Scripts\Play.cmd
```

Use the actual engine directory if the launcher installed elsewhere. Setup copies the original mesh data, builds the editor module, imports assets (including synthesized claw sounds), and creates the map. Play.cmd with no arguments opens the title screen; Play.cmd Weaver 2 opens a hard Weaver listen-server shift directly. Play.cmd /editor opens the editor; Play.cmd /join 127.0.0.1:27606 connects directly.

## Controls

WASD / mouse, Shift sprint, F flashlight, RMB focus/pin, E hold near relay + A/D tune or hold E near downed teammate, Q ping, Tab map. Esc opens settings; F5/F6/F7 change/reset sensitivity, F8 reduced FX, F9 upscaling, F11 fullscreen. Use the title screen to choose monster and difficulty, start solo, host a lobby, or enter a host address and join. The lobby host starts the shift. F1/F2/F3 remain direct-development round shortcuts.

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
