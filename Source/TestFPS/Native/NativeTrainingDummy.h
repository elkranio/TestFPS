#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeTrainingDummy.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;

// Stationary humanoid enemy; segmented mesh hit zones and procedural death.
UCLASS(NotBlueprintable, meta=(DisplayName="Humanoid Training Dummy"))
class TESTFPS_API ANativeTrainingDummy : public AActor
{
    GENERATED_BODY()
public:
    ANativeTrainingDummy();
    FString ReceiveTrainingHit(const FHitResult& Hit, float BaseDamage);
    bool IsDead() const { return bDead; }
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="1"))
    float MaxHealth = 100.f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0"))
    float HeadDamageMultiplier = 2.f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0"))
    float LimbDamageMultiplier = .6f;
    UPROPERTY(EditAnywhere, Category="Combat")
    bool bInvulnerable = false;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0.1"))
    float DeathSeconds = .55f;
    UPROPERTY(VisibleInstanceOnly, Category="Combat")
    float Health = 100.f;
    UPROPERTY(EditAnywhere, Category="Training")
    TObjectPtr<UMaterialInterface> ArmorMaterial;
    UPROPERTY(EditAnywhere, Category="Training")
    TObjectPtr<UMaterialInterface> JointMaterial;
    UPROPERTY(EditAnywhere, Category="Training")
    TObjectPtr<UMaterialInterface> VisorMaterial;
    UPROPERTY(EditAnywhere, Category="Training")
    TObjectPtr<UMaterialInterface> HitMaterial;
    UPROPERTY(EditAnywhere, Category="Training", meta=(ClampMin="0.05"))
    float ReactionSeconds = .22f;
    UPROPERTY(VisibleInstanceOnly, Category="Training")
    int32 HitCount = 0;
protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Training")
    TObjectPtr<USceneComponent> UpperPivot;
    UPROPERTY(VisibleAnywhere, Category="Training")
    TArray<TObjectPtr<UStaticMeshComponent>> ArmorParts;
    UPROPERTY(VisibleAnywhere, Category="Training")
    TArray<TObjectPtr<UStaticMeshComponent>> JointParts;
    UPROPERTY(VisibleAnywhere, Category="Training")
    TArray<TObjectPtr<UStaticMeshComponent>> VisorParts;
    TWeakObjectPtr<UStaticMeshComponent> HitPart;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> OriginalHitMaterial;
    float ReactionAge = 0.f;
    bool bDead = false;
    float DeathAge = 0.f;
    FVector DeathStartLocation = FVector::ZeroVector;
    FQuat DeathStartRotation = FQuat::Identity;
    void BeginDeath();
    void RestoreHit();
    void ApplyMaterials();
};
