#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeFPSPlayerSettings.generated.h"

// Optional per-level override. Place one instance in the map; no Blueprint needed.
UCLASS(NotBlueprintable, meta=(DisplayName="FPS Player Settings"))
class TESTFPS_API ANativeFPSPlayerSettings : public AActor
{
    GENERATED_BODY()

public:
    ANativeFPSPlayerSettings();
    static const ANativeFPSPlayerSettings* FindInWorld(UWorld* World);

    UPROPERTY(EditAnywhere, Category="FPS|Movement", meta=(ClampMin="1.0", UIMin="50.0", UIMax="1000.0", Units="cm/s"))
    float WalkSpeed = 200.0f;

    UPROPERTY(EditAnywhere, Category="FPS|Movement", meta=(ClampMin="1.0", UIMin="50.0", UIMax="1000.0", Units="cm/s"))
    float SprintSpeed = 450.0f;

    UPROPERTY(EditAnywhere, Category="FPS|Movement", meta=(ClampMin="0.0", UIMin="0.0", UIMax="800.0", Units="cm/s"))
    float JumpSpeed = 420.0f;

    UPROPERTY(EditAnywhere, Category="FPS|Camera", meta=(ClampMin="-80.0", ClampMax="90.0", Units="cm"))
    float EyeHeight = 64.0f;

    UPROPERTY(EditAnywhere, Category="FPS|Camera", meta=(ClampMin="60.0", ClampMax="120.0", Units="deg"))
    float FieldOfView = 90.0f;

    UPROPERTY(EditAnywhere, Category="FPS|Mouse", meta=(ClampMin="0.001", UIMin="0.05", UIMax="5.0"))
    float MouseSensitivity = 1.2f;

    UPROPERTY(EditAnywhere, Category="FPS|Mouse")
    bool bInvertMouseY = false;

    UPROPERTY(EditAnywhere, Category="FPS|Flashlight", meta=(ClampMin="0", UIMax="5000", Units="lm"))
    float FlashlightIntensity = 900.f;

    UPROPERTY(EditAnywhere, Category="FPS|Flashlight", meta=(ClampMin="100", UIMax="5000", Units="cm"))
    float FlashlightRange = 1800.f;

    UPROPERTY(EditAnywhere, Category="FPS|Flashlight", meta=(ClampMin="0", ClampMax="80", Units="deg"))
    float FlashlightInnerAngle = 18.f;

    UPROPERTY(EditAnywhere, Category="FPS|Flashlight", meta=(ClampMin="5", ClampMax="80", Units="deg"))
    float FlashlightOuterAngle = 38.f;

    UPROPERTY(EditAnywhere, Category="FPS|Radar", meta=(ClampMin="500", ClampMax="15000", Units="cm"))
    float RadarRange = 5000.f;

    // Diameter in reference pixels at 1080p; scales with viewport height.
    UPROPERTY(EditAnywhere, Category="FPS|Radar", meta=(ClampMin="120", ClampMax="400"))
    float RadarDiameter = 220.f;
};
