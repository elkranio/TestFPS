#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NativeFPSPlayerController.generated.h"

class ANativeInteractable;
class ANativeShade;
struct FNativeDialogueLine;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS(Config=Game)
class TESTFPS_API ANativeFPSPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    FString GetInteractionPrompt() const;
    void ShowInteractionNotice(const FString& Notice);
    void SetTraversalLocked(bool bLocked);
    const FNativeDialogueLine* GetDialogueLine() const;
    bool IsDialogueActive() const { return DialogueStep != INDEX_NONE; }

protected:
    virtual void PlayerTick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    TWeakObjectPtr<ANativeInteractable> FocusedActor;
    TWeakObjectPtr<ANativeShade> FocusedShade;
    TWeakObjectPtr<ANativeShade> DialogueShade;
    int32 DialogueStep = INDEX_NONE;
    bool bBriefingDialogue = false;
    void BeginShadeDialogue(ANativeShade* Shade);
    void AdvanceDialogue();
    void FinishDialogue(bool bCompleted);
    FString InteractionNotice;
    double NoticeUntil = 0.0;
    bool bTraversalLocked = false;
    UPROPERTY(Config, EditDefaultsOnly, Category="Interaction", meta=(ClampMin="50"))
    float InteractionRange = 250.f;
    void UpdateFocus();
    void UseFocused();
    void ToggleFlashlight();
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
