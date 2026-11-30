#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NativeFPSPlayerController.generated.h"

class ANativeInteractable;
class ANativeFPSCharacter;
class ANativeShade;
class ANativePickup;
class ANativeStove;
class ANativeSafe;
class ACameraActor;
class UStaticMeshComponent;
class UPointLightComponent;
struct FNativeDialogueLine;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS(Config=Game)
class TESTFPS_API ANativeFPSPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    static constexpr int32 InventoryCapacity = 6;
    const ANativePickup* GetInventoryItem(int32 Slot) const;
    int32 GetEquippedSlot() const { return EquippedSlot; }
    void TryPickup(ANativePickup* Item);
    FString GetInteractionPrompt() const;
    void ShowInteractionNotice(const FString& Notice);
    void SetTraversalLocked(bool bLocked);
    const FNativeDialogueLine* GetDialogueLine() const;
    bool IsDialogueActive() const { return DialogueStep != INDEX_NONE; }
    void BeginSafeFocus(ANativeSafe* Safe);
    bool IsSafeFocusActive() const { return bSafeFocusActive; }
    FString GetSafeFocusHint() const;
    float GetFirearmSpreadDegrees() const;
    bool IsRitualActive() const { return bRitualActive; }
    bool IsCombatArena() const;
    bool IsCombatDead() const { return bCombatDead; }
    float GetHealth() const { return CombatHealth; }
    float GetMaxHealth() const { return FMath::Max(1.f,MaxCombatHealth); }
    float GetDamageFlash() const { return DamageFlash; }
    void ReceiveEnemyDamage(float Damage);

protected:
    virtual void PlayerTick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(Config, EditDefaultsOnly, Category="Combat", meta=(ClampMin="1"))
    float MaxCombatHealth = 100.f;
    float CombatHealth = 100.f;
    float DamageFlash = 0.f;
    bool bCombatDead = false;
    bool bRestartRequested = false;
    void RestartArena();
    bool BeginRitual(ANativeStove* Stove, bool bPreview = false);
    void StartRitualPreview();
    bool bRitualPreview = false;
    void TickRitual(float DeltaTime);
    bool bRitualActive = false;
    bool bRitualExterior = false;
    bool bRitualTravelIssued = false;
    bool bAwakeningFadeStarted = false;
    float RitualAge = 0.f;
    FVector RitualOutlet = FVector::ZeroVector;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> RitualCamera;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> RitualParts;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> RitualLight;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> SafeCamera;
    TWeakObjectPtr<ANativeSafe> FocusedSafe;
    bool bSafeFocusActive = false;
    bool bSafeReturning = false;
    float SafeTransitionLeft = 0.f;
    int32 SafeWheelIndex = 0;
    void TickSafeFocus(float DeltaTime);
    void LeaveSafeFocus();
    void SafeUp();
    void SafeDown();
    void SafeLeft();
    void SafeRight();
    void SafeInput(int32 SelectDelta, int32 DigitDelta);
    TArray<TWeakObjectPtr<ANativePickup>> Inventory;
    int32 EquippedSlot = INDEX_NONE;
    void SelectSlot(int32 Slot);
    void Slot1();
    void Slot2();
    void Slot3();
    void Slot4();
    void Slot5();
    void Slot6();
    void DropEquipped();
    void UseEquipped();
    bool bFirearmLoadoutInitialized = false;
    TWeakObjectPtr<ANativePickup> AutomaticFireItem;
    void StopFire();
    void TickAutomaticFire();
    bool bAimHeld = false;
    bool IsAimRequested() const;
    void StartAim();
    void StopAim();
    void InitializeFirearmLoadout();
    void FireWeapon(ANativePickup* Item, ANativeFPSCharacter* ControlledPawn);
    void TraceAxeImpact();
    ANativePickup* GetEquippedItem() const;
    TWeakObjectPtr<ANativeStove> FocusedFirebox;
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
    void StartCrouch();
    void StopCrouch();
    void StartSprint();
    void StopSprint();
    void StartJump();
    void StopJump();
    void RemoveMapping();
};
