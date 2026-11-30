#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeShardNight.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USpotLightComponent;

// World-space night sky and proximity-driven constellation at the safe site.
UCLASS(NotBlueprintable, meta=(DisplayName="Shard Night and Safe Hint"))
class TESTFPS_API ANativeShardNight : public AActor
{
    GENERATED_BODY()
public:
    ANativeShardNight();
    UPROPERTY(VisibleAnywhere, Category="Night")
    TObjectPtr<UStaticMeshComponent> SkyDome;
    UPROPERTY(VisibleAnywhere, Category="Night")
    TObjectPtr<UStaticMeshComponent> Moon;
    UPROPERTY(VisibleAnywhere, Category="Night")
    TObjectPtr<UInstancedStaticMeshComponent> Stars;
    UPROPERTY(VisibleAnywhere, Category="Night")
    TObjectPtr<UInstancedStaticMeshComponent> CodeStars;
    UPROPERTY(VisibleAnywhere, Category="Hint")
    TObjectPtr<UStaticMeshComponent> SafePlinth;
    UPROPERTY(VisibleAnywhere, Category="Hint")
    TObjectPtr<USpotLightComponent> HintLight;
    UPROPERTY(EditAnywhere, Category="Hint", meta=(ClampMin="300", Units="cm"))
    float HintStartDistance = 2200.f;
    UPROPERTY(EditAnywhere, Category="Hint", meta=(ClampMin="100", Units="cm"))
    float HintFullDistance = 300.f;
    UPROPERTY(EditAnywhere, Category="Hint", meta=(ClampMin="0", Units="lm"))
    float HintLightLumens = 12000.f;
    UPROPERTY(EditAnywhere, Category="Hint", meta=(ClampMin="0.1"))
    float HintResponse = 5.f;
    // World-fixed horizontal bearing: defaults point away from the hut at the safe site.
    UPROPERTY(EditAnywhere, Category="Hint")
    float HintYaw = 56.3f;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    TArray<FVector> Scattered;
    TArray<FVector> Arranged;
    TArray<double> CodeStarSizes;
    float HintAlpha = 0.f;
    void ApplyHint(float Alpha);
};
