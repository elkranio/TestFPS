#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NativeFPSHUD.generated.h"

UCLASS()
class TESTFPS_API ANativeFPSHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
