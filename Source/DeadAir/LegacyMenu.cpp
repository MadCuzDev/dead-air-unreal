#include "DeckGame.h"
#include "DeckRules.h"
#include "DeckGameInstance.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/CompositeFont.h"
#include "Engine/Font.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/Paths.h"
#include "Misc/ConfigCacheIni.h"
#include "InputCoreTypes.h"

namespace {
const FLinearColor White=FLinearColor(FColor::FromHex(TEXT("ECE9D9")));
const FLinearColor Dim=FLinearColor(FColor::FromHex(TEXT("A3B6B5")));
const FLinearColor Orange=FLinearColor(FColor::FromHex(TEXT("FF753D")));
const FLinearColor Mint=FLinearColor(FColor::FromHex(TEXT("72FADA")));
const FLinearColor Black=FLinearColor(FColor::FromHex(TEXT("080F13")));
FLinearColor Color(const TCHAR* Hex){return FLinearColor(FColor::FromHex(Hex));}
const TCHAR* Levels[]={TEXT("EASY"),TEXT("MEDIUM"),TEXT("HARD"),TEXT("NIGHTMARE")};
const TCHAR* FontFiles[]={TEXT("DMMono_400Regular.ttf"),TEXT("BarlowCondensed_700Bold.ttf"),TEXT("BebasNeue_400Regular.ttf")};
enum Font { Mono,Bold,Title };
// Canvas text is quietly dropped unless the font info carries a real UFont:
// FCanvasSimpleTextItem keeps Cast<const UFont>(FontObject) and FCanvasTextItemBase::Draw
// returns before drawing when that pointer is null. The deprecated file-path FSlateFontInfo
// leaves FontObject empty, so the menu measured and laid out every string correctly and then
// rendered none of them. The engine's own answer is a UFontAsset, but UTrueTypeFontFactory
// opens a Slate window and asserts in a commandlet, which is how this project imports assets.
// So wrap each legacy typeface in a runtime-cached UFont that points at the typeface file,
// the same way the meshes and textures are read straight out of Content/LegacyRaw.
UFont* LegacyFont(Font Face){
    static TObjectPtr<UFont> Fonts[3]={nullptr,nullptr,nullptr};
    TObjectPtr<UFont>& Cached=Fonts[Face];
    if(Cached)return Cached;
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("LegacyRaw/fonts")/FontFiles[Face]);
    if(!FPaths::FileExists(Path))return nullptr;
    Cached=NewObject<UFont>(GetTransientPackage());
    Cached->AddToRoot();
    Cached->FontCacheType=EFontCacheType::Runtime;
    Cached->RuntimeFontSource=ERuntimeFontSource::Asset;
    Cached->GetMutableInternalCompositeFont()=FCompositeFont(FName(*FPaths::GetBaseFilename(Path)),Path,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    return Cached;
}
FString CleanName(FString Input){
    FString Result;for(TCHAR Ch:Input.ToUpper().Left(12))if((Ch>='A'&&Ch<='Z')||(Ch>='0'&&Ch<='9')||Ch=='_'||Ch=='-'||Ch==' ')Result.AppendChar(Ch);
    Result.TrimStartAndEndInline();return Result.IsEmpty()?TEXT("DIVER"):Result;
}
FString NameOption(const FString& Nick){return FString(TEXT("?Name="))+CleanName(Nick).Replace(TEXT(" "),TEXT("_"));}
bool SafeAddress(const FString& Address){
    if(Address.IsEmpty())return false;
    for(TCHAR Ch:Address)if(!FChar::IsAlnum(Ch)&&Ch!='.'&&Ch!='-'&&Ch!=':')return false;
    return true;
}
}
void ADeckHUD::SetPage(EPage Next){
    Page=Next;EditField=0;DraggingSlider=false;SelectAll=false;
    if(Next!=EPage::Connecting)MenuNotice.Empty();
}
void ADeckHUD::SaveMenu(ADeckState* S){
    if(!GConfig)return;
    GConfig->SetString(TEXT("DeadAir.Settings"),TEXT("Address"),*Address,GGameUserSettingsIni);
    GConfig->SetString(TEXT("DeadAir.Settings"),TEXT("Nick"),*Nick,GGameUserSettingsIni);
    if(S&&S->HasAuthority()){
        GConfig->SetBool(TEXT("DeadAir.Settings"),TEXT("Weaver"),S->Weaver,GGameUserSettingsIni);
        GConfig->SetInt(TEXT("DeadAir.Settings"),TEXT("Difficulty"),S->Difficulty,GGameUserSettingsIni);
    }
    GConfig->Flush(false,GGameUserSettingsIni);
}
void ADeckHUD::MenuEscape(){
    auto* PC=GetOwningPlayerController();auto* P=PC?Cast<ADeckCharacter>(PC->GetPawn()):nullptr;
    auto* S=GetWorld()->GetGameState<ADeckState>();if(!P||!S)return;
    if(Page==EPage::Help&&(S->FrontEnd||P->SettingsOpen)){SetPage(HelpFrom);return;}
    if(S->FrontEnd==1){
        if(Page==EPage::Connecting){P->ReturnTitle();return;}
        if(Page!=EPage::Title){SaveMenu(S);SetPage(EPage::Title);}
        return;
    }
    if(S->FrontEnd==2||S->Result){P->ReturnTitle();return;}
    if(P->SettingsOpen&&Page==EPage::Settings){SetPage(EPage::Pause);return;}
    P->SettingsOpen=!P->SettingsOpen;
    P->WantsSprint=P->WantsFocus=P->Using=false;P->DialAxis=0;
    if(P->SettingsOpen){P->GetCharacterMovement()->StopMovementImmediately();SetPage(EPage::Pause);}
}
void ADeckHUD::EditText(APlayerController* PC,FString& Value,int32 Limit,bool IsName){
    bool Ctrl=PC->IsInputKeyDown(EKeys::LeftControl)||PC->IsInputKeyDown(EKeys::RightControl);
    bool Shift=PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);
    const auto Append=[&](const FString& Str){
        if(SelectAll){Value.Empty();SelectAll=false;}
        for(TCHAR Ch:Str){if(Value.Len()>=Limit)break;
            if(FChar::IsAlnum(Ch)||Ch=='-'||(IsName&&(Ch=='_'||Ch==' '))||(!IsName&&(Ch=='.'||Ch==':')))Value.AppendChar(Ch);}
    };
    if(Ctrl&&PC->WasInputKeyJustPressed(EKeys::A))SelectAll=true;
    if(Ctrl&&PC->WasInputKeyJustPressed(EKeys::V)){FString Text;FPlatformApplicationMisc::ClipboardPaste(Text);Append(Text);}
    if(!Ctrl){
        for(TCHAR Ch: FString(TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ")))if(PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(Ch)))))Append(FString::Chr(Shift?Ch:FChar::ToLower(Ch)));
        const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int I=0;I<10;++I)if(PC->WasInputKeyJustPressed(Digits[I]))Append(FString::Chr(TCHAR('0'+I)));
        if(PC->WasInputKeyJustPressed(EKeys::Hyphen))Append(Shift?TEXT("_"):TEXT("-"));
        if(PC->WasInputKeyJustPressed(EKeys::SpaceBar))Append(TEXT(" "));
        if(PC->WasInputKeyJustPressed(EKeys::Period))Append(TEXT("."));
        if(PC->WasInputKeyJustPressed(EKeys::Semicolon))Append(TEXT(":"));
    }
    if(PC->WasInputKeyJustPressed(EKeys::BackSpace)||PC->WasInputKeyJustPressed(EKeys::Delete)){
        if(SelectAll){Value.Empty();SelectAll=false;}else if(Value.Len())Value.LeftChopInline(1);
    }
    if(PC->WasInputKeyJustPressed(EKeys::Tab)){EditField=IsName&&Page==EPage::Join?2:1;SelectAll=false;}
    if(PC->WasInputKeyJustPressed(EKeys::Enter)){EditField=0;SelectAll=false;}
}
void ADeckHUD::DrawFrontEnd(ADeckCharacter* P,ADeckState* S){
    auto* PC=GetOwningPlayerController();if(!PC||!Canvas)return;
    int32 Screen=S->Result?3:S->FrontEnd?S->FrontEnd:4;
    if(LastScreen!=Screen){
        LastScreen=Screen;
        SetPage(Screen==1?EPage::Title:Screen==2?EPage::Lobby:Screen==3?EPage::End:EPage::Pause);
        PC->bShowMouseCursor=true;
        FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);
        MouseWasDown=PC->IsInputKeyDown(EKeys::LeftMouseButton);
        if(GConfig){GConfig->GetString(TEXT("DeadAir.Settings"),TEXT("Address"),Address,GGameUserSettingsIni);GConfig->GetString(TEXT("DeadAir.Settings"),TEXT("Nick"),Nick,GGameUserSettingsIni);}
    }
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float Scale=FMath::Min(W/1280.f,H/720.f),OX=(W-1280*Scale)*.5f,OY=(H-720*Scale)*.5f;
    float MX=0,MY=0;PC->GetMousePosition(MX,MY);MX=(MX-OX)/Scale;MY=(MY-OY)/Scale;
    const bool Down=PC->IsInputKeyDown(EKeys::LeftMouseButton);
    const bool Click=(Down&&!MouseWasDown)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    MouseWasDown=Down;
    const float Clock=GetWorld()->GetTimeSeconds();
    const auto Block=[&](float X,float Y,float BW,float BH,FLinearColor C){DrawRect(C,OX+X*Scale,OY+Y*Scale,BW*Scale,BH*Scale);};
    const auto Line=[&](float X,float Y,float X2,float Y2,FLinearColor C,float Width=1){DrawLine(OX+X*Scale,OY+Y*Scale,OX+X2*Scale,OY+Y2*Scale,C,Width*Scale);};
    const auto Txt=[&](float X,float Y,const FString& Text,float Px=16,FLinearColor C=White,Font Face=Mono,float Align=0){
        // Slate sizes use point units; the original Godot sizes are pixels.
        UFont* Type=LegacyFont(Face);
        if(!Type){DrawText(Text,C,OX+X*Scale,OY+(Y-Px)*Scale,nullptr,Px*Scale/16.f);return;}
        FSlateFontInfo Info(Type,FMath::Max(1.f,Px*Scale*.75f));
        float Width=0,Baseline=Px*.88f*Scale;
        if(FSlateApplication::IsInitialized()){
            auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            const FVector2D Extent=Measure->Measure(Text,Info);
            Width=Extent.X;
            Baseline=FMath::Clamp(float(Measure->GetMaxCharacterHeight(Info,1.f)+Measure->GetBaseline(Info,1.f)),Px*.65f*Scale,Px*1.2f*Scale);
        }
        FCanvasTextItem Item(FVector2D(OX+X*Scale-Width*Align,OY+Y*Scale-Baseline),FText::FromString(Text),Info,C);
        Canvas->DrawItem(Item);
    };
    const auto Hover=[&](float X,float Y,float BW,float BH){return MX>=X&&MX<X+BW&&MY>=Y&&MY<Y+BH;};
    const auto Button=[&](float Y,const FString& Label,bool Primary=false,float X=90,float BW=382){
        bool Hot=Hover(X,Y,BW,48);
        FLinearColor Fill=Primary?(Hot?White:Orange):(Hot?Color(TEXT("273538")):Color(TEXT("111D20EF")));
        FLinearColor FG=Primary?Black:Hot?Orange:White;
        Block(X,Y,BW,48,Fill);if(Hot&&!Primary)Block(X,Y,3,48,Orange);
        Txt(X+19,Y+32,Label,23,FG,Bold);
        if(BW>300){float A=X+BW-26;Line(A-6,Y+17,A+1,Y+24,FG,2);Line(A+1,Y+24,A-6,Y+31,FG,2);}
        if(Click&&Hot){P->PlayMenuClick();return true;}return false;
    };
    const auto Help=[&](){if(Button(62,TEXT("HELP"),false,1090,100)){HelpFrom=Page;SetPage(EPage::Help);return true;}return false;};
    const auto PickMonster=[&](float Y,float X=90,float BW=382){
        if(Button(Y,FString(TEXT("MONSTER     /     "))+(S->Weaver?TEXT("WEAVER"):TEXT("LISTENER")),false,X,BW)&&S->HasAuthority()){S->Weaver=!S->Weaver;SaveMenu(S);}
    };
    const auto PickDifficulty=[&](float Y,float X=90,float BW=382){
        if(Button(Y,FString(TEXT("DIFFICULTY  /     "))+Levels[FMath::Clamp(S->Difficulty,0,3)],false,X,BW)&&S->HasAuthority()){S->Difficulty=(S->Difficulty+1)%4;SaveMenu(S);}
    };
    const auto Start=[&](bool Host){Nick=CleanName(Nick);SaveMenu(S);UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,Deck::RoundOptions(S->Weaver,S->Difficulty,Host,Host)+NameOption(Nick));};
    const auto NewShift=[&](){const bool Online=GetNetMode()!=NM_Standalone;const FString Options=Deck::RoundOptions(S->Weaver,S->Difficulty,Online)+NameOption(Nick);if(Online)GetWorld()->ServerTravel(FString(TEXT("/Game/Maps/Station06?"))+Options,true);else UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Maps/Station06")),true,Options);};
    const auto Field=[&](int32 Id,float Y,FString& Value,int32 Limit,bool IsName){
        bool Hot=Hover(90,Y,382,46);
        if(Click&&Hot){EditField=Id;SelectAll=false;}
        if(EditField==Id)EditText(PC,Value,Limit,IsName);
        Block(90,Y,382,46,Color(TEXT("182529")));Block(90,Y,2,46,Orange);
        if(EditField==Id&&SelectAll)Block(100,Y+8,362,30,Color(TEXT("375054")));
        FString Visible=Value.Right(29);
        if(EditField==Id&&FMath::Fmod(Clock,1.f)<.5f)Visible+=TEXT("_");
        Txt(102,Y+31,Visible,19,White);
    };
    if(auto* GI=GetWorld()->GetGameInstance<UDeckGameInstance>();GI&&!GI->ConnectionNotice.IsEmpty()&&Screen==1){
        if(Page==EPage::Connecting)SetPage(EPage::Join);
        MenuNotice=GI->ConnectionNotice;GI->ConnectionNotice.Empty();
    }
    // Legacy screen.gdshader darkens the left side behind the title, but
    // leaves the creature and live corridor visible on the right.
    if(S->FrontEnd){
        for(int I=0;I<96;++I){
            const float U=(I+.5f)/96.f;
            const float V=FMath::Clamp((U-.14f)/.47f,0.f,1.f);
            FLinearColor Shade(.012f,.021f,.023f,(1.f-V*V*(3.f-2.f*V))*.95f);
            if(Shade.A>.001f)DrawRect(Shade,W*I/96.f,0,W/96.f+1,H);
        }
    }
    if(Page==EPage::Pause||Page==EPage::Settings||Page==EPage::End||Page==EPage::Guide||Page==EPage::Help)DrawRect(Color(TEXT("071114D9")),0,0,W,H);
    for(int I=0;I<23;++I){float A=1.7f+FMath::Pow(FMath::Abs(FMath::Sin(I*.58f)),4.f)*14.f*(.74f+FMath::Sin(Clock*4-I)*.26f);Block(92+I*3,86-A,2,2*A,Orange);}
    Txt(177,91,TEXT("NORTH ATLANTIC   /   STATION 06"),14,Dim);
    switch(Page){
    case EPage::Title:
        Txt(86,238,TEXT("DEAD AIR"),165,White,Title);
        Txt(93,263,TEXT("S U R V I V A L    /    1 – 4   P L A Y E R S"),13,Orange);
        Block(651,581,533,79,Color(TEXT("050D11DA")));Block(651,581,3,79,Orange);
        Txt(672,611,S->Weaver?TEXT("THE WEAVER"):TEXT("THE LISTENER"),25,White,Bold);
        Txt(1163,608,S->Weaver?TEXT("02 / 02"):TEXT("01 / 02"),14,Orange,Mono,1);
        Txt(672,641,S->Weaver?TEXT("Climbs walls. Watch the ceiling for a drop."):TEXT("Tracks sound. Sprinting gives you away."),15,Dim);
        PickDifficulty(288);PickMonster(345);
        if(Button(410,TEXT("SOLO SHIFT"),true)){Start(false);return;}
        if(Button(467,TEXT("HOST CO-OP"))){SetPage(EPage::Host);return;}
        if(Button(524,TEXT("JOIN CREW"))){SetPage(EPage::Join);return;}
        if(Button(581,TEXT("FIELD MANUAL"),false,90,180)){SetPage(EPage::Guide);return;}
        if(Button(581,TEXT("SETTINGS"),false,280,180)){SetPage(EPage::Options);return;}
        if(Button(581,TEXT("QUIT"),false,470,180)){PC->ConsoleCommand(TEXT("quit"));return;}
        if(Help())return;break;
    case EPage::Host:case EPage::Join:{
        const bool Host=Page==EPage::Host;
        Txt(88,223,Host?TEXT("HOST CO-OP"):TEXT("JOIN CREW"),84,White,Title);
        Txt(90,285,TEXT("CALL SIGN"),15,Orange);Field(1,300,Nick,12,true);
        if(!Host){Txt(90,380,TEXT("HOST IP OR HOSTNAME"),15,Orange);Field(2,395,Address,90,false);}
        else {Txt(90,395,TEXT("Share your LAN or VPN address with your crew."),15);Txt(90,421,TEXT("The station listens on UDP 27606."),15,Dim);}
        if(Button(480,Host?TEXT("OPEN LOBBY"):TEXT("CONNECT"),true)){
            Nick=CleanName(Nick);SaveMenu(S);
            if(Host){Start(true);return;}
            Address.TrimStartAndEndInline();
            if(!SafeAddress(Address)){MenuNotice=TEXT("Check the host address.");break;}
            FString Destination=Address;if(!Destination.Contains(TEXT(":")))Destination+=TEXT(":27606");
            ConnectStarted=FPlatformTime::Seconds();SetPage(EPage::Connecting);PC->ClientTravel(Destination+NameOption(Nick),TRAVEL_Absolute);return;
        }
        if(Button(538,TEXT("BACK"))){SaveMenu(S);SetPage(EPage::Title);return;}break;}
    case EPage::Connecting:
        Txt(89,230,TEXT("DIALING..."),82,White,Title);Txt(90,308,Address.Left(36),18,Orange);
        if(Button(500,TEXT("CANCEL"))){P->ReturnTitle();return;}
        if(FPlatformTime::Seconds()-ConnectStarted>15){if(auto* GI=GetWorld()->GetGameInstance<UDeckGameInstance>())GI->ConnectionNotice=TEXT("No reply. Check the IP and UDP port 27606.");P->ReturnTitle();return;}break;
    case EPage::Lobby:{
        Txt(88,204,TEXT("CREW LOBBY"),82,White,Title);
        Txt(90,245,FString::Printf(TEXT("OPERATORS   %d / 4"),S->PlayerArray.Num()),16,Orange);
        const TCHAR* CrewColors[]={TEXT("79F8E4"),TEXT("FFB455"),TEXT("91C4FF"),TEXT("E7A3FF")};
        int N=0;for(const auto& PS:S->PlayerArray)if(PS){Txt(90,286+N*35,FString::Printf(TEXT("%02d   %s%s"),N+1,*PS->GetPlayerName(),N==0?TEXT("    / HOST"):TEXT("")),20,Color(CrewColors[N%4]));++N;}
        if(S->HasAuthority()){
            PickDifficulty(292,700,380);PickMonster(349,700,380);
            FString Addresses;
            if(auto* Socket=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)){
                TArray<TSharedPtr<FInternetAddr>> Adapters;Socket->GetLocalAdapterAddresses(Adapters);
                for(const auto& Adapter:Adapters)if(Adapter.IsValid()){
                    const FString IP=Adapter->ToString(false);
                    if(IP.Contains(TEXT("."))&&!IP.StartsWith(TEXT("127."))&&IP!=TEXT("0.0.0.0")){if(!Addresses.IsEmpty())Addresses+=TEXT("   ");Addresses+=IP;}
                }
            }
            Txt(90,456,FString(TEXT("UDP 27606    "))+(Addresses.IsEmpty()?TEXT("DIRECT CONNECT"):Addresses.Left(55)),15,Dim);
            if(Button(504,TEXT("START SHIFT"),true)){SaveMenu(S);NewShift();return;}
        }else{
            Txt(90,417,FString::Printf(TEXT("MONSTER   /   %s    DIFFICULTY   /   %s"),S->Weaver?TEXT("WEAVER"):TEXT("LISTENER"),Levels[FMath::Clamp(S->Difficulty,0,3)]),19,Orange);
            Txt(90,456,TEXT("Waiting for the host to start the shift."),15,Dim);
        }
        if(Button(564,TEXT("DISCONNECT"))){P->ReturnTitle();return;}if(Help())return;break;}
    case EPage::Guide:{
        Txt(89,210,TEXT("FIELD MANUAL"),81,White,Title);
        const TCHAR* L[]={TEXT("01   RESTORE"),TEXT("02   TUNE"),TEXT("03   SURVIVE"),TEXT("04   DEFEND"),TEXT("05   RESCUE"),TEXT("06   EXTRACT")};
        const TCHAR* R[]={TEXT("Hold Tab to locate A, B and C. Approach the amber consoles."),TEXT("Face a screen and hold E. Use A / D to match the frequencies."),TEXT("Keep holding E to lock. Tuning and sprinting draw the monster."),TEXT("Aim and hold right mouse to freeze it. Release to recharge."),TEXT("Hold E beside a fallen teammate. Solo has one emergency recall."),TEXT("With all relays online, bring the whole crew back to the lift.")};
        for(int I=0;I<6;++I){Txt(90,268+I*42,L[I],18,Orange);Txt(306,268+I*42,R[I],18);}
        Txt(90,552,TEXT("WASD   Move     SHIFT   Run     F   Light     Q   Ping     ESC   Menu     F11   Fullscreen"),16,Dim);
        if(Button(584,TEXT("BACK"))){SetPage(EPage::Title);return;}break;}
    case EPage::Help:{
        Txt(89,196,TEXT("HELP"),78,White,Title);Txt(90,240,TEXT("DIFFICULTY SCALES THE HUNT   /    MEDIUM IS THE SHIPPED DEFAULT"),16,Orange);
        const int Cols[]={330,470,600,740};
        const TCHAR* Labels[]={TEXT("WAKE DELAY"),TEXT("HUNT / WANDER SPEED"),TEXT("SIGHT LIT / DARK"),TEXT("REGROUP AFTER A GRAB"),TEXT("REVIVE SHIELD"),TEXT("SOLO EMERGENCY RECALL"),TEXT("WEAVER LEAP REACH"),TEXT("WEAVER LEAP SPEED"),TEXT("WEAVER LEAP WIND-UP")};
        for(int I=0;I<9;++I)Txt(90,316+I*29,Labels[I],15);
        for(int J=0;J<4;++J){const auto& D=Deck::Difficulties[J];Txt(Cols[J],286,Levels[J],15,J==S->Difficulty?Mint:Dim);
            const FString V[]={FString::Printf(TEXT("%d S"),int32(D.Wake)),FString::Printf(TEXT("x%.2f / x%.2f"),D.Hunt,D.Wander),FString::Printf(TEXT("%d / %d M"),int32(D.Lit/100),int32(D.Dark/100)),FString::Printf(TEXT("%.1f S"),D.Rest),FString::Printf(TEXT("%.1f S"),D.Grace),J==3?TEXT("NONE"):TEXT("YES"),FString::Printf(TEXT("%.1f M"),5.76*D.LeapDistance),FString::Printf(TEXT("x%.2f"),D.LeapSpeed),FString::Printf(TEXT("%.2f S"),.83*D.Windup)};
            for(int I=0;I<9;++I)Txt(Cols[J]+140,316+I*29,V[I],15,J==S->Difficulty?Orange:White,Mono,1);}
        Txt(930,286,TEXT("THE LISTENER"),19,White,Bold);Txt(930,314,TEXT("Tracks sound. Sprinting,"),14,Dim);Txt(930,336,TEXT("tuning and pings pull it"),14,Dim);Txt(930,358,TEXT("closer. Difficulty sets its"),14,Dim);Txt(930,380,TEXT("wake delay, speed, sight."),14,Dim);
        Txt(930,432,TEXT("THE WEAVER"),19,White,Bold);Txt(930,460,TEXT("Climbs walls, drops from"),14,Dim);Txt(930,482,TEXT("ceilings, crouches before"),14,Dim);Txt(930,504,TEXT("it leaps. Harder levels leap"),14,Dim);Txt(930,526,TEXT("farther and from farther"),14,Dim);Txt(930,548,TEXT("out, with a shorter wind-up."),14,Dim);
        Txt(90,586,TEXT("Solo shifts keep one emergency recall, never on Nightmare."),15,Dim);Txt(90,612,TEXT("TUNE RELAYS A, B AND C, THEN BRING THE CREW BACK TO THE LIFT."),16);Txt(90,640,TEXT("RMB   PIN      TAB   MAP      Q   PING      F   LAMP      ESC   BACK"),15,Dim);
        if(Button(62,TEXT("BACK"),false,1090,100)){SetPage(HelpFrom);return;}break;}
    case EPage::Options:case EPage::Settings:{
        Txt(88,200,TEXT("SETTINGS"),83,White,Title);
        Txt(90,248,TEXT("MOUSE SENSITIVITY"),16);Txt(362,249,FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P->Sensitivity*100)),21,Orange,Mono,1);
        if(Button(217,TEXT("RESET"),false,382,90))P->SetMousePercent(100);
        if(Button(273,TEXT("−"),false,90,52))P->SetMousePercent(FMath::RoundToInt(P->Sensitivity*100)-1);
        if(Button(273,TEXT("+"),false,420,52))P->SetMousePercent(FMath::RoundToInt(P->Sensitivity*100)+1);
        if(Click&&Hover(153,273,256,48))DraggingSlider=true;
        if(!Down)DraggingSlider=false;
        if(DraggingSlider){const int32 V=FMath::RoundToInt(1+399*FMath::Clamp((MX-159)/244.f,0.f,1.f));if(V!=FMath::RoundToInt(P->Sensitivity*100))P->SetMousePercent(V);}
        const float F=(FMath::RoundToInt(P->Sensitivity*100)-1)/399.f;
        Block(153,294,256,6,Color(TEXT("375054")));Block(153,294,6+244*F,6,Orange);Block(153+244*F,285,12,24,DraggingSlider?Mint:White);
        Txt(90,368,TEXT("MASTER AUDIO"),16,Dim);Txt(310,368,FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P->Volume*100)),16,White,Mono,1);
        Txt(90,430,TEXT("BRIGHTNESS"),16,Dim);Txt(310,430,FString::Printf(TEXT("%d%%"),FMath::RoundToInt(P->Brightness*100)),16,White,Mono,1);
        if(Button(338,TEXT("−"),false,338,62))P->AdjustVolume(-.1f);if(Button(338,TEXT("+"),false,410,62))P->AdjustVolume(.1f);
        if(Button(400,TEXT("−"),false,338,62))P->AdjustBrightness(-.1f);if(Button(400,TEXT("+"),false,410,62))P->AdjustBrightness(.1f);
        if(Button(463,FString(TEXT("REDUCED FX    /    "))+(P->ReducedFX?TEXT("ON"):TEXT("OFF"))))P->ToggleReduced();
        if(Button(520,TEXT("TOGGLE FULLSCREEN")))P->Fullscreen();
        if(Button(577,TEXT("BACK"),true)){SaveMenu(S);SetPage(Page==EPage::Settings?EPage::Pause:EPage::Title);return;}
        // Unreal-only setting intentionally occupies previously empty right space.
        Txt(700,248,TEXT("GRAPHICS"),16,Dim);if(Button(273,FString(TEXT("UPSCALING  /  "))+P->UpscalerLabel,false,700,480))P->CycleUpscaler();
        break;}
    case EPage::Pause:
        Txt(87,210,GetNetMode()==NM_Standalone?TEXT("PAUSED"):TEXT("ON AIR"),100,White,Title);Txt(90,255,GetNetMode()==NM_Standalone?TEXT("Simulation paused."):TEXT("Your crew is still live."),17,Orange);
        if(Button(296,TEXT("RESUME"),true)){P->SettingsOpen=false;return;}
        if(Button(354,TEXT("SETTINGS"))){SetPage(EPage::Settings);return;}
        if(Button(412,TEXT("LEAVE SHIFT"))){P->ReturnTitle();return;}
        Txt(90,512,TEXT("WASD   MOVE      SHIFT   SPRINT      F   LIGHT      Q   PING"),16);Txt(90,546,TEXT("TAB   MAP      HOLD E   TUNE / REVIVE      HOLD RMB   PIN"),16);
        if(Help())return;break;
    case EPage::End:
        Txt(87,222,S->Result>0?TEXT("EXTRACTED"):TEXT("SIGNAL LOST"),98,White,Title);
        Txt(90,280,FString::Printf(TEXT("DIFFICULTY   %s      RELAYS   %d / 3      SHIFT   %02d:%02d"),Levels[FMath::Clamp(S->Difficulty,0,3)],S->Cleared,int32(S->Time/60),int32(S->Time)%60),17,Orange);
        Txt(90,339,!S->HasAuthority()?TEXT("Waiting for the host to restart."):S->Result>0?TEXT("Every operator made it out."):TEXT("No one answered the last call."),18);
        if(S->HasAuthority()&&Button(397,TEXT("NEW SHIFT"),true)){NewShift();return;}
        if(Button(456,TEXT("MAIN MENU"))){P->ReturnTitle();return;}break;
    }
    if(!MenuNotice.IsEmpty())Txt(90,632,MenuNotice.Left(100),16,Orange);
    else Txt(90,658,TEXT("D A   /   1 . 4                        F11   FULLSCREEN"),12,Dim);
}
