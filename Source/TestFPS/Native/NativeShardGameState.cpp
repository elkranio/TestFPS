#include "NativeShardGameState.h"
#include "Engine/World.h"

bool ANativeShardGameState::IsShardSession() const
{
    // GetMapName may include the UEDPIE_n_ prefix. Keep the Sandbox a test lab.
    const UWorld* World = GetWorld();
    return World && World->GetMapName().EndsWith(TEXT("Lvl_Shard"));
}

bool ANativeShardGameState::CompleteBriefing()
{
    return IsShardSession() && Quest.CompleteBriefing();
}

bool ANativeShardGameState::MarkObjectiveComplete(EShardObjective Objective)
{
    return IsShardSession() && Quest.MarkObjectiveComplete(Objective);
}

bool ANativeShardGameState::CompleteEscape()
{
    return IsShardSession() && Quest.CompleteEscape();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShardQuestSessionTest, "TestFPS.Quest.Session",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FShardQuestSessionTest::RunTest(const FString& Parameters)
{
    FShardQuestProgress Quest;
    TestTrue(TEXT("New session finds help"), Quest.GetPhase() == EShardQuestPhase::FindHelp);
    TestFalse(TEXT("No objectives before briefing"), Quest.MarkObjectiveComplete(EShardObjective::Matches));
    TestFalse(TEXT("No premature escape"), Quest.CompleteEscape());
    TestTrue(TEXT("Briefing advances once"), Quest.CompleteBriefing());
    TestTrue(TEXT("Preparing ritual"), Quest.GetPhase() == EShardQuestPhase::PrepareRitual);
    TestFalse(TEXT("No premature ritual"), Quest.MarkObjectiveComplete(EShardObjective::Ritual));
    TestTrue(TEXT("Matches"), Quest.MarkObjectiveComplete(EShardObjective::Matches));
    TestFalse(TEXT("Repeat briefing is a no-op"), Quest.CompleteBriefing());
    TestTrue(TEXT("Repeat briefing preserves milestones"), Quest.IsComplete(EShardObjective::Matches));
    TestFalse(TEXT("Repeat objective is a no-op"), Quest.MarkObjectiveComplete(EShardObjective::Matches));
    TestTrue(TEXT("Firewood"), Quest.MarkObjectiveComplete(EShardObjective::Firewood));
    TestFalse(TEXT("Crystal required"), Quest.MarkObjectiveComplete(EShardObjective::Ritual));
    TestTrue(TEXT("Crystal"), Quest.MarkObjectiveComplete(EShardObjective::Crystal));
    TestTrue(TEXT("Ritual"), Quest.MarkObjectiveComplete(EShardObjective::Ritual));
    TestTrue(TEXT("Portal open"), Quest.GetPhase() == EShardQuestPhase::PortalOpen);
    TestTrue(TEXT("Escape"), Quest.CompleteEscape());
    TestTrue(TEXT("Escaped"), Quest.GetPhase() == EShardQuestPhase::Escaped);
    TestFalse(TEXT("Repeat escape is a no-op"), Quest.CompleteEscape());
    const FShardQuestProgress NewSession;
    TestTrue(TEXT("New session resets phase"), NewSession.GetPhase() == EShardQuestPhase::FindHelp);
    TestFalse(TEXT("New session resets milestones"), NewSession.IsComplete(EShardObjective::Matches));
    return true;
}
#endif
