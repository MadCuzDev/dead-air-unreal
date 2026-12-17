#pragma once
#include "CoreMinimal.h"

namespace Deck {
    // URL options are local to each world load. Missing options mean title,
    // never an implicit running shift. The explicit legacy Monster/listen
    // options still work for command-line and PIE development.
    enum class ELaunchScreen : uint8 { Shift=0, Title=1, Lobby=2 };
    inline ELaunchScreen LaunchScreen(const FString& Options,bool DefaultToShift=false){
        TArray<FString> Tokens;
        Options.ParseIntoArray(Tokens,TEXT("?"),true);
        bool Title=false,Lobby=false,Shift=false,Direct=false;
        for(const FString& Token:Tokens){
            FString Key,Value;
            if(!Token.Split(TEXT("="),&Key,&Value))Key=Token;
            Key.TrimStartAndEndInline();
            if(Key.Equals(TEXT("Title"),ESearchCase::IgnoreCase))Title=true;
            else if(Key.Equals(TEXT("Lobby"),ESearchCase::IgnoreCase))Lobby=true;
            else if(Key.Equals(TEXT("Shift"),ESearchCase::IgnoreCase))Shift=true;
            else if(Key.Equals(TEXT("Monster"),ESearchCase::IgnoreCase)||Key.Equals(TEXT("listen"),ESearchCase::IgnoreCase))Direct=true;
        }
        if(Title)return ELaunchScreen::Title;
        if(Lobby)return ELaunchScreen::Lobby;
        if(Shift||Direct||DefaultToShift)return ELaunchScreen::Shift;
        return ELaunchScreen::Title;
    }
    inline FString RoundOptions(bool Weaver,int32 Difficulty,bool Listen=false,bool Lobby=false){
        return FString::Printf(TEXT("%s%s=1?Monster=%s?Difficulty=%d"),Listen?TEXT("listen?"):TEXT(""),Lobby?TEXT("Lobby"):TEXT("Shift"),Weaver?TEXT("Weaver"):TEXT("Listener"),FMath::Clamp(Difficulty,0,3));
    }

    constexpr int N=17;
    constexpr float Cell=360.f;
    inline const TCHAR* Map[N] = {
        TEXT("#################"),
        TEXT("#...#.......#...#"),
        TEXT("#...#.#####.#...#"),
        TEXT("#...............#"),
        TEXT("##.####...####.##"),
        TEXT("#....##.#.##....#"),
        TEXT("#.##....#....##.#"),
        TEXT("#.###.#####.###.#"),
        TEXT("#.......#.......#"),
        TEXT("###.###.#.###.###"),
        TEXT("#...#.......#...#"),
        TEXT("#...#.#...#.#...#"),
        TEXT("#.....##.##.....#"),
        TEXT("##.##.......##.##"),
        TEXT("#....###.###....#"),
        TEXT("#....#.....#....#"),
        TEXT("#################")
    };
    inline const FIntPoint Directions[]={{0,-1},{0,1},{-1,0},{1,0}};
    inline const FIntPoint Sites[3][2]={{{2,1},{3,5}},{{14,1},{13,5}},{{2,10},{14,10}}};
    inline FVector At(FIntPoint P,float Z=0.f){return FVector(P.X*Cell,P.Y*Cell,Z);}
    inline FIntPoint Grid(FVector P){return FIntPoint(FMath::RoundToInt(P.X/Cell),FMath::RoundToInt(P.Y/Cell));}
    inline bool Open(FIntPoint P){return P.X>=0&&P.X<N&&P.Y>=0&&P.Y<N&&Map[P.Y][P.X]==TEXT('.');}
    inline FVector Start(){return At(FIntPoint(8,15));}
    struct FDifficulty {float Wake,Hunt,Wander,Lit,Dark,Rest,Grace,LeapDistance,Windup,LeapSpeed;};
    inline const FDifficulty Difficulties[4]={
        {70,.90,.88,1700,800,5.5,7,.8,1.25,.92},
        {50,1,1,2100,1000,4.5,5,1,1,1},
        {40,1.07,1.08,2400,1200,3.5,4,1.25,.7,1.08},
        {24,1.15,1.18,2800,1500,2.2,2.5,1.5,.5,1.15}
    };
    inline bool Free(FVector P,float R=48.f){
        for(float X:{-R,R})for(float Y:{-R,R})if(!Open(Grid(P+FVector(X,Y,0))))return false;
        return true;
    }
    inline bool Sight(FVector A,FVector B,float Radius=0.f) {
        int Steps=FMath::Max(1,FMath::CeilToInt(FVector::Dist2D(A,B)/38.f));
        for(int I=1;I<Steps;++I){const FVector P=FMath::Lerp(A,B,float(I)/Steps);if(!Open(Grid(P))||(Radius>0&&!Free(P,Radius)))return false;}
        return true;
    }
    inline TArray<FVector> Path(FVector A,FVector B){
        const auto Start=Grid(A), Goal=Grid(B);
        if(!Open(Start)||!Open(Goal)) return {};
        TArray<FIntPoint> Queue; Queue.Add(Start);
        TMap<FIntPoint,FIntPoint> Parent; Parent.Add(Start,Start);
        for(int I=0;I<Queue.Num();++I){
            const FIntPoint P=Queue[I];
            if(P==Goal){
                TArray<FVector> Result; Result.Add(B);
                for(FIntPoint Q=Goal;Q!=Start;Q=Parent.FindChecked(Q))Result.Insert(At(Q,B.Z),0);
                return Result;
            }
            for(const auto D:Directions){const auto Q=P+D;if(Open(Q)&&!Parent.Contains(Q)){Parent.Add(Q,P);Queue.Add(Q);}}
        }
        return {};
    }
}
