#include "NativeFPSPlayerSettings.h"
#include "Components/SceneComponent.h"
#include "EngineUtils.h"

ANativeFPSPlayerSettings::ANativeFPSPlayerSettings()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SettingsRoot")));
}

const ANativeFPSPlayerSettings* ANativeFPSPlayerSettings::FindInWorld(UWorld* World)
{
    if (!World)
    {
        return nullptr;
    }

    const ANativeFPSPlayerSettings* Found = nullptr;
    for (TActorIterator<ANativeFPSPlayerSettings> It(World); It; ++It)
    {
        if (Found)
        {
            UE_LOG(LogTemp, Warning, TEXT("NativeFPS: multiple FPS Player Settings actors; using config defaults. Keep only one per map."));
            return nullptr;
        }
        Found = *It;
    }
    return Found;
}
