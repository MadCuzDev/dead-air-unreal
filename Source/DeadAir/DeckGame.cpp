#include "DeckGame.h"
#include "DeckRules.h"
#include "Upscaling.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/InputComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "InputCoreTypes.h"

namespace {
ADeckState* State(const AActor* A){return A->GetWorld()->GetGameState<ADeckState>();}
void StartRound(AActor* Context,bool Weaver,int32 Difficulty){
    UWorld* World=Context->GetWorld();
    if(World->GetNetMode()==NM_Standalone){
        UGameplayStatics::OpenLevel(Context,FName(TEXT("/Game/Maps/Station06")),true,Deck::RoundOptions(Weaver,Difficulty));
    }else if(Context->HasAuthority()){
        const FString URL=FString(TEXT("/Game/Maps/Station06?"))+Deck::RoundOptions(Weaver,Difficulty,World->GetNetMode()==NM_ListenServer);
        World->ServerTravel(URL,true);
    }
}
UMaterialInterface* Mat(const TCHAR* Name){
    return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/DeadAirImported/Materials/%s.%s"),Name,Name));
}
UStaticMesh* Shape(const TCHAR* Name){
    return LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Name,Name));
}
void Cue(UWorld* World,const TCHAR* Name,FVector At){
    auto* Sound=LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/DeadAirImported/Audio/%s.%s"),Name,Name));
    if(Sound) UGameplayStatics::PlaySoundAtLocation(World,Sound,At);
}
AActor* NewVisual(UWorld* World){
    AActor* A=World->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(A);
    A->SetRootComponent(Root);
    Root->RegisterComponent();
    return A;
}
UStaticMeshComponent* Piece(AActor* A,const TCHAR* ShapeName,FVector P,FVector Size,UMaterialInterface* Material,bool Collision=false,FRotator Rotation=FRotator::ZeroRotator){
    auto* C=NewObject<UStaticMeshComponent>(A);
    C->SetupAttachment(A->GetRootComponent());
    C->SetStaticMesh(Shape(ShapeName));
    C->SetRelativeLocation(P);
    C->SetRelativeRotation(Rotation);
    C->SetRelativeScale3D(Size/100.f);
    if(Material) C->SetMaterial(0,Material);
    C->SetCollisionProfileName(Collision?TEXT("BlockAll"):TEXT("NoCollision"));
    C->RegisterComponent();
    return C;
}
UPointLightComponent* Light(AActor* A,FVector P,FLinearColor Color,float Intensity,float Radius){
    auto* L=NewObject<UPointLightComponent>(A);
    L->SetupAttachment(A->GetRootComponent());
    L->SetRelativeLocation(P);
    L->SetLightColor(Color);
    L->SetIntensity(Intensity);
    L->SetAttenuationRadius(Radius);
    L->SetCastShadows(false);
    L->RegisterComponent();
    return L;
}
// Legacy binary: uint32 vertex/index counts; positions, normals, RGBA, UV, indices.
// Godot metres (X,Y up,Z) -> Unreal centimetres (X,Y deck,Z up). Swap winding.
UProceduralMeshComponent* Prop(AActor* A,const TCHAR* Name,FVector Location,UMaterialInterface* Material,float Yaw=0,bool Trace=false,USceneComponent* Parent=nullptr){
    TArray<uint8> Bytes;
    const FString Path=FPaths::ProjectContentDir()/TEXT("LegacyRaw/models")/(FString(Name)+TEXT(".meshdata"));
    if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<8) return nullptr;
    int32 V=0,I=0;
    FMemory::Memcpy(&V,Bytes.GetData(),4); FMemory::Memcpy(&I,Bytes.GetData()+4,4);
    if(V<=0||I<=0||I%3||8ll+48ll*V+4ll*I!=Bytes.Num()) return nullptr;
    const auto ReadFloat=[&](int64 Offset){float F;FMemory::Memcpy(&F,Bytes.GetData()+Offset,4);return F;};
    TArray<FVector> Vert,Norm;TArray<FVector2D> UV;TArray<FLinearColor> Color;TArray<int32> Tri;TArray<FProcMeshTangent> Tangents;
    Vert.Reserve(V);Norm.Reserve(V);UV.Reserve(V);Color.Reserve(V);Tangents.Reserve(V);Tri.SetNumUninitialized(I);
    for(int J=0;J<V;++J){
        int64 B=8ll+12ll*J,N=8ll+12ll*V+12ll*J,C=8ll+24ll*V+16ll*J,U=8ll+40ll*V+8ll*J;
        Vert.Add(FVector(ReadFloat(B),ReadFloat(B+8),ReadFloat(B+4))*100);
        Norm.Add(FVector(ReadFloat(N),ReadFloat(N+8),ReadFloat(N+4)).GetSafeNormal());
        Color.Add(FLinearColor(ReadFloat(C),ReadFloat(C+4),ReadFloat(C+8),ReadFloat(C+12)));
        UV.Add(FVector2D(ReadFloat(U),ReadFloat(U+4)));
        const FVector Axis=FMath::Abs(Norm.Last().Z)>.95?FVector::RightVector:FVector::UpVector;
        Tangents.Add(FProcMeshTangent(FVector::CrossProduct(Axis,Norm.Last()).GetSafeNormal(),false));
    }
    FMemory::Memcpy(Tri.GetData(),Bytes.GetData()+8ll+48ll*V,I*4ll);
    for(int J=0;J<I;J+=3){if(Tri[J]<0||Tri[J]>=V||Tri[J+1]<0||Tri[J+1]>=V||Tri[J+2]<0||Tri[J+2]>=V)return nullptr;Swap(Tri[J+1],Tri[J+2]);}
    auto* C=NewObject<UProceduralMeshComponent>(A);
    C->SetupAttachment(Parent?Parent:A->GetRootComponent());
    C->SetRelativeLocation(Location);
    C->SetRelativeRotation(FRotator(0,Yaw,0));
    C->bUseComplexAsSimpleCollision=true;
    C->SetCollisionEnabled(Trace?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
    C->SetCollisionResponseToAllChannels(ECR_Ignore);
    if(Trace)C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    C->RegisterComponent();
    C->CreateMeshSection_LinearColor(0,Vert,Tri,Norm,UV,Color,Tangents,Trace);
    if(Material) C->SetMaterial(0,Material);
    return C;
}
UProceduralMeshComponent* WeaverFuzz(AActor* A,UMaterialInterface* Material){
    if(!Material)return nullptr;
    FRandomStream Random(6381);
    TArray<FVector> V,N;TArray<int32> T;TArray<FVector2D> UV;TArray<FLinearColor> C;TArray<FProcMeshTangent> Tangents;
    const FVector Centers[]={{-42,0,72},{9,0,55},{39,0,57}};
    const FVector Radii[]={{59,46,43},{48.6,36,27.8},{22.5,30.7,22.7}};
    const int Counts[]={5800,2250,3500};
    const float Lengths[]={7.2,5.9,4.1};
    for(int B=0;B<3;++B)for(int I=0;I<Counts[B];++I){
        double Z=Random.FRandRange(-1,1),Azi=I*2.39996+Random.FRandRange(-.18,.18);
        double W=FMath::Sqrt(FMath::Max(0.,1-Z*Z));FVector D(W*FMath::Cos(Azi),W*FMath::Sin(Azi),Z);
        FVector Root=Centers[B]+D*Radii[B];
        if(Root.X>46&&FMath::Abs(Root.Y)<26&&Root.Z>55)continue;
        FVector Normal=(D/Radii[B]).GetSafeNormal(),Comb(-1,Root.Y>0?.42:-.42,-.28);
        FVector Cross=FVector::CrossProduct(Normal,Comb).GetSafeNormal();if(Cross.IsNearlyZero())Cross=FVector::RightVector;
        FVector Brush=(FVector::CrossProduct(Cross,Normal)+Cross*Random.FRandRange(-.36,.36)).GetSafeNormal();
        float L=Lengths[B]*Random.FRandRange(.51,1.1)*(I%13==0?1.68f:1.f);
        FVector Dir=Normal*Random.FRandRange(.36,.82)+Brush*.66;
        FVector Width=Cross*L*.057, Mid=Root+Dir*L*.55,Tip=Root+(Dir+Brush*.22-Normal*.17)*L;
        int Base=V.Num();
        V.Add(Root-Width);V.Add(Root+Width);V.Add(Mid-Width*.51);V.Add(Mid+Width*.51);V.Add(Tip);
        for(int K=0;K<5;++K){N.Add(Normal);UV.Add(FVector2D(0,1));C.Add(FLinearColor(.08,.075,.07,1));}
        for(int Index:{0,1,2,2,1,3,2,3,4})T.Add(Base+Index);
    }
    auto* Mesh=NewObject<UProceduralMeshComponent>(A);Mesh->SetupAttachment(A->GetRootComponent());Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->RegisterComponent();Mesh->CreateMeshSection_LinearColor(0,V,T,N,UV,C,Tangents,false);Mesh->SetMaterial(0,Material);return Mesh;
}
TArray<ADeckCharacter*> Crew(UWorld* W){
    TArray<ADeckCharacter*> Out;
    for(TActorIterator<ADeckCharacter> It(W);It;++It) if(It->GetController())Out.Add(*It);
    return Out;
}
void BeamBetween(UStaticMeshComponent* C,FVector A,FVector B,float Width){
    const FVector D=B-A;
    C->SetRelativeLocation((A+B)*.5);
    C->SetRelativeRotation(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator());
    C->SetRelativeScale3D(FVector(Width,Width,D.Size())/100.f);
}
}

ADeckCharacter::ADeckCharacter(){
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=true;
    GetCapsuleComponent()->InitCapsuleSize(48,88);
    bUseControllerRotationYaw=true;
    GetCharacterMovement()->bOrientRotationToMovement=false;
    GetCharacterMovement()->MaxWalkSpeed=325;
    GetCharacterMovement()->MaxAcceleration=2200;
    GetCharacterMovement()->BrakingDecelerationWalking=1900;
    GetCharacterMovement()->bCanWalkOffLedges=false;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(GetCapsuleComponent());Camera->SetRelativeLocation(FVector(0,0,75));Camera->bUsePawnControlRotation=true;Camera->FieldOfView=90;
    Torch=CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));Torch->SetupAttachment(Camera);
    Torch->SetRelativeLocation(FVector(10,0,-10));Torch->SetIntensity(16000);Torch->SetAttenuationRadius(2300);Torch->SetOuterConeAngle(36);Torch->SetInnerConeAngle(18);
    Torch->SetLightColor(FLinearColor(1,.91,.75));
    auto* Body=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CrewBody"));
    Body->SetupAttachment(GetCapsuleComponent());Body->SetStaticMesh(Shape(TEXT("Cylinder")));Body->SetRelativeScale3D(FVector(.7,.7,1.45));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);Body->SetOwnerNoSee(true);
}
void ADeckCharacter::BeginPlay(){
    Super::BeginPlay();
    if(GetNetMode()!=NM_DedicatedServer){
        CrewShell=Prop(this,TEXT("crew"),FVector(0,0,-88),Mat(TEXT("M_Patina")),-90);
        if(CrewShell){CrewShell->SetOwnerNoSee(true);TArray<UStaticMeshComponent*> Parts;GetComponents(Parts);for(auto* Part:Parts)if(Part->GetFName()==TEXT("CrewBody"))Part->SetVisibility(false);}
    }
    if(IsLocallyControlled())InitLocal();
}
void ADeckCharacter::InitLocal(){
    if(LocalReady||!IsLocallyControlled()||GetNetMode()==NM_DedicatedServer)return;
    LocalReady=true;
    if(IsLocallyControlled()&&GConfig){GConfig->GetInt(TEXT("DeadAir.Settings"),TEXT("Upscaler"),Upscaler,GGameUserSettingsIni);GConfig->GetFloat(TEXT("DeadAir.Settings"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->GetFloat(TEXT("DeadAir.Settings"),TEXT("Brightness"),Brightness,GGameUserSettingsIni);Volume=FMath::Clamp(Volume,0.f,1.f);Brightness=FMath::Clamp(Brightness,.5f,2.f);GConfig->GetBool(TEXT("DeadAir.Settings"),TEXT("ReducedFX"),ReducedFX,GGameUserSettingsIni);GConfig->GetFloat(TEXT("DeadAir.Settings"),TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);Sensitivity=FMath::Clamp(Sensitivity,.01f,4.f);}
    ApplyUpscaler();
    Receiver=Prop(this,TEXT("receiver"),FVector(45,27,-22),Mat(TEXT("M_Patina")),90,false,Camera.Get());
    if(Receiver){Receiver->SetRelativeScale3D(FVector(.667));Receiver->SetOnlyOwnerSee(true);Receiver->SetCastShadow(false);}
    if(auto* Sound=LoadObject<USoundBase>(nullptr,TEXT("/Game/DeadAirImported/Audio/drone.drone")))Drone=UGameplayStatics::SpawnSound2D(this,Sound,.22f,1.f,0.f,nullptr,false,false);
    if(auto* Sound=LoadObject<USoundBase>(nullptr,TEXT("/Game/DeadAirImported/Audio/static.static")))RadioNoise=UGameplayStatics::SpawnSound2D(this,Sound,.001f,1.f,0.f,nullptr,false,false);
}
void ADeckCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADeckCharacter,Lamp);DOREPLIFETIME(ADeckCharacter,Focus);DOREPLIFETIME(ADeckCharacter,Sprint);DOREPLIFETIME(ADeckCharacter,Down);
    DOREPLIFETIME(ADeckCharacter,Energy);DOREPLIFETIME(ADeckCharacter,Power);DOREPLIFETIME(ADeckCharacter,Shield);DOREPLIFETIME(ADeckCharacter,Revive);DOREPLIFETIME(ADeckCharacter,Tuning);
    DOREPLIFETIME(ADeckCharacter,PingLocation);DOREPLIFETIME(ADeckCharacter,PingUntil);
}
void ADeckCharacter::SetupPlayerInputComponent(UInputComponent* I){
    Super::SetupPlayerInputComponent(I);
    I->BindAxis(TEXT("Forward"),this,&ADeckCharacter::Forward);I->BindAxis(TEXT("Right"),this,&ADeckCharacter::Right);
    I->BindAxis(TEXT("Yaw"),this,&ADeckCharacter::LookYaw);I->BindAxis(TEXT("Pitch"),this,&ADeckCharacter::LookPitch);
    I->BindAction(TEXT("Sprint"),IE_Pressed,this,&ADeckCharacter::SprintOn);I->BindAction(TEXT("Sprint"),IE_Released,this,&ADeckCharacter::SprintOff);
    I->BindAction(TEXT("Focus"),IE_Pressed,this,&ADeckCharacter::FocusOn);I->BindAction(TEXT("Focus"),IE_Released,this,&ADeckCharacter::FocusOff);
    I->BindAction(TEXT("Use"),IE_Pressed,this,&ADeckCharacter::UseOn);I->BindAction(TEXT("Use"),IE_Released,this,&ADeckCharacter::UseOff);
    I->BindAction(TEXT("Lamp"),IE_Pressed,this,&ADeckCharacter::ToggleLamp);I->BindAction(TEXT("Ping"),IE_Pressed,this,&ADeckCharacter::Ping);
    I->BindAction(TEXT("DeckMap"),IE_Pressed,this,&ADeckCharacter::MapOn);I->BindAction(TEXT("DeckMap"),IE_Released,this,&ADeckCharacter::MapOff);
    I->BindKey(EKeys::F1,IE_Pressed,this,&ADeckCharacter::RestartListener);I->BindKey(EKeys::F2,IE_Pressed,this,&ADeckCharacter::RestartWeaver);
    I->BindKey(EKeys::F3,IE_Pressed,this,&ADeckCharacter::NextDifficulty);
    I->BindKey(EKeys::F11,IE_Pressed,this,&ADeckCharacter::Fullscreen);
    I->BindKey(EKeys::F9,IE_Pressed,this,&ADeckCharacter::CycleUpscaler);
    I->BindKey(EKeys::Escape,IE_Pressed,this,&ADeckCharacter::ToggleSettings);I->BindKey(EKeys::F8,IE_Pressed,this,&ADeckCharacter::ToggleReduced);
    I->BindKey(EKeys::F5,IE_Pressed,this,&ADeckCharacter::SensDown);I->BindKey(EKeys::F6,IE_Pressed,this,&ADeckCharacter::SensUp);I->BindKey(EKeys::F7,IE_Pressed,this,&ADeckCharacter::SensReset);
}
void ADeckCharacter::Forward(float V){if(!Down&&!Using&&!SettingsOpen&&(!State(this)||!State(this)->FrontEnd)) AddMovementInput(GetActorForwardVector(),V);}
void ADeckCharacter::Right(float V){DialAxis=V;if(!Down&&!Using&&!SettingsOpen&&(!State(this)||!State(this)->FrontEnd)) AddMovementInput(GetActorRightVector(),V);}
void ADeckCharacter::LookYaw(float V){if(!SettingsOpen&&(!State(this)||!State(this)->FrontEnd))AddControllerYawInput(V*.132f*Sensitivity);}
void ADeckCharacter::LookPitch(float V){if(!SettingsOpen&&(!State(this)||!State(this)->FrontEnd))AddControllerPitchInput(V*.132f*Sensitivity);}
void ADeckCharacter::SprintOn(){WantsSprint=true;}void ADeckCharacter::SprintOff(){WantsSprint=false;}
void ADeckCharacter::FocusOn(){WantsFocus=true;}void ADeckCharacter::FocusOff(){WantsFocus=false;}
void ADeckCharacter::UseOn(){Using=true;}void ADeckCharacter::UseOff(){Using=false;}
void ADeckCharacter::ToggleLamp(){if(!SettingsOpen){WantsLamp=!WantsLamp;if(IsLocallyControlled())Cue(GetWorld(),TEXT("switch"),GetActorLocation());}}
void ADeckCharacter::MapOn(){ShowMap=true;}void ADeckCharacter::MapOff(){ShowMap=false;}
void ADeckCharacter::Ping(){ServerPing();}
void ADeckCharacter::SensDown(){ChangeSensitivity(-.05f);}void ADeckCharacter::SensUp(){ChangeSensitivity(.05f);}void ADeckCharacter::SensReset(){ChangeSensitivity(1-Sensitivity);}
void ADeckCharacter::ApplyUpscaler(){
    FIntPoint Res(1920,1080);if(auto* PC=Cast<APlayerController>(GetController())){int32 X=0,Y=0;PC->GetViewportSize(X,Y);if(X>0&&Y>0)Res=FIntPoint(X,Y);}
    if(!DeadAirUpscale::Apply(Upscaler,Res)){Upscaler=0;DeadAirUpscale::Apply(0,Res);}
    UpscalerLabel=DeadAirUpscale::Label(Upscaler);
}
void ADeckCharacter::CycleUpscaler(){
    FIntPoint Res(1920,1080);if(auto* PC=Cast<APlayerController>(GetController())){int32 X=0,Y=0;PC->GetViewportSize(X,Y);if(X>0&&Y>0)Res=FIntPoint(X,Y);}
    for(int I=1;I<=7;++I){int32 Next=(Upscaler+I)%7;if(DeadAirUpscale::Available(Next,Res)){Upscaler=Next;break;}}
    ApplyUpscaler();if(GConfig){GConfig->SetInt(TEXT("DeadAir.Settings"),TEXT("Upscaler"),Upscaler,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
}
void ADeckCharacter::Fullscreen(){if(auto* U=UGameUserSettings::GetGameUserSettings()){U->SetFullscreenMode(U->GetFullscreenMode()==EWindowMode::Windowed?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);U->ApplySettings(false);ApplyUpscaler();}}
void ADeckCharacter::AdjustVolume(float D){Volume=FMath::Clamp(Volume+D,0.f,1.f);if(GConfig){GConfig->SetFloat(TEXT("DeadAir.Settings"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}}
void ADeckCharacter::AdjustBrightness(float D){Brightness=FMath::Clamp(Brightness+D,.5f,2.f);if(GConfig){GConfig->SetFloat(TEXT("DeadAir.Settings"),TEXT("Brightness"),Brightness,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}}
void ADeckCharacter::ReturnTitle(){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,TEXT("Title=1"));}
void ADeckCharacter::ToggleSettings(){
    SettingsOpen=!SettingsOpen;WantsSprint=false;WantsFocus=false;Using=false;DialAxis=0;
}
void ADeckCharacter::ToggleReduced(){
    ReducedFX=!ReducedFX;if(GConfig){GConfig->SetBool(TEXT("DeadAir.Settings"),TEXT("ReducedFX"),ReducedFX,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
}
void ADeckCharacter::ChangeSensitivity(float V){Sensitivity=FMath::Clamp(Sensitivity+V,.01f,4.f);if(GConfig){GConfig->SetFloat(TEXT("DeadAir.Settings"),TEXT("MouseSensitivity"),Sensitivity,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}}
void ADeckCharacter::RestartListener(){if(HasAuthority())if(auto* S=State(this);S&&!S->FrontEnd)StartRound(this,false,S->Difficulty);}
void ADeckCharacter::RestartWeaver(){if(HasAuthority())if(auto* S=State(this);S&&!S->FrontEnd)StartRound(this,true,S->Difficulty);}
void ADeckCharacter::NextDifficulty(){if(HasAuthority())if(auto* S=State(this);S&&!S->FrontEnd)StartRound(this,S->Weaver,(S->Difficulty+1)%4);}
void ADeckCharacter::ApplyInput(bool InSprint,bool InFocus,bool InLamp,bool InUse,float InDial){
    WantsSprint=InSprint;WantsFocus=InFocus;WantsLamp=InLamp;Using=InUse;DialAxis=FMath::IsFinite(InDial)?FMath::Clamp(InDial,-1.f,1.f):0;
    LastCommand=GetWorld()->GetTimeSeconds();
}
void ADeckCharacter::ServerInput_Implementation(bool A,bool B,bool C,bool D,float E){ApplyInput(A,B,C,D,E);}
void ADeckCharacter::ServerPing_Implementation(){
    auto* S=State(this);if(!S||S->Time+6<PingUntil)return;
    PingLocation=GetActorLocation();
    if(!Down){FVector F=GetActorForwardVector();for(int I=1;I<=64;++I){FVector Next=GetActorLocation()+F*I*24;if(!Deck::Open(Deck::Grid(Next)))break;PingLocation=Next;}}
    PingUntil=S->Time+7;
}
void ADeckCharacter::Capture(){
    Down=true;GetCharacterMovement()->StopMovementImmediately();Revive=0;
}
void ADeckCharacter::Restore(){Down=false;Revive=0;Shield=State(this)?Deck::Difficulties[State(this)->Difficulty].Grace:5;}
void ADeckCharacter::Tick(float Delta){
    Super::Tick(Delta);
    if(IsLocallyControlled())InitLocal();
    if(IsLocallyControlled()){
        InputTimer-=Delta;
        if(InputTimer<=0){const bool Menu=SettingsOpen||(State(this)&&State(this)->FrontEnd);if(HasAuthority())ApplyInput(!Menu&&WantsSprint,!Menu&&WantsFocus,WantsLamp,!Menu&&Using,Menu?0:DialAxis);else ServerInput(!Menu&&WantsSprint,!Menu&&WantsFocus,WantsLamp,!Menu&&Using,Menu?0:DialAxis);InputTimer=.05;}
    }
    if(HasAuthority()){
        if(!IsLocallyControlled()&&GetWorld()->GetTimeSeconds()-LastCommand>.44){WantsSprint=false;WantsFocus=false;Using=false;DialAxis=0;}
        Shield=FMath::Max(0.f,Shield-Delta);
        Focus=WantsFocus&&!Hot&&!Down;Sprint=WantsSprint&&!Winded&&!Focus&&!Using&&!Down&&GetVelocity().SizeSquared2D()>100;
        Lamp=WantsLamp;
        Energy=FMath::Clamp(Energy+Delta*(Sprint?-.2f:.112f),0.f,1.f);
        Power=FMath::Clamp(Power+Delta*(Focus?-.205f:.105f),0.f,1.f);
        if(Energy<=0)Winded=true;else if(Energy>.23)Winded=false;
        if(Power<=0)Hot=true;else if(Power>.38)Hot=false;
    }
    const bool LocalFocus=IsLocallyControlled()?WantsFocus&&Power>0:Focus;
    const bool LocalSprint=IsLocallyControlled()?WantsSprint&&Energy>0:Sprint;
    GetCharacterMovement()->MaxWalkSpeed=(Down||Using||SettingsOpen||(State(this)&&(State(this)->Result||State(this)->FrontEnd)))?0:(LocalFocus?200:(LocalSprint?560:325));
    Torch->SetVisibility(!Down&&(Lamp||Focus));
    Torch->SetOuterConeAngle(Focus?17:36);Torch->SetIntensity(Focus?30000:16000);
    if(IsLocallyControlled()){
        auto* S=State(this);
        const float T=GetWorld()->GetTimeSeconds();
        Camera->PostProcessSettings.bOverride_AutoExposureBias=true;Camera->PostProcessSettings.AutoExposureBias=FMath::Log2(Brightness);
        const bool Moving=GetVelocity().SizeSquared2D()>100&&!Down&&!SettingsOpen;
        Camera->SetRelativeLocation(FVector(0,0,Down?-41:75+(ReducedFX?0:Moving?FMath::Sin(T*(Sprint?13:9))*3.4:0)));
        StepClock-=Delta;PulseClock-=Delta;WhisperClock-=Delta;
        if(Drone){if(!Drone->IsPlaying())Drone->Play();Drone->SetVolumeMultiplier(.22f*Volume);}
        if(RadioNoise){if(!RadioNoise->IsPlaying())RadioNoise->Play();float V=.001f;if(S&&!S->FrontEnd&&!S->Result){if(S->Awake)V=.35f*FMath::Clamp(1.f-float(FVector::Dist2D(GetActorLocation(),S->Beast))/2300.f,0.f,1.f);if(Tuning>=0)V=.22f;}RadioNoise->SetVolumeMultiplier(V*Volume);}
        if(Receiver){Receiver->SetVisibility(!Down&&(!S||!S->FrontEnd));Receiver->SetRelativeLocation(FVector(45,27,-22+(Moving&&!ReducedFX?FMath::Sin(T*9)*.6:0)-(Sprint?5:0)));}
        if(WhisperClock<=0&&S&&!S->FrontEnd&&!S->Result){Cue(GetWorld(),TEXT("whisper"),GetActorLocation()+FRotator(0,FMath::FRandRange(0.f,360.f),0).Vector()*300);WhisperClock=FMath::FRandRange(17.f,38.f);}
        if(Moving&&StepClock<=0){if(auto* Sound=LoadObject<USoundBase>(nullptr,TEXT("/Game/DeadAirImported/Audio/step.step")))UGameplayStatics::PlaySound2D(this,Sound,(Sprint?.32:.16)*Volume,FMath::FRandRange(.86,1.13));StepClock=Sprint?.275:.449;}
        if(S&&S->Awake&&!S->Result){
            float Dist=FVector::Dist2D(GetActorLocation(),S->Beast);
            if(Dist<1600&&PulseClock<=0){if(auto* Sound=LoadObject<USoundBase>(nullptr,TEXT("/Game/DeadAirImported/Audio/pulse.pulse")))UGameplayStatics::PlaySound2D(this,Sound,.5f*(1-Dist/1800)*Volume);PulseClock=.45+Dist*.00045;}
        }
    }else Camera->SetRelativeLocation(FVector(0,0,Down?-41:75));
    Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView,Sprint?97.f:90.f,Delta,6));
}

ADeckState::ADeckState(){PrimaryActorTick.bCanEverTick=true;SetNetUpdateFrequency(20.f);}
void ADeckState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADeckState,Relays);DOREPLIFETIME(ADeckState,Beast);DOREPLIFETIME(ADeckState,BeastYaw);DOREPLIFETIME(ADeckState,Time);
    DOREPLIFETIME(ADeckState,Surface);DOREPLIFETIME(ADeckState,Windup);DOREPLIFETIME(ADeckState,Rush);
    DOREPLIFETIME(ADeckState,FrontEnd);
    DOREPLIFETIME(ADeckState,Awake);DOREPLIFETIME(ADeckState,Pinned);DOREPLIFETIME(ADeckState,Weaver);DOREPLIFETIME(ADeckState,Difficulty);
    DOREPLIFETIME(ADeckState,Result);DOREPLIFETIME(ADeckState,Cleared);DOREPLIFETIME(ADeckState,Recall);DOREPLIFETIME(ADeckState,Notice);
}
void ADeckState::InitRound(){
    Difficulty=FMath::Clamp(Difficulty,0,3);Relays.Reset();
    for(int I=0;I<3;++I){FDeckRelay R;R.Position=Deck::At(Deck::Sites[I][FMath::RandRange(0,1)])+FVector(0,-148,0);R.Dial=FMath::RandRange(0,12);R.Target=FMath::RandRange(22,37);Relays.Add(R);}
    Recall=Difficulty!=3;Notice=TEXT("FIND THE THREE RELAYS / HOLD TAB FOR MAP");
}
void ADeckState::BeginPlay(){
    Super::BeginPlay();
    if(HasAuthority()&&Relays.IsEmpty())InitRound();
    UE_LOG(LogTemp,Display,TEXT("DeadAir: State BeginPlay screen=%d relays=%d authority=%d"),FrontEnd,Relays.Num(),int32(HasAuthority()));
    if(GetNetMode()!=NM_DedicatedServer) {Metal=Mat(TEXT("M_Patina"));if(!Metal)Metal=Mat(TEXT("M_Metal"));Coat=Mat(TEXT("M_Coat"));Floor=Mat(TEXT("M_DeckWet"));if(!Floor)Floor=Mat(TEXT("M_Floor"));Wall=Mat(TEXT("M_HullCold"));if(!Wall)Wall=Mat(TEXT("M_Wall"));WallWarm=Mat(TEXT("M_HullWarm"));if(!WallWarm)WallWarm=Wall;Eye=Mat(TEXT("M_Eye"));Amber=Mat(TEXT("M_Amber"));Green=Mat(TEXT("M_Green"));}
    BuildDeck();
    if(GetNetMode()!=NM_DedicatedServer){
        SpatialAudio=NewObject<USoundAttenuation>(this);
        SpatialAudio->Attenuation.bAttenuate=true;SpatialAudio->Attenuation.bSpatialize=true;
        SpatialAudio->Attenuation.AttenuationShapeExtents=FVector(180,0,0);
        SpatialAudio->Attenuation.FalloffDistance=2120;
        BuildMonster();BuildRelays();
    }
}
void ADeckState::BuildDeck(){
    Architecture=NewVisual(GetWorld());
    const bool Visual=GetNetMode()!=NM_DedicatedServer;
    FRandomStream Random(6381);
    auto AddLight=[&](FVector P,FLinearColor Color,float Power,float Range){
        auto* L=Light(Architecture,P,Color,Power,Range);
        L->SetVolumetricScatteringIntensity(.8f);
        Lights.Add(L);OriginalLightColors.Add(Color);LightPower.Add(Power);LightPhase.Add(Random.FRandRange(0,8.54));
        return L;
    };
    for(int Y=0;Y<Deck::N;++Y)for(int X=0;X<Deck::N;++X){
        FIntPoint Cell(X,Y);if(!Deck::Open(Cell))continue;
        FVector P=Deck::At(Cell);
        Piece(Architecture,TEXT("Cube"),P+FVector(0,0,-10),FVector(360,360,20),Floor,true);
        Piece(Architecture,TEXT("Cube"),P+FVector(0,0,317),FVector(360,360,40),Wall,true);
        const bool Across=Deck::Open(Cell+FIntPoint(1,0))&&Deck::Open(Cell-FIntPoint(1,0));
        const float Turn=Across?90:0;
        if(Visual){
            Prop(Architecture,TEXT("overhead"),P,Metal,Turn,true);
            if(Random.FRand()<.37||Cell==FIntPoint(8,14)||Cell==FIntPoint(3,3))Prop(Architecture,TEXT("loops"),P+FVector(-47,-13,12.6),Metal,Turn,true);
            if(Random.FRand()<.21)Prop(Architecture,TEXT("litter"),P+FVector(55,17,0),Metal,Turn);
            if(Random.FRand()<.13||Cell==FIntPoint(8,14))Prop(Architecture,TEXT("flex"),P,Metal,Turn,true);
        }
        for(auto D:Deck::Directions)if(!Deck::Open(Cell+D)){
            const FVector W=P+FVector(D.X*180,D.Y*180,150);
            Piece(Architecture,TEXT("Cube"),W,FVector(D.X?16:360,D.Y?16:360,300),Y<6?WallWarm.Get():Wall.Get(),true);
            if(!Visual)continue;
            const FVector In=P+FVector(D.X*179,D.Y*179,0);
            // Godot wall prop local +Y points into the hallway after axis conversion.
            float Yaw=FMath::RadiansToDegrees(FMath::Atan2(float(D.X),float(-D.Y)));
            Prop(Architecture,TEXT("trim"),In,Metal,Yaw,true);
            bool RelayWall=false;
            if(D==FIntPoint(0,-1))for(int R=0;R<3;++R)for(int K=0;K<2;++K)if(Cell==Deck::Sites[R][K])RelayWall=true;
            if(RelayWall||(X==8&&Y==15))continue;
            int Variant=Random.RandRange(0,10);
            if(Cell==FIntPoint(8,14))Variant=D==FIntPoint(1,0)?6:2;
            if(Cell==FIntPoint(8,12))Variant=D==FIntPoint(1,0)?2:8;
            if((X==1||X==15)&&D.X&&Y%3==1){
                Prop(Architecture,TEXT("fan_case"),In+FVector(0,0,157.5),Metal,Yaw,true);
                if(auto* Fan=Prop(Architecture,TEXT("impeller"),In+FVector(-D.X*33,-D.Y*33,157.5),Metal,Yaw))Fans.Add(Fan);
                AddLight(In+FVector(-D.X*79,-D.Y*79,168),FLinearColor(1,.35,.08),1300,375);
            }else if(Variant==9||(Y==1&&D==FIntPoint(0,-1)&&X%2)){
                Prop(Architecture,TEXT("switches"),In,Metal,Yaw,true);AddLight(In+FVector(-D.X*72,-D.Y*72,187),FLinearColor(1,.55,.17),600,310);
            }else if(Variant==10)Prop(Architecture,TEXT("oxygen"),In,Metal,Yaw,true);
            else if(Variant<3)Prop(Architecture,TEXT("valves"),In,Metal,Yaw,true);
            else if(Variant==3)Prop(Architecture,TEXT("louvre"),In,Metal,Yaw,true);
            else if(Variant<6)Prop(Architecture,TEXT("locker"),In,Metal,Yaw,true);
            else if(Variant==6||Variant==8){
                Prop(Architecture,TEXT("sconce"),In+FRotator(0,Yaw,0).RotateVector(FVector(126,0,228)),Metal,Yaw,true);
                AddLight(In+FRotator(0,Yaw,0).RotateVector(FVector(126,46,228)),FLinearColor(1,.13,.04),1600,375);
            }
        }
        if(!Visual)continue;
        const bool Hero=Y==3||(X==8&&Y>=10);
        const bool Fixture=(!Hero&&(X+2*Y)%4==0)||(Y==3&&(X==2||X==5||X==10||X==14))||(X==8&&(Y==14||Y==11));
        if(Fixture){
            const bool Red=Cell==FIntPoint(2,3)||Cell==FIntPoint(10,3)||Cell==FIntPoint(8,11)||(!Hero&&Random.FRand()<.24);
            Prop(Architecture,TEXT("troffer"),P+FVector(0,0,296.3),Metal,Turn,true);
            for(float A:{-12.f,12.f})Piece(Architecture,TEXT("Cube"),P+FRotator(0,Turn,0).RotateVector(FVector(A,0,293)),FVector(7.8,159,6.1),Red?Amber.Get():Green.Get(),false,FRotator(0,Turn,0));
            AddLight(P+FVector(0,0,270),Red?FLinearColor(1,.13,.035):FLinearColor(.24,.68,.9),Cell==FIntPoint(5,3)?4800:2700,628);
        }
        if((Y==3&&X%3==0)||(X==8&&(Y==12||Y==14))||(!Hero&&Random.FRand()<.13))Prop(Architecture,TEXT("bulkhead"),P+FVector(0,-64,0),Metal,Turn,true);
        if(Cell==FIntPoint(5,3)||Cell==FIntPoint(8,11))AddLight(P+FVector(-100,0,126),Y==3?FLinearColor(.04,.65,1):FLinearColor(1,.08,.01),3500,500);
    }
    if(Visual){
        Prop(Architecture,TEXT("lift"),Deck::Start()+FVector(0,160,0),Metal,0,true);
        AddLight(Deck::Start()+FVector(0,0,230),FLinearColor(1,.38,.08),2500,500);
        auto* Fog=GetWorld()->SpawnActor<AExponentialHeightFog>();
        auto* FC=Fog->GetComponent();FC->SetFogDensity(.035);FC->SetFogHeightFalloff(.1);FC->SetVolumetricFog(true);
    }
}
void ADeckState::BuildMonster(){
    if(Monster)Monster->Destroy();
    Monster=NewVisual(GetWorld());VisualWeaver=Weaver;Legs.Reset();ListenerLimbs.Reset();RigReady=false;
    if(!Weaver){
        if(!Prop(Monster,TEXT("thorax"),FVector::ZeroVector,Metal))Piece(Monster,TEXT("Cylinder"),FVector(0,0,135),FVector(60,45,150),Coat);
        ListenerLimbs.Add(Prop(Monster,TEXT("skull"),FVector(0,14.7,226.7),Metal));
        ListenerLimbs.Add(Prop(Monster,TEXT("legl"),FVector(-10.4,0,121),Metal));
        ListenerLimbs.Add(Prop(Monster,TEXT("legr"),FVector(10.4,0,121),Metal));
        ListenerLimbs.Add(Prop(Monster,TEXT("arml"),FVector(-35.6,-4.5,193.8),Metal));
        ListenerLimbs.Add(Prop(Monster,TEXT("armr"),FVector(35.6,-4.5,193.8),Metal));
    }else{
        // X is forward, Y is lateral, Z is the surface normal.
        Piece(Monster,TEXT("Sphere"),FVector(-42,0,72),FVector(118,92,86),Coat);
        Piece(Monster,TEXT("Sphere"),FVector(9,0,55),FVector(97,72,56),Coat);
        Piece(Monster,TEXT("Sphere"),FVector(39,0,57),FVector(45,61,45),Coat);
        const float EyeX[]={60.1f,56.1f,46.f,51.5f};
        const float EyeY[]={6.9f,17.4f,22.6f,12.4f};
        const float EyeZ[]={4.4f,3.8f,12.f,16.3f};
        const float Radius[]={6.1f,3.9f,2.8f,2.7f};
        for(float Side:{-1.f,1.f})for(int I=0;I<4;++I){
            float R=Radius[I];Piece(Monster,TEXT("Sphere"),FVector(EyeX[I]+R*.86,Side*EyeY[I],55+EyeZ[I]),FVector(R*1.88,R*2,R*2),Eye);
        }
        for(float Side:{-1.f,1.f}){
            Piece(Monster,TEXT("Sphere"),FVector(57,Side*12,43),FVector(23,18,26),Coat);
            Piece(Monster,TEXT("Cone"),FVector(65,Side*11,25),FVector(8,8,27),Coat,false,FRotator(180,0,0));
        }
        WeaverFuzz(Monster,Mat(TEXT("M_CoatHair")));
        for(int I=0;I<48;++I)Legs.Add(Piece(Monster,TEXT("Cylinder"),FVector::ZeroVector,FVector(8,8,70),Coat));
    }
    Monster->SetActorHiddenInGame(!Awake);
}
void ADeckState::BuildRelays(){
    for(auto A:RelayActors)if(A)A->Destroy();
    RelayActors.Reset();RelayMarkers.Reset();
    for(auto& R:Relays){
        auto* A=NewVisual(GetWorld());A->SetActorLocation(R.Position);RelayActors.Add(A);
        if(!Prop(A,TEXT("console"),FVector::ZeroVector,Metal,0,true))Piece(A,TEXT("Cube"),FVector(0,0,100),FVector(90,40,200),Metal);
        RelayMarkers.Add(Piece(A,TEXT("Cube"),FVector(0,40,210),FVector(80,6,13),Amber));
        Light(A,FVector(0,45,240),FLinearColor(1,.45,.12),1000,400);
    }
}
int32 ADeckState::Nearby(const ADeckCharacter* P)const{
    for(int I=0;I<Relays.Num();++I){
        const FVector Delta=Relays[I].Position-P->GetActorLocation();
        if(!Relays[I].Done&&Delta.Size2D()<215&&FVector::DotProduct(Delta.GetSafeNormal2D(),P->GetActorForwardVector())>.33)return I;
    }return -1;
}
void ADeckState::UpdateVisuals(float Delta){
    if(GetNetMode()==NM_DedicatedServer)return;
    if(!Monster||VisualWeaver!=Weaver)BuildMonster();
    if(RelayActors.Num()!=Relays.Num())BuildRelays();
    else for(int I=0;I<RelayActors.Num();++I)if(!RelayActors[I]->GetActorLocation().Equals(Relays[I].Position,1)){BuildRelays();break;}
    const FVector Old=Monster->GetActorLocation();
    if(Weaver){
        const FQuat Target=Surface.OnFloor()?FRotator(0,BeastYaw,0).Quaternion():Surface.Frame;
        const FVector Center=Beast+FVector(0,0,Surface.Height);
        const bool Reset=!RigReady||FVector::DistSquared(Center,VisualCenter)>115*115;
        float K=Reset||Surface.Mode==EWeaverSurface::Drop?1.f:FMath::Min(1.f,Delta*23);
        VisualCenter=FMath::Lerp(VisualCenter,Center,K);
        VisualFrame=FQuat::Slerp(VisualFrame,Target,K).GetNormalized();
        FVector Root=VisualCenter-VisualFrame.RotateVector(FVector::UpVector)*73;
        Monster->SetActorLocationAndRotation(Root,VisualFrame);
        if(Awake)AnimateWeaver(Delta,Root,VisualFrame,Reset);
        else RigReady=false;
    }else{
        FVector Pos=FVector::Dist2D(Old,Beast)>300?Beast:FMath::VInterpTo(Old,Beast,Delta,14);
        Monster->SetActorLocationAndRotation(Pos,FRotator(0,BeastYaw-90,0));
        const float T=GetWorld()->GetTimeSeconds();
        const bool Moving=Awake&&!Pinned&&FVector::Dist2D(Old,Pos)>.3;
        const float Gait=Moving?FMath::Sin(T*9)*27: FMath::Sin(T*2)*1.2;
        if(ListenerLimbs.Num()==5){
            if(ListenerLimbs[0])ListenerLimbs[0]->SetRelativeRotation(FRotator(8+FMath::Sin(T*2)*5,-Gait*.25,14+FMath::Sin(T*1.63)*8));
            for(int I=1;I<5;++I)if(ListenerLimbs[I])ListenerLimbs[I]->SetRelativeRotation(FRotator(0,0,Gait*(I%2?1:-1)*(I<3?1:-.8)));
        }
        ListenerStep-=Delta;
        if(Awake&&!Pinned&&FVector::Dist2D(Old,Pos)>.3&&ListenerStep<=0){
            SpatialCue(TEXT("step"),Pos,.7,.52);ListenerStep=.48;
        }
    }
    Monster->SetActorHiddenInGame(!Awake);
    if(Awake&&!WasAwake)SpatialCue(TEXT("scream"),Monster->GetActorLocation(),.8,1);
    WasAwake=Awake;
    for(int I=0;I<RelayMarkers.Num();++I){UMaterialInterface* M=Relays[I].Done?Green.Get():Amber.Get();if(M)RelayMarkers[I]->SetMaterial(0,M);}
    if(Cleared!=LastCleared){Cue(GetWorld(),TEXT("lock"),Monster->GetActorLocation());LastCleared=Cleared;}
    auto* PC=GetWorld()->GetFirstPlayerController();auto* Local=PC?Cast<ADeckCharacter>(PC->GetPawn()):nullptr;
    const float T=GetWorld()->GetTimeSeconds();
    const bool Mild=Local&&Local->ReducedFX;
    for(int I=0;I<Lights.Num();++I){auto* L=Lights[I].Get();if(!L)continue;
        float Pulse=FMath::Fmod(T+LightPhase[I],8.54f);
        float Flick=Mild?1.f:(Pulse<.07||(Pulse>.12&&Pulse<.18))?.05f:1.f;
        L->SetLightColor(Cleared==3?FLinearColor(1,.05,.01):OriginalLightColors[I]);
        L->SetIntensity(LightPower[I]*Flick*(Cleared==3?(Mild?.47f:.52f+.32f*FMath::Sin(T*4.3f)):1.f));
        if(Local){const float D=FVector::DistSquared(L->GetComponentLocation(),Local->GetActorLocation());L->SetVisibility(D<2500*2500);L->SetCastShadows(D<700*700);}
    }
    for(const auto& Fan:Fans)if(Fan)Fan->AddLocalRotation(FRotator(0,0,Delta*52.5f));
}
void ADeckState::Tick(float Delta){
    Super::Tick(Delta);
    if(HasAuthority()&&!Result&&!FrontEnd){
        auto Players=Crew(GetWorld());TArray<ADeckCharacter*> Active;TSet<ADeckCharacter*> Reviving;TSet<int32> Operators;
        if(!Players.IsEmpty()&&!(GetNetMode()==NM_Standalone&&Players[0]->SettingsOpen)){
            Time+=Delta;Pinned=false;if(Players.Num()>1)Recall=false;
            int Inside=0;
            for(auto* P:Players){
                P->Tuning=-1;if(P->Down)continue;Active.Add(P);
                FVector Pos=P->GetActorLocation();
                if(FVector::Dist2D(Pos,Deck::Start())<265)++Inside;
                if(P->Focus&&FVector::Dist2D(Pos,Beast)<1500&&Deck::Sight(Pos,Beast)){
                    FVector Target=Beast+FVector(0,0,Weaver?Surface.Height:163);
                    FVector Aim=P->GetBaseAimRotation().Vector();
                    const FVector To=Target-(Pos+FVector(0,0,75));
                    const float Limit=Weaver&&!Surface.OnFloor()?FMath::Cos(.33+FMath::Atan2(42.,To.Size())):.942;
                    if(FVector::DotProduct(Aim,To.GetSafeNormal())>Limit)Pinned=true;
                }
                if(!P->Using)continue;
                ADeckCharacter* Victim=nullptr;
                for(auto* Q:Players)if(Q!=P&&Q->Down&&FVector::Dist2D(Pos,Q->GetActorLocation())<250&&Deck::Sight(Pos,Q->GetActorLocation())){Victim=Q;break;}
                if(Victim){Reviving.Add(Victim);Victim->Revive+=Delta*.52;if(Victim->Revive>=1){Victim->Restore();Notice=TEXT("OPERATOR / BACK ON AIR");}continue;}
                const int I=Nearby(P);if(I<0||Operators.Contains(I))continue;
                Operators.Add(I);P->Tuning=I;auto& R=Relays[I];
                if(FMath::Abs(P->DialAxis)>.5){
                    P->DialTimer-=Delta;
                    if(P->DialTimer<=0){R.Dial=FMath::Clamp(R.Dial+(P->DialAxis>0?1:-1),0,40);P->DialTimer=.085;}
                }else P->DialTimer=0;
                R.Progress=FMath::Clamp(R.Progress+Delta*(FMath::Abs(R.Dial-R.Target)<=1?.65f:-1.f),0.f,1.f);
                if(R.Progress>=1){R.Done=true;P->Tuning=-1;++Cleared;Heard=Pos;Memory=9;Rest=FMath::Max(Rest,2.8f);Notice=Cleared==3?TEXT("LIFT ONLINE / REGROUP AT EXIT"):TEXT("RELAY / SIGNAL LOCKED");}
            }
            for(auto* P:Players)if(P->Down&&!Reviving.Contains(P))P->Revive=0;
            if(Active.IsEmpty()){Result=-1;Notice=TEXT("SIGNAL LOST");}
            else if(Cleared==3&&Inside==Players.Num()&&Active.Num()==Players.Num()){Result=1;Notice=TEXT("SHIFT COMPLETE");}
            else if(Awake)Hunt(Delta,Active);
            else if(Cleared||Time>Deck::Difficulties[Difficulty].Wake){Awake=true;Notice=TEXT("MOVEMENT DETECTED / HOLD RMB TO PIN IT");}
        }
    }
    UpdateVisuals(Delta);
}
void ADeckState::Hunt(float Delta,const TArray<ADeckCharacter*>& Active){
    auto& D=Deck::Difficulties[Difficulty];Rest=FMath::Max(0.f,Rest-Delta);Memory-=Delta;Repath-=Delta;
    ADeckCharacter* Target=nullptr;float Closest=FLT_MAX;
    for(auto* P:Active){
        const FVector Pos=P->GetActorLocation();float Distance=FVector::Dist2D(Beast,Pos);
        if(P->Shield<=0&&Distance<Closest&&Distance<(P->Lamp||P->Focus?D.Lit:D.Dark)&&Deck::Sight(Beast,Pos)){Target=P;Closest=Distance;}
        if((P->Sprint||P->Tuning>=0)&&Distance<2400){Heard=Pos;Memory=7;}
    }
    if(Target){Heard=Target->GetActorLocation();Memory=6;}
    Cooldown=FMath::Max(0.f,Cooldown-Delta);
    if(Pinned||Rest>0){
        if(Weaver&&(Windup>0||Rush>0)){Windup=Rush=0;Cooldown=3.2;Repath=0;}
        if(Surface.Mode==EWeaverSurface::Ambush)Surface.Elapsed=0;
        return;
    }
    if(Weaver){
        FVector Nearest=Active[0]->GetActorLocation();
        for(auto* P:Active)if(FVector::DistSquared2D(P->GetActorLocation(),Beast)<FVector::DistSquared2D(Nearest,Beast))Nearest=P->GetActorLocation();
        if(MoveOnSurface(Delta,Target,Closest,Nearest))return;
        if(Windup>0){
            Windup=FMath::Max(0.f,Windup-Delta/D.Windup);
            if(Windup<=0)Rush=.48*D.LeapDistance/D.LeapSpeed;
            return;
        }
    }
    if(Surface.OnFloor()&&Target&&Closest<(Weaver?109.f:123.f)){
        if(Recall&&Active.Num()==1&&Crew(GetWorld()).Num()==1){Recall=false;Target->SetActorLocation(Deck::Start()+FVector(0,0,88),false,nullptr,ETeleportType::TeleportPhysics);Target->Shield=6;Notice=TEXT("EMERGENCY RECALL / LAST LIFE");}
        else {Target->Capture();Notice=TEXT("OPERATOR / SIGNAL LOST");}
        Rest=D.Rest;Memory=0;Windup=Rush=0;Route.Reset();Repath=0;return;
    }
    if(Weaver&&Surface.OnFloor()){
        if(Rush>0){
            FVector Next=Beast+RushDirection*FMath::Min(Delta,Rush)*1200*D.LeapSpeed;
            if(Deck::Free(Next,34))Beast=Next;else Rush=0;
            Rush=FMath::Max(0.f,Rush-Delta);
            if(Rush<=0){Rest=.78;Cooldown=4.2;Repath=0;}
            return;
        }
        if(Target&&Cooldown<=0&&Closest>=290&&Closest<=720*D.LeapDistance&&Deck::Sight(Beast,Heard,36)&&Deck::Free(Beast,36)){
            RushDirection=(Heard-Beast).GetSafeNormal2D();BeastYaw=RushDirection.Rotation().Yaw;Windup=.83;return;
        }
    }
    if(Repath<=0){
        Repath=.34;
        if(Memory<=0){Heard=Active[FMath::RandRange(0,Active.Num()-1)]->GetActorLocation();Memory=9;}
        Heard.Z=0;Route=Deck::Path(Beast,Heard);
    }
    if(Route.IsEmpty())return;
    while(Route.Num()>1&&Deck::Sight(Beast,Route[1],Surface.OnFloor()?26:52))Route.RemoveAt(0);
    FVector Dir=Route[0]-Beast;Dir.Z=0;
    if(Dir.Size()<8){Route.RemoveAt(0);return;}
    BeastYaw=Dir.Rotation().Yaw;
    if(Surface.Mode==EWeaverSurface::Ceiling)Surface.Frame=FRotationMatrix::MakeFromXZ(Dir.GetSafeNormal(),-FVector::UpVector).ToQuat();
    float Speed=Target?(295+Cleared*42)*D.Hunt:(225+Cleared*32)*D.Wander;
    if(Surface.Mode==EWeaverSurface::Ceiling)Speed*=1.04f;
    else if(Weaver)Speed*=Target?.8f:1.17f;
    if(Crew(GetWorld()).Num()==1)Speed*=.89;
    const FVector Next=Beast+Dir.GetSafeNormal()*FMath::Min(Dir.Size(),Speed*Delta);
    if(Deck::Free(Next,Surface.OnFloor()?26:42))Beast=Next;else {Route.Reset();Repath=0;}
}
ADeckMode::ADeckMode(){DefaultPawnClass=ADeckCharacter::StaticClass();GameStateClass=ADeckState::StaticClass();HUDClass=ADeckHUD::StaticClass();}
void ADeckMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage){
    Super::InitGame(MapName,Options,ErrorMessage);
    // Standalone and packaged launches must not silently start the AI if the
    // launcher lost its URL parameters. Dedicated servers and networked
    // PIE can still start directly. Never re-read the process command line
    // after a world transition: it contains the initial launch URL only.
    const bool DirectDefault=GetNetMode()==NM_DedicatedServer||(GetWorld()->WorldType==EWorldType::PIE&&GetNetMode()!=NM_Standalone);
    SelectedFrontEnd=static_cast<int32>(Deck::LaunchScreen(Options,DirectDefault));
    SelectedWeaver=UGameplayStatics::ParseOption(Options,TEXT("Monster")).Equals(TEXT("Weaver"),ESearchCase::IgnoreCase);
    if(SelectedFrontEnd==1&&GConfig){GConfig->GetBool(TEXT("DeadAir.Settings"),TEXT("Weaver"),SelectedWeaver,GGameUserSettingsIni);GConfig->GetInt(TEXT("DeadAir.Settings"),TEXT("Difficulty"),SelectedDifficulty,GGameUserSettingsIni);SelectedDifficulty=FMath::Clamp(SelectedDifficulty,0,3);}
    FString D=UGameplayStatics::ParseOption(Options,TEXT("Difficulty"));if(!D.IsEmpty())SelectedDifficulty=FMath::Clamp(FCString::Atoi(*D),0,3);
    UE_LOG(LogTemp,Display,TEXT("DeadAir: InitGame map=%s options=[%s] screen=%d weaver=%d difficulty=%d net=%d"),*MapName,*Options,SelectedFrontEnd,int32(SelectedWeaver),SelectedDifficulty,int32(GetNetMode()));
}
void ADeckMode::InitGameState(){
    Super::InitGameState();
    if(auto* S=GetGameState<ADeckState>()){
        S->Difficulty=SelectedDifficulty;S->Weaver=SelectedWeaver;S->FrontEnd=SelectedFrontEnd;S->InitRound();
        UE_LOG(LogTemp,Display,TEXT("DeadAir: InitGameState screen=%d relays=%d"),S->FrontEnd,S->Relays.Num());
    }else UE_LOG(LogTemp,Error,TEXT("DeadAir: Unexpected GameState class; verify map GameMode override"));
}
void ADeckMode::RestartPlayer(AController* NewPlayer){
    if(!NewPlayer||NewPlayer->GetPawn())return;
    const int Index=FMath::Clamp(GetNumPlayers()-1,0,3);
    const float Offsets[4]={-55,55,-145,145};
    FTransform Spawn(FRotator(0,-90,0),Deck::Start()+FVector(Offsets[Index],0,90));
    RestartPlayerAtTransform(NewPlayer,Spawn);
}
FString ADeckMode::InitNewPlayer(APlayerController* P,const FUniqueNetIdRepl& Id,const FString& Options,const FString& Portal){
    if(GetNumPlayers()>=4)return TEXT("Crew is full (4 operators)");
    return Super::InitNewPlayer(P,Id,Options,Portal);
}
void ADeckHUD::DrawHUD(){
    Super::DrawHUD();
    auto* P=Cast<ADeckCharacter>(GetOwningPawn());auto* S=State(this);if(!Canvas||!P||!S)return;
    const int32 CurrentScreen=S->Result?3:S->FrontEnd;
    if(CurrentScreen!=LastLoggedScreen){
        LastLoggedScreen=CurrentScreen;
        UE_LOG(LogTemp,Display,TEXT("DeadAir: HUD screen=%d relays=%d pawn=%s"),CurrentScreen,S->Relays.Num(),*GetNameSafe(P));
    }
    if(S->FrontEnd||S->Result){DrawFrontEnd(P,S);return;}
    if(LastScreen!=-1&&!P->SettingsOpen){if(auto* PC=GetOwningPlayerController()){PC->bShowMouseCursor=false;PC->SetInputMode(FInputModeGameOnly());}LastScreen=-1;}
    FLinearColor Pale(.65,.9,.93),Orange(1,.45,.1);
    DrawText(TEXT("DEAD AIR  /  STATION 06"),Pale,28,22,nullptr,1.5);
    const TCHAR* Levels[]={TEXT("EASY"),TEXT("MEDIUM"),TEXT("HARD"),TEXT("NIGHTMARE")};
    DrawText(FString::Printf(TEXT("%s  /  %s   |   RELAYS %d / 3"),S->Weaver?TEXT("WEAVER"):TEXT("LISTENER"),Levels[FMath::Clamp(S->Difficulty,0,3)],S->Cleared),Pale,28,54);
    DrawText(FString::Printf(TEXT("STAMINA %3.0f%%    FOCUS %3.0f%%    LAMP %s"),P->Energy*100,P->Power*100,P->Lamp?TEXT("ON"):TEXT("OFF")),Pale,28,78);
    DrawRect(FLinearColor(0,0,0,.65),28,101,180,6);DrawRect(Pale,28,101,180*P->Energy,6);
    DrawRect(FLinearColor(0,0,0,.65),28,112,180,6);DrawRect(Orange,28,112,180*P->Power,6);
    DrawText(S->Notice,Orange,28,132);
    DrawText(FString::Printf(TEXT("F1 Listener  F2 Weaver  F3 Difficulty  |  F5/F6 Sensitivity %d%%  F7 Reset"),FMath::RoundToInt(P->Sensitivity*100)),Pale,28,Canvas->SizeY-35);
    const float CX=Canvas->SizeX*.5f,CY=Canvas->SizeY*.5f;
    DrawRect(Pale,CX-2,CY-2,4,4);
    if(P->SettingsOpen){
        if(LastScreen!=4){LastScreen=4;if(auto* PC=GetOwningPlayerController()){PC->bShowMouseCursor=true;FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);PC->SetInputMode(Mode);}}
        DrawRect(FLinearColor(.008,.02,.025,.97),CX-270,CY-160,540,320);
        DrawText(TEXT("SETTINGS  /  ESC TO RESUME"),Pale,CX-235,CY-130,nullptr,1.4);
        DrawText(FString::Printf(TEXT("Mouse sensitivity: %d%%  [F5 - / F6 + / F7 reset]"),FMath::RoundToInt(P->Sensitivity*100)),Pale,CX-235,CY-70);
        DrawText(FString::Printf(TEXT("Reduced FX: %s  [F8]"),P->ReducedFX?TEXT("ON"):TEXT("OFF")),Pale,CX-235,CY-25);
        DrawText(FString::Printf(TEXT("Upscaling: %s  [F9]"),*P->UpscalerLabel),Pale,CX-235,CY+20);
        DrawText(FString::Printf(TEXT("Volume %d%%   /   Brightness %d%%"),FMath::RoundToInt(P->Volume*100),FMath::RoundToInt(P->Brightness*100)),Pale,CX-235,CY+52);
        if(auto* PC=GetOwningPlayerController()){
            float MX=0,MY=0;PC->GetMousePosition(MX,MY);bool Click=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
            auto B=[&](const TCHAR* T,float X,float Y,float W){bool Hover=MX>=X&&MX<X+W&&MY>=Y&&MY<Y+28;DrawRect(Hover?FLinearColor(.12,.27,.32):FLinearColor(.035,.09,.11),X,Y,W,28);DrawText(T,Pale,X+7,Y+5);return Click&&Hover;};
            if(B(TEXT("VOL -"),CX-235,CY+82,83))P->AdjustVolume(-.1);
            if(B(TEXT("VOL +"),CX-145,CY+82,83))P->AdjustVolume(.1);
            if(B(TEXT("LIGHT -"),CX-55,CY+82,90))P->AdjustBrightness(-.1);
            if(B(TEXT("LIGHT +"),CX+43,CY+82,90))P->AdjustBrightness(.1);
            if(B(TEXT("TITLE"),CX+145,CY+82,90))P->ReturnTitle();
        }
        DrawText(GetNetMode()==NM_Standalone?TEXT("Solo shift paused."):TEXT("Co-op simulation continues."),Orange,CX-235,CY+125);
        return;
    }
    if(P->Down)DrawText(FString::Printf(TEXT("SIGNAL LOST  /  REVIVE %d%%"),FMath::RoundToInt(P->Revive*100)),Orange,CX-130,CY+40);
    int I=P->Tuning>=0?P->Tuning:S->Nearby(P);
    if(S->Relays.IsValidIndex(I)&&!P->Down){
        auto& R=S->Relays[I];
        DrawText(TEXT("HOLD E  /  A D TUNE CARRIER"),Pale,CX-145,CY+65);
        const float X=CX-180,Y=CY+90;
        DrawRect(FLinearColor(.01,.025,.03,.95),X,Y,360,30);
        DrawRect(Orange,X+9*(R.Target-1),Y,27,30);
        DrawRect(Pale,X+9*R.Dial,Y,3,30);
        DrawRect(Pale,X,Y+36,360*R.Progress,5);
    }
    if(S->Result)DrawText(S->Result>0?TEXT("EXTRACTION SUCCESSFUL"):TEXT("SHIFT FAILED"),Orange,CX-150,CY-80,nullptr,2);
    if(P->ShowMap){
        const float Size=FMath::Min(Canvas->SizeY*.60f,Canvas->SizeX*.42f)/17;
        const float X=Canvas->SizeX-17*Size-35,Y=60;
        DrawRect(FLinearColor(0,0,0,.85),X-8,Y-8,17*Size+16,17*Size+16);
        for(int Row=0;Row<17;++Row)for(int Col=0;Col<17;++Col)DrawRect(Deck::Open(FIntPoint(Col,Row))?FLinearColor(.08,.15,.17):FLinearColor(.27,.3,.31),X+Col*Size,Y+Row*Size,Size-1,Size-1);
        auto Dot=[&](FVector W,FLinearColor C){DrawRect(C,X+(W.X/Deck::Cell+.35)*Size,Y+(W.Y/Deck::Cell+.35)*Size,Size*.3,Size*.3);};
        Dot(Deck::Start(),Orange);for(auto& R:S->Relays)Dot(R.Position,R.Done?FLinearColor::Green:Orange);
        for(auto* Q:Crew(GetWorld())){Dot(Q->GetActorLocation(),Q==P?FLinearColor::White:Pale);if(Q->PingUntil>S->Time)Dot(Q->PingLocation,FLinearColor::Yellow);}
    }
}

namespace {
float Ease(float A,float B,float X){float T=FMath::Clamp((X-A)/(B-A),0.f,1.f);return T*T*(3-2*T);}
FVector Flat(FVector P){P.Z=0;return P;}
FVector ProjectOff(FVector V,FVector N){return V-N*FVector::DotProduct(V,N);}
}
bool ADeckState::MoveOnSurface(float Delta,ADeckCharacter* Target,float Closest,const FVector& Nearest){
    auto& S=Surface;
    if(S.Mode==EWeaverSurface::Wall){
        S.Elapsed+=Delta;
        const float Approach=FMath::Max(.36f,float(FVector::Dist2D(S.Start,S.Anchor)/290));
        float T=S.Elapsed-Approach;
        if(T<0){Beast=FMath::Lerp(S.Start,S.Anchor,Ease(0,Approach,S.Elapsed));BeastYaw=S.Wall.Rotation().Yaw;S.Frame=FRotator(0,BeastYaw,0).Quaternion();return true;}
        float Entry=Ease(0,.64,T), Exit=Ease(1.02+S.WallTime,1.73+S.WallTime,T);
        float Angle=(Entry+Exit)*PI*.5f;
        float Across=Ease(.42,1.05,T)*(1-Ease(1.01+S.WallTime,1.65+S.WallTime,T));
        FVector Normal=FVector::UpVector*FMath::Cos(Angle)-S.Wall*FMath::Sin(Angle);
        FVector Sweep=S.Wall*FMath::Cos(Angle)+FVector::UpVector*FMath::Sin(Angle);
        FVector Forward=(Sweep*FMath::Cos(Across*PI*.5)+S.Along*FMath::Sin(Across*PI*.5)).GetSafeNormal();
        S.Frame=FRotationMatrix::MakeFromXZ(Forward,Normal).ToQuat();
        Beast=S.Anchor+S.Along*200*FMath::Clamp(T-1.02f,0.f,S.WallTime)-S.Wall*Exit*66;
        S.Height=FMath::Lerp(73.f,148.f,Ease(.04,1.02,T))+Exit*(224-148);
        if(Exit>=1){S.Mode=EWeaverSurface::Ceiling;BeastYaw=(-S.Wall).Rotation().Yaw;S.Elapsed=0;Repath=0;}
        return true;
    }
    if(S.Mode==EWeaverSurface::Ambush){
        S.Elapsed+=Delta;if(S.Elapsed>=.76){S.Mode=EWeaverSurface::Drop;S.Elapsed=0;}
        return true;
    }
    if(S.Mode==EWeaverSurface::Drop){
        S.Elapsed+=Delta;float F=FMath::Clamp(S.Elapsed/.52f,0.f,1.f);
        Beast=FMath::Lerp(S.Start,S.Landing,Ease(0,1,F));S.Height=FMath::Lerp(224.f,73.f,F*F);
        S.Frame=FRotator(0,BeastYaw,0).Quaternion()*FQuat(FVector::ForwardVector,PI*(1-Ease(.02,.86,F)));
        if(F>=1){S.Mode=EWeaverSurface::Floor;S.Elapsed=0;Cooldown=2.65;ClimbDelay=7.5;Route.Reset();Repath=0;
            bool Hit=false;for(auto* P:Crew(GetWorld()))if(!P->Down&&P->Shield<=0&&FVector::Dist2D(P->GetActorLocation(),Beast)<109&&Deck::Sight(Beast,P->GetActorLocation()))Hit=true;
            if(!Hit)Rest=.88;return Rest>0;
        }return true;
    }
    if(S.Mode==EWeaverSurface::Ceiling){
        S.Elapsed+=Delta;
        if(Target&&Closest<445&&Deck::Sight(Beast,Heard,32)){
            S.Start=Beast;S.Landing=Flat(Heard);if(Closest>1)BeastYaw=(S.Landing-Beast).Rotation().Yaw;
            S.Frame=FRotationMatrix::MakeFromXZ(FRotator(0,BeastYaw,0).Vector(),-FVector::UpVector).ToQuat();
            S.Mode=EWeaverSurface::Ambush;S.Elapsed=0;return true;
        }return false;
    }
    ClimbDelay=FMath::Max(0.f,ClimbDelay-Delta);
    if(ClimbDelay>0||Windup>0||Rush>0||Cooldown>0||Closest<=720||(Closest>1600&&FVector::Dist2D(Beast,Nearest)>1050))return false;
    const FIntPoint Cell=Deck::Grid(Beast);const FVector Goal=Memory>0?Heard:Nearest;
    const FVector Toward=(Goal-Beast).GetSafeNormal2D();
    const auto Supported=[](FVector P,FVector D){return Deck::Free(P,42)&&!Deck::Open(Deck::Grid(P+D*108));};
    double Best=-1e20;
    for(auto D:Deck::Directions){
        if(Deck::Open(Cell+D))continue;
        FVector Face(D.X,D.Y,0),Tangent(-Face.Y,Face.X,0);
        if(FVector::DotProduct(Tangent,Toward)<0)Tangent=-Tangent;
        FVector Anchor=Deck::At(Cell)+Face*(180-98);
        Anchor+=Tangent*FMath::Clamp(FVector::DotProduct(Beast-Anchor,Tangent),-92.,32.);
        if(!Deck::Sight(Beast,Anchor,31)||!Supported(Anchor,Face))continue;
        float Available=0;
        for(int I=1;I<=16;++I){FVector P=Anchor+Tangent*20*I;if(!Supported(P,Face)||!Supported(P+Tangent*48,Face))break;Available+=20;}
        if(Available<40)continue;
        double Score=FVector::DotProduct(Tangent,Toward)*250+Available-.5*FVector::Dist2D(Beast,Anchor);
        if(Score<=Best)continue;Best=Score;S.Wall=Face;S.Along=Tangent;S.Anchor=Anchor;S.WallTime=Available/200;
    }
    if(Best<=-1e19){ClimbDelay=.28;return false;}
    S.Start=Beast;S.Mode=EWeaverSurface::Wall;S.Elapsed=0;S.Frame=FRotator(0,BeastYaw,0).Quaternion();Route.Reset();Repath=0;return true;
}
void ADeckState::SpatialCue(const TCHAR* Name,FVector Position,float Volume,float Pitch){
    const FString Path=FString::Printf(TEXT("/Game/DeadAirImported/Audio/%s.%s"),Name,Name);
    auto* PC=GetWorld()->GetFirstPlayerController();auto* Local=PC?Cast<ADeckCharacter>(PC->GetPawn()):nullptr;
    if(auto* Sound=LoadObject<USoundBase>(nullptr,*Path))UGameplayStatics::PlaySoundAtLocation(this,Sound,Position,Volume*(Local?Local->Volume:1.f),Pitch,0,SpatialAudio.Get());
}
void ADeckState::AnimateWeaver(float Delta,const FVector& Root,const FQuat& Orientation,bool Reset){
    if(Legs.Num()!=48)return;
    const FVector Up=Orientation.RotateVector(FVector::UpVector);
    const FVector Velocity=Reset?FVector::ZeroVector:(Root-PriorRoot)/FMath::Max(.001f,Delta);
    PriorRoot=Root;RigReady=true;
    const float Speed=Velocity.Size();
    const float StepTime=FMath::Clamp(37.f/FMath::Max(50.f,Speed),.046f,.152f);
    if(!Pinned)Phase=FMath::Fmod(Phase+PI*Delta/(StepTime*1.07f),2*PI);
    const int Turn=Phase>=PI?1:0;
    const bool Drop=Surface.Mode==EWeaverSurface::Drop;
    const bool Warn=Surface.Mode==EWeaverSurface::Ambush||Windup>0;
    const float Tuck=Drop?FMath::Sin(PI*FMath::Clamp(Surface.Elapsed/.52f,0.f,1.f)):0;
    const float Wind=Windup>0?1-Windup/.83f:Surface.Mode==EWeaverSurface::Ambush?FMath::Clamp(Surface.Elapsed/.76f,0.f,1.f):0;
    const FVector Center=Root+Up*(55-12.6*Wind+(Surface.OnFloor()?0:9.5));
    const FVector Sockets[]={{30.2,22.3,-2.5},{16.2,28.7,-4.1},{.8,30,-4},{-14,25.8,-2.5}};
    const FVector Spread[]={{252,104,0},{129,213,0},{-65,222,0},{-218,131,0}};
    const float Length[]={14.7,70.4,14.9,61.4,57.5,23.7};
    const float Width[]={18.4,16,14.6,13.4,9.4,5.6};
    const float Flex[]={.85,.23,-.37,-.86};
    const float Scales[]={1.105,1,.975,1.06};
    FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaverFoot),true,Monster.Get());
    for(auto* P:Crew(GetWorld()))Params.AddIgnoredActor(P);
    const auto Cast=[&](FVector A,FVector B,FHitResult& Hit){return GetWorld()->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility,Params);};
    const auto FindFoot=[&](FVector Reach,FVector& Point,FVector& Normal){
        FHitResult Hit;
        if(Cast(Center,Center+Reach,Hit)){Point=Hit.ImpactPoint+Hit.ImpactNormal*1.9;Normal=Hit.ImpactNormal;return true;}
        for(float F:{1.f,.84f,.65f,.43f,.23f,0.f}){FVector Probe=Center+Reach*F;
            if(Cast(Probe,Probe-Up*172,Hit)){Point=Hit.ImpactPoint+Hit.ImpactNormal*1.9;Normal=Hit.ImpactNormal;return true;}}
        Point=Center+Reach*.74-Up*39;Normal=Up;return false;
    };
    for(int I=0;I<8;++I){
        int K=I%4;float Side=I<4?-1:1;auto& Leg=Feet[I];const float Scale=Scales[K];
        FVector Socket=Sockets[K],Fan=Spread[K];Socket.Y*=Side;Fan.Y*=Side;
        const FVector Hip=Center+Orientation.RotateVector(Socket);
        const FVector Reach=Orientation.RotateVector(Fan);
        const FVector Out=Reach.GetSafeNormal();
        const FVector Expected=Center+Reach;
        bool Landed=false;
        if(Drop){Leg.Foot=Expected-Reach*(.16+.4*Tuck)-Up*(42-31*Tuck);Leg.Normal=Up;Leg.Ready=false;Leg.Planted=false;}
        else if(Reset||!Leg.Ready){Leg.Planted=FindFoot(Reach,Leg.Foot,Leg.Normal);Leg.Goal=Leg.Foot;Leg.NextNormal=Leg.Normal;Leg.Rest=Expected;Leg.Progress=1;Leg.Ready=true;}
        else {
            float Error=FVector::Dist(Expected,Leg.Rest);
            FHitResult Block;
            const bool Blocked=Leg.Planted&&Error>7&&Speed>1&&Cast(Center,Leg.Foot,Block)&&FVector::Dist(Block.ImpactPoint,Leg.Foot)>6;
            if(Leg.Progress>=1&&(!Leg.Planted||Blocked||FVector::Dist(Hip,Leg.Foot)>242*Scale||(Turn==(K+(Side<0?1:0))%2&&Error>17))){
                const FVector Lead=(Velocity*StepTime*.95).GetClampedToMaxSize(28);
                FVector Goal,N;bool Hit=FindFoot(Reach+Lead,Goal,N);Leg.Rest=Expected+Lead*.44;
                if(FVector::DistSquared(Goal,Leg.Foot)>64){Leg.Start=Leg.Foot;Leg.OldNormal=Leg.Normal;Leg.Goal=Goal;Leg.NextNormal=N;Leg.Progress=0;Leg.Planted=Hit;}
                else{Leg.Foot=Goal;Leg.Normal=N;Leg.Planted=Hit;}
            }
            if(Leg.Progress<1){
                Leg.Progress=FMath::Min(1.f,Leg.Progress+Delta/StepTime);float F=Ease(0,1,Leg.Progress);
                Leg.Normal=FMath::Lerp(Leg.OldNormal,Leg.NextNormal,F).GetSafeNormal();
                if(Leg.Normal.IsNearlyZero())Leg.Normal=Up;
                float Lift=FMath::Sin(PI*Leg.Progress)*FMath::Clamp(FVector::Dist(Leg.Start,Leg.Goal)*.37,8.5,23.5);
                Leg.Foot=FMath::Lerp(Leg.Start,Leg.Goal,F)+Leg.Normal*Lift;
                if(Leg.Progress>=1){Leg.Foot=Leg.Goal;Leg.Normal=Leg.NextNormal;Landed=Leg.Planted;}
            }
        }
        FHitResult Hit;
        if(Cast(Center,Leg.Foot,Hit)&&FVector::Dist(Hit.ImpactPoint,Leg.Foot)>3){Leg.Foot=Hit.ImpactPoint+Hit.ImpactNormal*1.9;Leg.Normal=Hit.ImpactNormal;if(Leg.Progress>=1)Leg.Goal=Leg.Foot;}
        FVector J[7];J[0]=Hip;J[6]=Leg.Foot;
        FVector Axis=(J[6]-Hip).GetSafeNormal();
        J[1]=Hip+(Out*.62+Axis*.38+Up*.15).GetSafeNormal()*Length[0]*Scale;
        J[5]=J[6]+(Leg.Normal*.73-Axis*.64).GetSafeNormal()*Length[5]*Scale;
        FVector Chord=J[5]-J[1];float Dist=FMath::Max(.001f,float(Chord.Size()));FVector Line=Chord/Dist;
        FVector Pole=ProjectOff(Up+Leg.Normal*.2+FVector::CrossProduct(Out,Up)*Side*(K<2?.32:-.32),Line).GetSafeNormal();
        if(Pole.IsNearlyZero())Pole=ProjectOff(Out,Line).GetSafeNormal();
        if(!Reset&&!Leg.Pole.IsNearlyZero()){FVector Prior=ProjectOff(Leg.Pole,Line).GetSafeNormal();if(!Prior.IsNearlyZero())Pole=FMath::Lerp(Prior,Pole,FMath::Clamp(Delta*25,.28f,1.f)).GetSafeNormal();}
        Leg.Pole=Pole;
        float Low=0,High=2.12;FVector2D Seg[4],Span;
        for(int It=0;It<9;++It){float Bend=(Low+High)*.5;Span=FVector2D::ZeroVector;
            for(int M=0;M<4;++M){Seg[M]=FVector2D(FMath::Cos(Flex[M]*Bend),FMath::Sin(Flex[M]*Bend))*Length[M+1]*Scale;Span+=Seg[M];}
            if(Span.Size()>Dist)Low=Bend;else High=Bend;
        }
        const float Angle=-FMath::Atan2(Span.Y,Span.X), Stretch=Dist/FMath::Max(.001,double(Span.Size()));
        for(int M=0;M<3;++M){FVector2D V=Seg[M].GetRotated(FMath::RadiansToDegrees(Angle))*Stretch;J[M+2]=J[M+1]+Line*V.X+Pole*V.Y;}
        for(int M=1;M<7;++M){
            FVector P=J[M];float Margin=Width[M-1]*.45f;
            if(M<6&&Cast(Center,P+(P-Center).GetSafeNormal()*Margin,Hit))P=Hit.ImpactPoint+Hit.ImpactNormal*Margin;
            P=J[M-1]+(P-J[M-1]).GetClampedToMaxSize(Length[M-1]*Scale*1.16);
            if(Cast(J[M-1],P,Hit))P=Hit.ImpactPoint+(J[M-1]-Hit.ImpactPoint).GetSafeNormal()*Margin;
            J[M]=P;
            BeamBetween(Legs[I*6+M-1],Orientation.UnrotateVector(J[M-1]-Root),Orientation.UnrotateVector(J[M]-Root),Width[M-1]*Scale);
        }
        if(FVector::DistSquared(J[6],Leg.Foot)>25){Leg.Foot=J[6];Leg.Planted=false;Landed=false;}
        if(Landed&&!Pinned&&!Warn&&!Drop&&!Result&&Speed>1){
            const FString Name=FString::Printf(TEXT("claw_%d"),I);
            const float Pitch=Leg.Normal.Z>.65?.88:Leg.Normal.Z<-.65?1.26:1.08;
            SpatialCue(*Name,Leg.Foot,.30f,Pitch*(Rush>0?1.14f:1.f));
        }
    }
}

void ADeckHUD::DrawFrontEnd(ADeckCharacter* P,ADeckState* S){
    auto* PC=GetOwningPlayerController();if(!PC)return;
    const int Screen=S->Result?3:S->FrontEnd;
    if(LastScreen!=Screen){
        LastScreen=Screen;EditingAddress=false;PC->bShowMouseCursor=true;
        FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);PC->SetInputMode(Mode);
        if(GConfig)GConfig->GetString(TEXT("DeadAir.Settings"),TEXT("Address"),Address,GGameUserSettingsIni);
    }
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float Scale=FMath::Min(W/1280.f,H/720.f);
    const float X=W*.5-280*Scale,Top=H*.5-312*Scale;
    const FLinearColor Pale(.65,.9,.93),Orange(1,.46,.12);
    DrawRect(FLinearColor(.008,.018,.023,.94),0,0,W,H);
    DrawText(TEXT("D E A D   A I R"),Pale,X,Top,nullptr,3*Scale);
    DrawText(TEXT("STATION 06   /   NORTH ATLANTIC"),Orange,X,Top+56*Scale,nullptr,1.2*Scale);
    float MX=0,MY=0;PC->GetMousePosition(MX,MY);
    const bool Click=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    const auto Button=[&](const FString& Name,float Y,bool Enabled=true){
        float BX=X,BY=Top+Y*Scale,BW=560*Scale,BH=35*Scale;
        bool Hover=MX>=BX&&MX<=BX+BW&&MY>=BY&&MY<=BY+BH;
        DrawRect(Hover&&Enabled?FLinearColor(.10,.23,.27):FLinearColor(.025,.065,.08),BX,BY,BW,BH);
        DrawText(Name,Enabled?Pale:FLinearColor(.3,.4,.42),BX+12*Scale,BY+7*Scale,nullptr,1.05*Scale);
        return Enabled&&Hover&&Click;
    };
    const auto Travel=[&](int Mode){
        const FString Opt=Deck::RoundOptions(S->Weaver,S->Difficulty,Mode==2,Mode==2);
        if(GConfig){GConfig->SetBool(TEXT("DeadAir.Settings"),TEXT("Weaver"),S->Weaver,GGameUserSettingsIni);GConfig->SetInt(TEXT("DeadAir.Settings"),TEXT("Difficulty"),S->Difficulty,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
        UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,Opt);
    };
    if(Screen==3){
        DrawText(S->Result>0?TEXT("EXTRACTION SUCCESSFUL"):TEXT("SIGNAL LOST"),Orange,X,Top+130*Scale,nullptr,2*Scale);
        if(Button(TEXT("NEW SHIFT"),210,S->HasAuthority())){
            StartRound(this,S->Weaver,S->Difficulty);
            return;
        }
        if(Button(TEXT("RETURN TO TITLE"),260))UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,TEXT("Title=1"));
        return;
    }
    bool CanChoose=S->HasAuthority();
    const TCHAR* Levels[]={TEXT("EASY"),TEXT("MEDIUM"),TEXT("HARD"),TEXT("NIGHTMARE")};
    if(Button(FString::Printf(TEXT("MONSTER  /  %s"),S->Weaver?TEXT("WEAVER"):TEXT("LISTENER")),100,CanChoose))S->Weaver=!S->Weaver;
    if(Button(FString::Printf(TEXT("DIFFICULTY  /  %s"),Levels[FMath::Clamp(S->Difficulty,0,3)]),140,CanChoose))S->Difficulty=(S->Difficulty+1)%4;
    if(Screen==1){
        if(Button(TEXT("SOLO SHIFT"),190)){Travel(0);return;}
        if(Button(TEXT("HOST CO-OP"),230)){Travel(2);return;}
        if(Button(FString::Printf(TEXT("HOST ADDRESS  /  %s%s"),*Address,EditingAddress?TEXT("_"):TEXT("")),270))EditingAddress=!EditingAddress;
        if(EditingAddress){
            const FString Keys=TEXT("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ");
            for(TCHAR Ch:Keys){FKey Key(FName(*FString::Chr(Ch)));if(Ch>='0'&&Ch<='9'){static const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};Key=Digits[Ch-'0'];}
                if(PC->WasInputKeyJustPressed(Key)&&Address.Len()<100)Address.AppendChar(FChar::ToLower(Ch));}
            if(PC->WasInputKeyJustPressed(EKeys::Period)&&Address.Len()<100)Address.AppendChar('.');
            if(PC->WasInputKeyJustPressed(EKeys::Hyphen)&&Address.Len()<100)Address.AppendChar('-');
            if(PC->WasInputKeyJustPressed(EKeys::Semicolon)&&Address.Len()<100)Address.AppendChar(':');
            if(PC->WasInputKeyJustPressed(EKeys::BackSpace)&&Address.Len())Address.LeftChopInline(1);
            if(PC->WasInputKeyJustPressed(EKeys::Enter))EditingAddress=false;
        }
        if(Button(TEXT("JOIN CREW"),310,!Address.IsEmpty())){
            FString Destination=Address;if(!Destination.Contains(TEXT(":")))Destination+=TEXT(":27606");
            if(GConfig){GConfig->SetString(TEXT("DeadAir.Settings"),TEXT("Address"),*Address,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
            PC->ClientTravel(Destination,TRAVEL_Absolute);return;
        }
    }else{
        DrawText(FString::Printf(TEXT("CREW  /  %d OF 4 CONNECTED"),S->PlayerArray.Num()),Orange,X,Top+190*Scale,nullptr,1.3*Scale);
        if(Button(TEXT("START SHIFT"),240,CanChoose)){
            StartRound(this,S->Weaver,S->Difficulty);return;
        }
        if(Button(TEXT("LEAVE LOBBY"),280)){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,TEXT("Title=1"));return;}
    }
    if(Button(FString::Printf(TEXT("UPSCALING  /  %s"),*P->UpscalerLabel),365))P->CycleUpscaler();
    if(Button(FString::Printf(TEXT("REDUCED FX  /  %s"),P->ReducedFX?TEXT("ON"):TEXT("OFF")),405))P->ToggleReduced();
    DrawText(FString::Printf(TEXT("MOUSE %d%%  /  F5 lower, F6 raise, F7 reset"),FMath::RoundToInt(P->Sensitivity*100)),Pale,X,Top+452*Scale,nullptr,Scale);
    DrawText(TEXT("WASD MOVE   /   RMB FOCUS   /   E + A/D TUNE   /   TAB MAP"),Pale,X,Top+485*Scale,nullptr,Scale);
    if(Screen==1&&Button(TEXT("QUIT"),530))PC->ConsoleCommand(TEXT("quit"));
}
