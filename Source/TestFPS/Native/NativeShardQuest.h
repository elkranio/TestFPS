#pragma once

// One session, one quest. Plain C++ so progression can be tested without a world.
enum class EShardQuestPhase : unsigned char
{
    FindHelp,
    PrepareRitual,
    PortalOpen,
    Escaped
};

enum class EShardObjective : unsigned char
{
    Matches,
    Firewood,
    Crystal,
    Ritual
};

struct FShardQuestProgress
{
    EShardQuestPhase GetPhase() const { return Phase; }

    bool IsComplete(EShardObjective Objective) const
    {
        return (Completed & ObjectiveBit(Objective)) != 0;
    }

    bool CompleteBriefing()
    {
        if (Phase != EShardQuestPhase::FindHelp) return false;
        Phase = EShardQuestPhase::PrepareRitual;
        return true;
    }

    // Milestones, not inventory counts. Only gameplay events should call this.
    bool MarkObjectiveComplete(EShardObjective Objective)
    {
        const unsigned char Bit = ObjectiveBit(Objective);
        if (Phase != EShardQuestPhase::PrepareRitual || Bit == 0 || IsComplete(Objective)) return false;
        if (Objective == EShardObjective::Ritual)
        {
            if (!IsComplete(EShardObjective::Matches) || !IsComplete(EShardObjective::Firewood)
                || !IsComplete(EShardObjective::Crystal)) return false;
            Phase = EShardQuestPhase::PortalOpen;
        }
        Completed |= Bit;
        return true;
    }

    bool CompleteEscape()
    {
        if (Phase != EShardQuestPhase::PortalOpen) return false;
        Phase = EShardQuestPhase::Escaped;
        return true;
    }

private:
    static unsigned char ObjectiveBit(EShardObjective Objective)
    {
        switch (Objective)
        {
            case EShardObjective::Matches: return 1;
            case EShardObjective::Firewood: return 2;
            case EShardObjective::Crystal: return 4;
            case EShardObjective::Ritual: return 8;
        }
        return 0;
    }

    EShardQuestPhase Phase = EShardQuestPhase::FindHelp;
    unsigned char Completed = 0;
};
