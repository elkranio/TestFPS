#pragma once

#include "CoreMinimal.h"
#include "NativeHutInteraction.h"
#include "NativePickup.generated.h"

class APawn;
class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;

UENUM(BlueprintType)
enum class EShardItem : uint8
{
    Axe,
    Matches,
    Firewood,
    Crystal,
    Pistol,
    Rifle
};

// A single world actor survives pickup/drop. No duplicate inventory copy or physics churn.
UCLASS(NotBlueprintable, meta=(DisplayName="Shard Pickup"))
class TESTFPS_API ANativePickup : public ANativeInteractable
{
    GENERATED_BODY()
public:
    ANativePickup();
    UPROPERTY(EditInstanceOnly, Category="Item")
    EShardItem ItemKind = EShardItem::Axe;
    UPROPERTY(VisibleAnywhere, Category="Item")
    TObjectPtr<UStaticMeshComponent> MainMesh;
    UPROPERTY(VisibleAnywhere, Category="Item")
    TObjectPtr<UStaticMeshComponent> DetailMesh;
    bool IsFirearm() const { return ItemKind==EShardItem::Pistol || ItemKind==EShardItem::Rifle; }
    // Runtime state belongs to the actual inventory actor, including while holstered.
    float FirearmPenalty = 0.f;
    double LastFirearmShot = -100.0;
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    bool bAutomaticFire = false;
    // Legacy serialized mesh property names retained to preserve accepted pistol assets.
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    TObjectPtr<UStaticMesh> PistolHandMesh;
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    TObjectPtr<UStaticMesh> PistolFlashMesh;
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    TObjectPtr<UStaticMesh> PistolImpactMesh;
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    TObjectPtr<UMaterialInterface> PistolImpactMaterial;
    UPROPERTY(EditInstanceOnly, Category="Firearm")
    FVector PistolMuzzle = FVector(24,0,15);
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0.05"))
    float FireInterval = .15f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0", ClampMax="15"))
    float BaseSpreadDeg = .15f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0", ClampMax="15"))
    float MaxSpreadDeg = 4.f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0"))
    float SpreadAddPerShot = .8f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0", ClampMax="1"))
    float CrouchSpreadMultiplier = .5f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0.1", ClampMax="1"))
    float AimSpreadMultiplier = .5f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0"))
    float SpreadRecoveryPerSec = 5.f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0"))
    float SpreadRecoveryDelay = .2f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0", ClampMax="5"))
    float RecoilPitch = .65f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0", ClampMax="5"))
    float RecoilYawJitter = .3f;
    UPROPERTY(EditInstanceOnly, Category="Firearm", meta=(ClampMin="0"))
    float Damage = 25.f;
    FString GetItemName() const;
    bool IsStored() const { return bStored; }
    void Store();
    bool TryPlace(const APawn* Pawn, float Yaw);
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const override;
    virtual void Interact(ANativeFPSPlayerController* Player) override;
    virtual void SetFocused(bool bFocused) override;
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY(VisibleAnywhere, Category="Item")
    TObjectPtr<UBoxComponent> PickupVolume;
    bool bStored = false;
};
