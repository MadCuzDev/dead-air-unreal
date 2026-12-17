#include "DeckGameInstance.h"
#include "Engine/World.h"
void UDeckGameInstance::Init(){
    Super::Init();
    if(GEngine){
        GEngine->OnNetworkFailure().AddUObject(this,&UDeckGameInstance::NetworkFailure);
        GEngine->OnTravelFailure().AddUObject(this,&UDeckGameInstance::TravelFailure);
    }
}
void UDeckGameInstance::Shutdown(){
    if(GEngine){
        GEngine->OnNetworkFailure().RemoveAll(this);
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    Super::Shutdown();
}
void UDeckGameInstance::NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Error){
    if(World&&World->GetGameInstance()!=this)return;
    if(!World&&GetWorld()&&GetWorld()->WorldType==EWorldType::PIE)return;
    ConnectionNotice=TEXT("Connection lost or failed. Check the host address and UDP 27606.");
    UE_LOG(LogTemp,Warning,TEXT("DeadAir: Network failure %d: %s"),int32(Type),*Error);
}
void UDeckGameInstance::TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Error){
    if(World&&World->GetGameInstance()!=this)return;
    if(!World&&GetWorld()&&GetWorld()->WorldType==EWorldType::PIE)return;
    ConnectionNotice=TEXT("Connection failed. Check the host address.");
    UE_LOG(LogTemp,Warning,TEXT("DeadAir: Travel failure %d: %s"),int32(Type),*Error);
}
