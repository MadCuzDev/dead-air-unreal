# Rendering and upscaling

UE 5.8 is the selected target for the vendor plugin ecosystem. The project is configured for DX12, SM6, Lumen GI/reflections, virtual shadow maps, and TSR. The native baseline does not require third-party DLLs.

## DLSS first

1. Download NVIDIA's Unreal plugin matching the installed engine from https://developer.nvidia.com/rtx/dlss.
2. Extract the actual plugin directories into this project's Plugins/ folder, observing NVIDIA's distribution terms.
3. In the editor enable the appropriate DLSS/Streamline plugins (the exact modules depend on the vendor release); restart and check plugin load logs.
4. Verify Super Resolution and DLAA via the vendor's provided settings or Blueprint/C++ API, check hardware support, then integrate the supported modes into a dedicated graphics menu. Keep TSR as a fallback. Test Reflex and frame generation separately after baseline performance is measured.
5. Test standalone and a shipping build on an RTX GPU; make sure UI, volumetric fog, moving legs and shadows are stable and motion vectors are correct.

FSR: https://gpuopen.com/unreal-engine/
XeSS: https://www.intel.com/content/www/us/en/developer/articles/technical/xess-plugin-for-unreal-engine.html

Use matching engine versions and never enable more than one temporal upscaler simultaneously. No proprietary plugin or SDK is redistributed here; vendor features are **not implemented or verified** by the initial port. The procedural meshes are conventional geometry, not Nanite. Convert the larger assets to native static meshes with Nanite when the asset pipeline is validated. Hardware ray tracing is compiled in; Lumen's software path remains an option. Avoid benchmarking PIE alone.
