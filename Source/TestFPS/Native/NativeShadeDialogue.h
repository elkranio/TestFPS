#pragma once

#include "CoreMinimal.h"

// Presentation data only. **word** marks a gold keyword in the Canvas view.
struct FNativeDialogueLine
{
    const TCHAR* Text;
    const TCHAR* Reply;
};

namespace NativeShadeDialogue
{
    inline constexpr FNativeDialogueLine Briefing[] = {
        {TEXT("I've been expecting you."), TEXT("Where am I?")},
        {TEXT("A place between worlds. But what matters is that you don't belong here. There is a way out, if you're willing to perform a ritual."), TEXT("What kind of ritual?")},
        {TEXT("Light the **stove** inside the hut and cast a **crystal** into the flames. You'll need **firewood**, **matches**, and, of course, the crystal itself."), TEXT("Where do I find these things?")},
        {TEXT("You'll find some useful supplies inside the hut. As for the rest, look around the Shard. I've unlocked the door for you."), TEXT("I'll take care of it.")}
    };
    inline constexpr FNativeDialogueLine Reminder[] = {
        {TEXT("Light the **stove** and cast the **crystal** into the flames. Your way out will reveal itself."), TEXT("Understood.")}
    };
    inline int32 Count(bool bBriefing) { return bBriefing ? UE_ARRAY_COUNT(Briefing) : UE_ARRAY_COUNT(Reminder); }
    inline const FNativeDialogueLine* Get(bool bBriefing, int32 Step)
    {
        if (Step < 0 || Step >= Count(bBriefing)) return nullptr;
        return bBriefing ? &Briefing[Step] : &Reminder[Step];
    }
}
