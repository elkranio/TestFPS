#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeChoppableTree.generated.h"

class ANativeFPSPlayerController;
class ANativePickup;
class UCapsuleComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

UCLASS(NotBlueprintable, meta=(DisplayName="Choppable Pine"))
class TESTFPS_API ANativeChoppableTree : public AActor
{
    GENERATED_BODY()
public:
    ANativeChoppableTree();
    UPROPERTY(VisibleAnywhere, Category="Tree")
    TObjectPtr<UStaticMeshComponent> Trunk;
    UPROPERTY(VisibleAnywhere, Category="Tree")
    TObjectPtr<UStaticMeshComponent> Crown;
    UPROPERTY(VisibleAnywhere, Category="Tree")
    TObjectPtr<UStaticMeshComponent> Stump;
    UPROPERTY(EditAnywhere, Category="Tree", meta=(ClampMin="1", ClampMax="20"))
    int32 HitsToChop = 3;
    UPROPERTY(EditAnywhere, Category="Tree")
    bool bCanBeChopped = true;
    UPROPERTY(EditAnywhere, Category="Tree|Loot")
    TObjectPtr<UStaticMesh> FirewoodMesh;
    UPROPERTY(EditAnywhere, Category="Tree|Loot")
    TObjectPtr<UStaticMesh> FirewoodEndsMesh;
    UPROPERTY(EditAnywhere, Category="Tree|Loot")
    TObjectPtr<UMaterialInterface> PickupFocusMaterial;
    void ReceiveAxeHit(ANativeFPSPlayerController* Player);
    FVector GetResourceLocation() const;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Tree")
    TObjectPtr<USceneComponent> VisualRoot;
    UPROPERTY(VisibleAnywhere, Category="Tree")
    TObjectPtr<UCapsuleComponent> TrunkCollision;
    TWeakObjectPtr<ANativePickup> DroppedWood;
    int32 Hits = 0;
    float ShakeAge = 0.f;
    bool bChopped = false;
    bool SpawnFirewood(ANativeFPSPlayerController* Player);
};
