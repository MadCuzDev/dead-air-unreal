#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "DeckGameInstance.generated.h"

UCLASS()
class UDeckGameInstance : public UGameInstance {
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;
    FString ConnectionNotice;
private:
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Error);
    void TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error);
};
