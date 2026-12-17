#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "WeaverMotion.h"
#include "DeckGame.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class USoundAttenuation;
class UAudioComponent;
class UProceduralMeshComponent;
class USceneComponent;

USTRUCT()
struct FDeckRelay {
    GENERATED_BODY()
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() int32 Dial=0;
    UPROPERTY() int32 Target=30;
    UPROPERTY() float Progress=0;
    UPROPERTY() bool Done=false;
};

UCLASS()
class ADeckCharacter : public ACharacter {
    GENERATED_BODY()
public:
    ADeckCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Torch;
    UPROPERTY(Replicated) bool Lamp=true;
    UPROPERTY(Replicated) bool Focus=false;
    UPROPERTY(Replicated) bool Sprint=false;
    UPROPERTY(Replicated) bool Down=false;
    UPROPERTY(Replicated) float Energy=1;
    UPROPERTY(Replicated) float Power=1;
    UPROPERTY(Replicated) float Shield=3;
    UPROPERTY(Replicated) float Revive=0;
    UPROPERTY(Replicated) int32 Tuning=-1;
    UPROPERTY(Replicated) FVector PingLocation=FVector::ZeroVector;
    UPROPERTY(Replicated) float PingUntil=0;
    bool ShowMap=false;
    bool Using=false;
    bool WantsFocus=false;
    bool WantsSprint=false;
    bool WantsLamp=true;
    bool Winded=false;
    bool Hot=false;
    float DialAxis=0;
    float DialTimer=0;
    float Sensitivity=1;
    bool ReducedFX=false;
    bool SettingsOpen=false;
    float Volume=.7f;
    float Brightness=1.f;
    void AdjustVolume(float Delta);
    void AdjustBrightness(float Delta);
    void Fullscreen();
    void ReturnTitle();
    int32 Upscaler=0;
    FString UpscalerLabel;
    void CycleUpscaler();
    void ApplyUpscaler();
    UPROPERTY() TObjectPtr<UAudioComponent> Drone;
    UPROPERTY() TObjectPtr<UAudioComponent> RadioNoise;
    float StepClock=0, PulseClock=0, WhisperClock=14;
    bool LocalReady=false;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Receiver;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CrewShell;
    UPROPERTY() TObjectPtr<USceneComponent> CrewRig;
    UPROPERTY() TObjectPtr<USceneComponent> ReceiverRig;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> CrewBoots;
    float ReceiverReach=1.f;
    void InitLocal();
    void ToggleSettings();
    void SetMousePercent(int32 Percent);
    void PlayMenuClick();
    void ToggleReduced();
    void Capture();
    void Restore();
private:
    float InputTimer=0;
    float LastCommand=0;
    void Forward(float Value);
    void Right(float Value);
    void LookYaw(float Value);
    void LookPitch(float Value);
    void SprintOn();void SprintOff();
    void FocusOn();void FocusOff();
    void UseOn();void UseOff();
    void ToggleLamp();void Ping();void MapOn();void MapOff();
    void SensDown();void SensUp();void SensReset();
    void RestartListener();void RestartWeaver();void NextDifficulty();
    void ChangeSensitivity(float Value);
    UFUNCTION(Server,Unreliable) void ServerInput(bool InSprint,bool InFocus,bool InLamp,bool InUse,float InDial);
    UFUNCTION(Server,Reliable) void ServerPing();
    void ApplyInput(bool InSprint,bool InFocus,bool InLamp,bool InUse,float InDial);
};

UCLASS()
class ADeckState : public AGameStateBase {
    GENERATED_BODY()
public:
    ADeckState();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(Replicated) TArray<FDeckRelay> Relays;
    UPROPERTY(Replicated) FVector Beast=FVector(2880,1080,0);
    UPROPERTY(Replicated) float BeastYaw=0;
    UPROPERTY(Replicated) FWeaverMotion Surface;
    UPROPERTY(Replicated) float Windup=0;
    UPROPERTY(Replicated) float Rush=0;
    UPROPERTY(Replicated) float Time=0;
    UPROPERTY(Replicated) bool Awake=false;
    UPROPERTY(Replicated) int32 FrontEnd=0; // 0 shift, 1 title, 2 lobby
    UPROPERTY(Replicated) bool Pinned=false;
    UPROPERTY(Replicated) bool Weaver=false;
    UPROPERTY(Replicated) int32 Difficulty=1;
    UPROPERTY(Replicated) int32 Result=0;
    UPROPERTY(Replicated) int32 Cleared=0;
    UPROPERTY(Replicated) bool Recall=true;
    UPROPERTY(Replicated) FString Notice;
    void InitRound();
    int32 Nearby(const ADeckCharacter* P) const;
private:
    UPROPERTY() TObjectPtr<AActor> Architecture;
    UPROPERTY() TObjectPtr<AActor> Monster;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RelayMarkers;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Legs;
    UPROPERTY() TObjectPtr<USceneComponent> WeaverBody;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> WeaverJaws;
    UPROPERTY() TObjectPtr<USceneComponent> ListenerRig;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
    TArray<FLinearColor> OriginalLightColors;
    TArray<float> LightPhase;
    TArray<float> LightPower;
    UPROPERTY() TArray<TObjectPtr<AActor>> RelayActors;
    UPROPERTY() TObjectPtr<UMaterialInterface> Metal;
    UPROPERTY() TObjectPtr<UMaterialInterface> Coat;
    UPROPERTY() TObjectPtr<UMaterialInterface> Floor;
    UPROPERTY() TObjectPtr<UMaterialInterface> Wall;
    UPROPERTY() TObjectPtr<UMaterialInterface> WallWarm;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ListenerLimbs;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Fans;
    UPROPERTY() TObjectPtr<UMaterialInterface> Eye;
    UPROPERTY() TObjectPtr<UMaterialInterface> Amber;
    UPROPERTY() TObjectPtr<UMaterialInterface> Green;
    TArray<FVector> Route;
    FVector Heard=FVector::ZeroVector;
    float Memory=0,Rest=0,Repath=0;
    FWeaverLeg Feet[8];
    FQuat VisualFrame=FQuat::Identity;
    FVector VisualCenter=FVector::ZeroVector;
    FVector PriorRoot=FVector::ZeroVector;
    FVector RushDirection=FVector::ZeroVector;
    float Phase=0, Cooldown=0, ClimbDelay=0, ListenerStep=0;
    bool RigReady=false;
    bool WasAwake=false;
    UPROPERTY() TObjectPtr<USoundAttenuation> SpatialAudio;
    bool VisualWeaver=false;
    int32 LastCleared=0;
    void BuildDeck();
    void BuildMonster();
    void BuildRelays();
    void UpdateVisuals(float Delta);
    void Hunt(float Delta,const TArray<ADeckCharacter*>& Active);
    bool MoveOnSurface(float Delta,ADeckCharacter* Target,float Closest,const FVector& Nearest);
    void AnimateWeaver(float Delta,const FVector& Root,const FQuat& Orientation,bool Reset);
    void SpatialCue(const TCHAR* Name,FVector Position,float Volume,float Pitch);
};

UCLASS()
class ADeckMode : public AGameModeBase {
    GENERATED_BODY()
public:
    ADeckMode();
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
    virtual void InitGameState() override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayerController,const FUniqueNetIdRepl& UniqueId,const FString& Options,const FString& Portal) override;
private:
    int32 SelectedFrontEnd=1;
    bool SelectedWeaver=false;
    int32 SelectedDifficulty=1;
};

UCLASS()
class ADeckHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void MenuEscape();
private:
    enum class EPage : uint8 { Title, Host, Join, Connecting, Lobby, Guide, Help, Options, Pause, Settings, End };
    EPage Page=EPage::Title, HelpFrom=EPage::Title;
    FString Address=TEXT("127.0.0.1"),Nick=TEXT("DIVER"),MenuNotice;
    int32 LastScreen=-1;
    int32 LastLoggedScreen=-2;
    int32 EditField=0;
    bool MouseWasDown=false,DraggingSlider=false,SelectAll=false;
    double ConnectStarted=0;
    void DrawFrontEnd(ADeckCharacter* P,ADeckState* S);
    void SetPage(EPage Next);
    void SaveMenu(ADeckState* S);
    void EditText(APlayerController* PC,FString& Value,int32 Limit,bool IsName);

};
