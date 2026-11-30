#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NativeFPSPlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS(Config=Game)
class TESTFPS_API ANativeFPSPlayerController : public APlayerController
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> MappingContext;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInputAction>> RuntimeActions;

    UPROPERTY(Config, EditDefaultsOnly, Category="Input")
    float MouseSensitivity = 1.2f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Input")
    bool bInvertMouseY = false;

    void MoveForward();
    void MoveBackward();
    void MoveRight();
    void MoveLeft();
    void Move(float Forward, float Right);
    void Look(const FInputActionValue& Value);
    void StartSprint();
    void StopSprint();
    void StartJump();
    void StopJump();
    void RemoveMapping();
};
