#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NativeFPSCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class ANativePickup;

UCLASS(Config=Game)
class TESTFPS_API ANativeFPSCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ANativeFPSCharacter();
    void SetSprinting(bool bSprinting);
    void ToggleFlashlight();
    void SetCombatCrouch(bool bRequested);
    void UpdateCrouchCamera(float DeltaSeconds);
    void UpdateCombatAim(bool bRequested, float DeltaSeconds);
    float GetAimAlpha() const { return AimProgress*AimProgress*(3.f-2.f*AimProgress); }
    float GetAimSensitivityScale() const
    {
        return FMath::Lerp(1.f,FMath::Clamp(AimSensitivityMultiplier,.1f,1.f),GetAimAlpha());
    }
    // Visual-only copy of the stored item; returns true once at axe impact.
    bool UpdateHeldItemView(ANativePickup* Desired, float DeltaSeconds);
    bool IsHeldItemReady(const ANativePickup* Item) const;
    void StartAxeSwing(const ANativePickup* Item);
    void ClearHeldItemView();
    void PlayWeaponShot(const ANativePickup* Item);

protected:
    virtual void BeginPlay() override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

private:
    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, Category="Held Item")
    TObjectPtr<USceneComponent> HeldItemRoot;
    UPROPERTY(VisibleAnywhere, Category="Held Item")
    TObjectPtr<UStaticMeshComponent> HeldMain;
    UPROPERTY(VisibleAnywhere, Category="Held Item")
    TObjectPtr<UStaticMeshComponent> HeldDetail;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> HeldHand;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> HeldFlash;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> HeldFlashLight;
    float WeaponShotAge = 10.f;
    void SetFirearmView(ANativePickup* Item);
    void UpdateFirearmView(const ANativePickup* Item, float DeltaSeconds);
    TWeakObjectPtr<ANativePickup> DisplayedItem;
    float EquipAlpha = 0.f;
    float SwingAge = -1.f;
    float WalkPhase = 0.f;
    float BobWeight = 0.f;
    void SetHeldItemMeshes(ANativePickup* Item);

    UPROPERTY(VisibleAnywhere, Category="Flashlight")
    TObjectPtr<USpotLightComponent> Flashlight;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float WalkSpeed = 200.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float SprintSpeed = 450.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement|Crouch")
    float CrouchSpeed = 120.f;
    UPROPERTY(Config, EditDefaultsOnly, Category="Movement|Crouch")
    float CrouchHalfHeight = 58.f;
    UPROPERTY(Config, EditDefaultsOnly, Category="Movement|Crouch")
    float CrouchEyeHeight = 36.f;
    UPROPERTY(Config, EditDefaultsOnly, Category="Movement|Crouch")
    float CrouchCameraResponse = 13.f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Movement")
    float JumpSpeed = 420.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Camera")
    float EyeHeight = 64.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Camera")
    float FieldOfView = 90.0f;

    UPROPERTY(Config, EditDefaultsOnly, Category="Camera|Aim", meta=(ClampMin="35", ClampMax="120"))
    float AimFieldOfView = 70.f;
    UPROPERTY(Config, EditDefaultsOnly, Category="Camera|Aim", meta=(ClampMin="0.05"))
    float AimTransitionSeconds = .18f;
    UPROPERTY(Config, EditDefaultsOnly, Category="Camera|Aim", meta=(ClampMin="0.1", ClampMax="1"))
    float AimSensitivityMultiplier = .75f;
    float AimProgress = 0.f;
};
