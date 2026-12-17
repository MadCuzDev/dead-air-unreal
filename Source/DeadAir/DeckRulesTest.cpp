#include "DeckRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadAirDeckRulesTest,"DeadAir.Rules.Deck",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDeadAirDeckRulesTest::RunTest(const FString& Parameters){
    TestTrue(TEXT("Start is traversable"),Deck::Open(Deck::Grid(Deck::Start())));
    TestFalse(TEXT("Border is blocked"),Deck::Open(FIntPoint(0,0)));
    for(int I=0;I<3;++I)for(int J=0;J<2;++J){
        FVector P=Deck::At(Deck::Sites[I][J]);
        TestTrue(TEXT("Relay cell open"),Deck::Free(P,48));
        TestTrue(TEXT("Relay reachable from lift"),!Deck::Path(Deck::Start(),P).IsEmpty());
    }
    TestTrue(TEXT("Medium wake time matches legacy"),Deck::Difficulties[1].Wake==50);
    TestTrue(TEXT("Nightmare wake is shorter"),Deck::Difficulties[3].Wake<Deck::Difficulties[0].Wake);
    TestFalse(TEXT("Solid outer wall blocks vision"),Deck::Sight(Deck::At(FIntPoint(1,1)),Deck::At(FIntPoint(-1,1))));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeadAirLaunchRulesTest,"DeadAir.Rules.Launch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDeadAirLaunchRulesTest::RunTest(const FString& Parameters){
    using E=Deck::ELaunchScreen;
    auto Check=[this](const TCHAR* Description,const FString& Options,E Expected,bool Direct=false){
        TestEqual(Description,int32(Deck::LaunchScreen(Options,Direct)),int32(Expected));
    };
    Check(TEXT("Empty standalone URL opens title"),TEXT(""),E::Title);
    Check(TEXT("Explicit title"),TEXT("?Title=1"),E::Title);
    Check(TEXT("Case-insensitive title"),TEXT("?title=1"),E::Title);
    Check(TEXT("Lobby takes precedence over listen"),TEXT("?listen?Lobby=1?Monster=Weaver"),E::Lobby);
    Check(TEXT("Explicit solo shift"),Deck::RoundOptions(false,1),E::Shift);
    Check(TEXT("Explicit host shift"),Deck::RoundOptions(true,2,true),E::Shift);
    Check(TEXT("Explicit host lobby"),Deck::RoundOptions(true,2,true,true),E::Lobby);
    Check(TEXT("Legacy direct launch"),TEXT("?Monster=Weaver?Difficulty=2"),E::Shift);
    Check(TEXT("Unrelated game mode option"),TEXT("?game=/Script/DeadAir.DeckMode"),E::Title);
    Check(TEXT("Title overrides stale monster option"),TEXT("?Monster=Weaver?Title=1"),E::Title);
    Check(TEXT("Dedicated server default"),TEXT(""),E::Shift,true);
    Check(TEXT("Dedicated server explicit title"),TEXT("?Title=1"),E::Title,true);
    return true;
}
#endif
