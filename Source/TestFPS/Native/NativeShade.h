#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeShade.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UBoxComponent;

// Existing visual NPC; a query-only box makes the whole silhouette interactable.
UCLASS(NotBlueprintable, meta=(DisplayName="Shade NPC"))
class TESTFPS_API ANativeShade : public AActor
{
    GENERATED_BODY()
public:
    ANativeShade();
    FVector GetDialogueLookTarget() const;
    UPROPERTY(VisibleAnywhere, Category="Shade")
    TObjectPtr<UStaticMeshComponent> Robe;
    UPROPERTY(VisibleAnywhere, Category="Shade")
    TObjectPtr<UStaticMeshComponent> Face;
    UPROPERTY(VisibleAnywhere, Category="Shade")
    TObjectPtr<UStaticMeshComponent> Eyes;
    UPROPERTY(EditAnywhere, Category="Shade|Motion", meta=(ClampMin="0"))
    float BobAmplitude = 7.f;
    UPROPERTY(EditAnywhere, Category="Shade|Motion", meta=(ClampMin="0"))
    float BobFrequency = .40f;
    UPROPERTY(EditAnywhere, Category="Shade|Motion", meta=(ClampMin="0"))
    float TurnRange = 650.f;
    UPROPERTY(EditAnywhere, Category="Shade|Motion", meta=(ClampMin="0"))
    float TurnSpeed = 2.f;
    UPROPERTY(EditAnywhere, Category="Shade|FX")
    TObjectPtr<UStaticMesh> SmokeMesh;
    UPROPERTY(EditAnywhere, Category="Shade|FX")
    TObjectPtr<UMaterialInterface> SmokeMaterial;
    UPROPERTY(EditAnywhere, Category="Shade|FX", meta=(ClampMin="0", ClampMax="1"))
    float SmokeOpacity = .6f;
    UPROPERTY(EditAnywhere, Category="Shade|FX", meta=(ClampMin="0"))
    float EyeIntensity = 3.f;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Shade")
    TObjectPtr<USceneComponent> VisualRoot;
    UPROPERTY(VisibleAnywhere, Category="Shade|Interaction")
    TObjectPtr<UBoxComponent> TalkVolume;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> EyeMID;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Puffs;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> PuffMaterials;
    float Age = 0.f;
    float ModelForwardYaw = 180.f;
};
