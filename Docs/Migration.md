# Conversion checklist

Source pinned to 80e1a8a9c5bfd09eb504b596903838e2dcb300a3. This is a source-level prototype, not a feature-complete conversion.

| System | Initial port |
|---|---|
| Fixed deck and randomized relay sites | Implemented in C++ |
| Tuning targets, progress, extraction | Implemented; needs parity tests |
| First-person, sprint, flashlight, focus, sensitivity | Implemented; needs engine validation |
| Difficulty table and solo recall | Implemented; Weaver leap tuning retained for future parity |
| Native listen-server replication | Implemented; untested (no Godot interoperability) |
| Downed operators, revive, ping | Implemented; untested |
| Original architecture/Listener asset loading | Original meshdata loader and texture importer; visual parity untested |
| Weaver | Prototype eight articulated legs and body; not the original solver |
| Full wall/ceiling traversal, ambush, foot contacts | Outstanding |
| Original screen/CRT/steam shaders, HUD and lobby | Outstanding |
| Exact footsteps, radio static, reduced effects, full settings | Outstanding |
| Vendor upscaling | Outstanding |
| Compile, editor run, standalone, shipping, 2–4 player soak | Outstanding |

Next validation: run Setup.ps1 on Windows, inspect Unreal Build Tool/UHT diagnostics, verify the 17×17 map and colliders, relay sites, AI grid route, all difficulty levels, and one solo win/loss. Then test two clients, reconnect, late joins, revival and host disconnect. Compare the original qa tests against UE automation coverage. The original procedural leg solver in Legacy/game/weaver_leg.gd and footholds.gd should be ported before declaring parity.
