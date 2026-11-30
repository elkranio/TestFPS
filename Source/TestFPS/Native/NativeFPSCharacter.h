#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NativeFPSCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;

UCLASS(Config=Game)
class TESTFPS_API ANativeFPSCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ANativeFPSCharacter();
    void SetSprinting(bool bSprinting);
    void ToggleFlashlight();

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, Category="Flashlight")
    TObjectPtr<USpotLightComponent> Flashlight;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float WalkSpeed = 200.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float SprintSpeed = 450.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float JumpSpeed = 420.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Camera")
    float EyeHeight = 64.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Camera")
    float FieldOfView = 90.0f;
};
