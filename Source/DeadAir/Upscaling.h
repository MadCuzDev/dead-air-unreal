#pragma once
#include "CoreMinimal.h"

namespace DeadAirUpscale {
    // 0 TSR native, 1 TSR quality, 2 DLAA, 3 DLSS quality,
    // 4 DLSS balanced, 5 DLSS performance, 6 DLSS ultra performance.
    bool Available(int32 Mode,FIntPoint Resolution);
    bool Apply(int32 Mode,FIntPoint Resolution);
    const TCHAR* Label(int32 Mode);
}
