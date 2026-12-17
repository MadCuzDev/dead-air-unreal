# Conversion and validation checklist

Legacy revision: 80e1a8a9c5bfd09eb504b596903838e2dcb300a3. The handover reports that the UE baseline through 0fa60a7 compiled and launched, with asset import and the Deck automation test succeeding. That does not establish gameplay parity. The launch-routing fix and Launch automation test introduced afterward are not locally verified; no engine is available to this editing environment.

| System | Status |
|---|---|
| 17x17 deck, randomized relay sites, collision, route search | Implemented; rule automation added |
| Relay tuning, extraction, downed operators, revival, ping | Implemented; needs parity tests |
| First-person movement, sensitivity, lamp, focus, sprint | Implemented; settings expanded |
| Difficulty table and solo recall | Implemented |
| Listener | Original body parts and procedural stride restored |
| Weaver pursuit | Wall approach/traverse, ceiling pursuit, ambush/drop and floor rush source ported |
| Weaver visuals | Eight world-space feet, six links each, traces against walls and prop triangles, matte body, batched coat hairs, non-emissive glossy eyes |
| Weaver spatial footfalls | Eight generated mono taps; local spatial playback and surface pitch |
| Station dressing | Original props, texture imports, vertex colors, fan rotation, fixture lighting, alarm lights |
| Audio | Receiver static, drone, heartbeat, whispers, footstep and basic events; mix not exact |
| Title, lobby, end and settings | Original 1280×720 Canvas layout, original staged fonts/colors, title camera and monster preview, host/join fields, lobby, guide, help, settings, pause/end pages ported; local interaction/visual comparison and network-failure flow still require validation |
| Listen server | Implemented; requires two- to four-player validation |
| DLSS | Optional vendor adapter and installer; SDK and hardware tests outstanding |
| FSR, XeSS, frame generation, Reflex | Not yet implemented |
| Exact Weaver geometry, leg taper and individual leg hairs | Original generator exported directly (body, two jaws, cornea, six link types incl. hair); imported topology and transforms need local verification |
| CRT, steam, screen effects, complete reduced FX parity | Outstanding |
| Native static mesh/Nanite import | Outstanding; procedural geometry currently used |
| Build, render, packaging, multiplayer tests for latest changes | Outstanding |

## Model audit

All 27 original binary model files are pinned by Git blob ID in Scripts/ModelManifest.json. PrepareModels.ps1 copies them byte-for-byte, including bootl and bootr (previously unused). The original Godot generator emits 10 additional mesh files into LegacyRaw/models. Unreal's runtime uses those meshes with no substitute primitives for the monsters. The same Godot world.build_deck generates the station's prop, primitive and light transforms using its original random seed; Unreal reads that layout and uses the source quad for hull/deck geometry. World-space labels are exported as metadata but still need rendering. Geometry is source-derived; material appearance, rendering, world dressing and animation remain subject to comparison.

Generated materials are rebuilt on every import. UE 5.8 resolves material expression inputs by name and answers with an empty name for most node classes, so only the first pin is reachable that way; ImportLegacy.py wires through one helper that raises when the engine refuses a connection, and multiplies two node outputs through a two-input Custom node because Multiply's second pin is unreachable.

## Acceptance checklist

1. Build current main with UE 5.8.4 and run Setup.ps1 again; fix any UHT, compiler and Python import issues first. Close any older editor/game process and test `Play.cmd /menu /wait` in a fresh process. Check the four `DeadAir:` startup log lines for screen 1 and three relays. Test Solo Shift, Return to Title, Host Lobby and Start Shift in sequence. Explicit direct launch `Play.cmd Weaver 2 /wait` should report screen 0 and difficulty 2.
2. Run Scripts/Test.ps1 and inspect Automation log. Run the original gameplay control list in Legacy/PLAY.txt, checking both monsters at each difficulty.
3. Verify the Weaver pins correctly overhead, reaches walls without crossing them, lands on the floor before capture, and has no repeated audio during pinning. Compare against Legacy/qa/surfaces.gd, legs.gd, coat.gd and footfalls.gd.
4. Test two clients, late join during a shift, revive, four-player cap, host departure, relay synchronization and exit conditions. Verify direct IP join from title.
5. Compare graphics on RTX hardware; measure frame time and VRAM with and without DLSS and validate temporal motion vectors around the legs, fog and HUD.
6. Package a Windows Shipping build, confirm assets stage correctly, and include Legacy/game/CREDITS.txt plus applicable font/engine/vendor notices. A successful editor launch alone does not establish release readiness.
