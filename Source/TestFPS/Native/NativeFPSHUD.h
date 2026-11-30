#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NativeFPSHUD.generated.h"

struct FNativeDialogueLine;

UCLASS()
class TESTFPS_API ANativeFPSHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

protected:
    virtual void BeginPlay() override;

private:
    TWeakObjectPtr<AActor> HutMarker;
    TWeakObjectPtr<AActor> ShadeMarker;
    TWeakObjectPtr<AActor> TreeMarker;
    TWeakObjectPtr<AActor> SafeSiteMarker;
    double NextRadarScan = 0.0;
    float RadarRange = 5000.f;
    float RadarDiameter = 220.f;
    void DrawRadar();
    void DrawQuest();
    void DrawHotbar();
    void DrawDialogue(const FNativeDialogueLine& Line);
};
