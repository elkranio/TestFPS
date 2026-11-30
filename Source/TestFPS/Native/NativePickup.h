#pragma once

#include "CoreMinimal.h"
#include "NativeHutInteraction.h"
#include "NativePickup.generated.h"

class APawn;
class UBoxComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EShardItem : uint8
{
    Axe,
    Matches,
    Firewood,
    Crystal,
    Pistol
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
