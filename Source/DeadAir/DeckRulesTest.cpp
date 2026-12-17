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
#endif
