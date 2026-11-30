#pragma once

#include "CoreMinimal.h"
#include "NativeHutInteraction.h"
#include "NativeSafe.generated.h"

class ANativePickup;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;

// Physical three-wheel lock. Digits and reward belong to the world actor.
UCLASS(NotBlueprintable, meta=(DisplayName="Shard Combination Safe"))
class TESTFPS_API ANativeSafe : public ANativeInteractable
{
    GENERATED_BODY()
public:
    ANativeSafe();
    UPROPERTY(EditAnywhere, Category="Safe|Reward")
    TObjectPtr<UStaticMesh> CrystalMesh;
    UPROPERTY(EditAnywhere, Category="Safe|Reward")
    TObjectPtr<UMaterialInterface> PickupFocusMaterial;
    UPROPERTY(EditAnywhere, Category="Safe|Motion", meta=(ClampMin="0.1"))
    float DoorTravelSeconds = .7f;
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const override;
    virtual void Interact(ANativeFPSPlayerController* Player) override;
    virtual void SetFocused(bool bFocused) override;
    bool IsUnlocked() const { return bUnlocked; }
    bool IsOpen() const { return bOpen; }
    bool CanEnter(const ANativeFPSCharacter* Pawn) const;
    FTransform GetFocusCameraTransform() const;
    void SetSelectedWheel(int32 Index);
    void StepWheel(int32 Index, int32 Direction);
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Safe")
    TObjectPtr<USceneComponent> DoorHinge;
    UPROPERTY(VisibleAnywhere, Category="Safe")
    TObjectPtr<UStaticMeshComponent> DoorLeaf;
    UPROPERTY(VisibleAnywhere, Category="Safe")
    TArray<TObjectPtr<USceneComponent>> WheelPivots;
    UPROPERTY(VisibleAnywhere, Category="Safe")
    TArray<TObjectPtr<UTextRenderComponent>> WheelDigits;
    TWeakObjectPtr<ANativePickup> Reward;
    int32 Digits[3] = {0,0,0};
    float WheelAngles[3] = {0.f,0.f,0.f};
    float WheelTargets[3] = {0.f,0.f,0.f};
    float UnlockDelay = 0.f;
    float DoorAngle = 0.f;
    bool bReady = false;
    bool bUnlocked = false;
    bool bOpen = false;
};
