# Rendering and upscaling

UE 5.8 with DX12/SM6, Lumen GI and reflections, virtual shadow maps, volumetric fog and TSR. Dynamic lighting restores station fixtures, flicker, red alert state and detailed legacy props. Runtime procedural meshes preserve the legacy vertex data and do not use Nanite. Native mesh conversion and profiling remain outstanding.

## DLSS

The project now includes an optional C++ vendor adapter in Upscaling.cpp. It is disabled at build time unless Plugins/DLSS/DLSS.uplugin is installed on Win64. Use NVIDIA's matching UE 5.8 archive from https://developer.nvidia.com/rtx/dlss or its plugin archive. Scripts/InstallDLSS.ps1 accepts a local ZIP, enables the copied plugins locally and never commits binaries. Rebuild and re-import using Setup.ps1.

The adapter queries hardware and mode support, enables/disables DLSS using the DLSS library and sets the vendor-reported screen percentage. Native TSR (100%) and quality TSR (66.7%) remain usable without the SDK. The F9/title/settings controls share the persistent selection. DLAA, quality, balanced, performance and ultra performance are offered only if reported supported. The optional vendor build path needs verification against the actual package and RTX hardware. Frame generation, Reflex, ray reconstruction, FSR and XeSS are not integrated.

For FSR and XeSS later use the matching official vendor plugins: https://gpuopen.com/unreal-engine/ and https://www.intel.com/content/www/us/en/developer/articles/technical/xess-plugin-for-unreal-engine.html. Never enable two temporal upscalers simultaneously. Test standalone and shipping rather than PIE only.

## Visual parity

The original Godot shaders use world-space patina masks, packed material channels, fake wet reflections, CRT waves, steam, grain and lens distortion. The UE port now uses vertex colors, approximate roughness/metal/emission, deck/hull textures, matte coat and glossy eyes, but is not pixel-identical. Replace runtime mesh sections with native static assets and test Nanite/Lumen once the visual baseline is verified.
