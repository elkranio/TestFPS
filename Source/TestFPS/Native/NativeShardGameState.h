#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "NativeShardQuest.h"
#include "NativeShardGameState.generated.h"

// Authoritative single-player quest state. A new game world starts a new session.
UCLASS(NotBlueprintable)
class TESTFPS_API ANativeShardGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    bool IsShardSession() const;
    const FShardQuestProgress& GetQuest() const { return Quest; }
    bool CompleteBriefing();
    bool MarkObjectiveComplete(EShardObjective Objective);
    bool CompleteEscape();
    bool IsQuestUpdateVisible() const;

private:
    FShardQuestProgress Quest;
    double QuestUpdateUntil = -1.0;
    void NotifyQuestUpdated();
};
