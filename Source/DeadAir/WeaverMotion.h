#pragma once
#include "CoreMinimal.h"
#include "WeaverMotion.generated.h"

UENUM()
enum class EWeaverSurface : uint8 { Floor, Wall, Ceiling, Ambush, Drop };

USTRUCT()
struct FWeaverMotion {
    GENERATED_BODY()
    UPROPERTY() EWeaverSurface Mode=EWeaverSurface::Floor;
    UPROPERTY() float Height=73;
    UPROPERTY() FQuat Frame=FQuat::Identity;
    UPROPERTY() float Elapsed=0;
    // Only authority uses the following route data; clients need the pose above.
    FVector Wall=FVector::ZeroVector, Along=FVector::ZeroVector, Anchor=FVector::ZeroVector;
    FVector Start=FVector::ZeroVector, Landing=FVector::ZeroVector;
    float WallTime=0;
    bool OnFloor() const {return Mode==EWeaverSurface::Floor;}
};

struct FWeaverLeg {
    FVector Foot=FVector::ZeroVector, Normal=FVector::UpVector, Start=FVector::ZeroVector, Goal=FVector::ZeroVector;
    FVector OldNormal=FVector::UpVector, NextNormal=FVector::UpVector, Rest=FVector::ZeroVector, Pole=FVector::ZeroVector;
    float Progress=1;
    bool Ready=false, Planted=false;
};
