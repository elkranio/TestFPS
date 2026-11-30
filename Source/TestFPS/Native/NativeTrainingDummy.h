#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeTrainingDummy.generated.h"

class APawn;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class ANativeFPSPlayerController;

// Humanoid enemy; segmented mesh hit zones, procedural locomotion and death.
UCLASS(NotBlueprintable, meta=(DisplayName="Humanoid Training Dummy"))
class TESTFPS_API ANativeTrainingDummy : public AActor
{
    GENERATED_BODY()
public:
    ANativeTrainingDummy();
    FString ReceiveTrainingHit(const FHitResult& Hit, float BaseDamage);
    bool IsDead() const { return bDead; }
    UPROPERTY(EditAnywhere, Category="AI")
    bool bEnableAI = true;
    UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="0"))
    float DetectionRange = 6500.f;
    UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="0"))
    float MoveSpeed = 245.f;
    UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="100"))
    float StopDistance = 800.f;
    UPROPERTY(EditAnywhere, Category="AI", meta=(ClampMin="1"))
    float TurnSpeed = 360.f;
    UPROPERTY(VisibleInstanceOnly, Category="AI")
    bool bAlerted = false;
    UPROPERTY(EditAnywhere, Category="AI")
    bool bStartAlerted = true;
    UPROPERTY(EditAnywhere, Category="Combat")
    bool bEnableAttack = true;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0"))
    float AttackDamage = 12.f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="100"))
    float AttackRange = 950.f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0.1"))
    float AttackWindup = .55f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0.1"))
    float AttackCooldown = 2.2f;
    UPROPERTY(EditAnywhere, Category="Combat")
    bool bRespawn = true;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0"))
    float CorpseSeconds = 2.f;
    UPROPERTY(EditAnywhere, Category="Combat", meta=(ClampMin="0"))
    float RespawnDelay = 1.f;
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
    struct FLimbPose
    {
        TWeakObjectPtr<UStaticMeshComponent> Part;
        FTransform Rest;
        FVector Pivot;
        float Side = 1.f;
        bool bArm = false;
    };
    TArray<FLimbPose> Limbs;
    TArray<FVector> Route;
    int32 RouteIndex = 0;
    float NextPlan = 0.f;
    float GaitPhase = 0.f;
    float GaitWeight = 0.f;
    float SpeedFactor = 1.f;
    float PlanInterval = .5f;
    void CacheLimbs();
    void AnimateWalk(float Distance, float DeltaSeconds);
    void TickChase(float DeltaSeconds);
    bool CanSeePlayer(const APawn* Target) const;
    bool ClearPath(const FVector& From, const FVector& To, const APawn* IgnoreTarget) const;
    void PlanRoute(const FVector& Goal, const APawn* Target);
    UPROPERTY(VisibleAnywhere, Category="Combat")
    TObjectPtr<UPointLightComponent> ChargeLight;
    FTransform HomeTransform;
    float AttackClock = 0.f;
    float ChargeAge = -1.f;
    bool bCorpseHidden = false;
    void CancelAttack();
    void TickAttack(float DeltaSeconds, ANativeFPSPlayerController* Player);
    void TryRespawn();
    void BeginDeath();
    void RestoreHit();
    void ApplyMaterials();
};
