#include "Upscaling.h"
#include "HAL/IConsoleManager.h"
#if DEADAIR_WITH_DLSS
#include "DLSSLibrary.h"
#endif

namespace DeadAirUpscale {
const TCHAR* Label(int32 Mode){
    static const TCHAR* Labels[]={TEXT("TSR / Native"),TEXT("TSR / Quality"),TEXT("DLAA"),TEXT("DLSS / Quality"),TEXT("DLSS / Balanced"),TEXT("DLSS / Performance"),TEXT("DLSS / Ultra Performance")};
    return Labels[FMath::Clamp(Mode,0,6)];
}
#if DEADAIR_WITH_DLSS
static bool Query(int32 Mode,FIntPoint Resolution,float& Percentage){
    static const UDLSSMode Modes[]={UDLSSMode::DLAA,UDLSSMode::Quality,UDLSSMode::Balanced,UDLSSMode::Performance,UDLSSMode::UltraPerformance};
    if(Mode<2||Mode>6||!UDLSSLibrary::IsDLSSSupported())return false;
    bool Supported=false,Fixed=false;
    float Min=0,Max=0,Unused=0;
    UDLSSLibrary::GetDLSSModeInformation(Modes[Mode-2],FVector2D(Resolution.X,Resolution.Y),Supported,Percentage,Fixed,Min,Max,Unused);
    return Supported&&Percentage>0;
}
#endif
bool Available(int32 Mode,FIntPoint Resolution){
    if(Mode==0||Mode==1)return true;
#if DEADAIR_WITH_DLSS
    float Percent=0;return Query(Mode,Resolution,Percent);
#else
    return false;
#endif
}
bool Apply(int32 Mode,FIntPoint Resolution){
    float Percent=Mode==1?66.7f:100.f;
    if(Mode<0||Mode>6)return false;
#if DEADAIR_WITH_DLSS
    if(Mode>=2&&!Query(Mode,Resolution,Percent))return false;
    if(UDLSSLibrary::IsDLSSSupported())UDLSSLibrary::EnableDLSS(Mode>=2);
#else
    if(Mode>=2)return false;
#endif
    if(auto* V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))V->Set(4,ECVF_SetByGameSetting);
    if(auto* V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))V->Set(Percent,ECVF_SetByGameSetting);
    return true;
}
}
