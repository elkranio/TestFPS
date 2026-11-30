#pragma once

#include "CoreMinimal.h"
#include "NativeHutInteraction.h"
#include "NativeStove.generated.h"

class ANativePickup;
class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;

// Door motion is independent of fuel and ignition.
UCLASS(NotBlueprintable, meta=(DisplayName="Hut Stove"))
class TESTFPS_API ANativeStove : public ANativeInteractable
{
    GENERATED_BODY()
public:
    ANativeStove();
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UStaticMeshComponent> Firebox;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UStaticMeshComponent> Frame;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UStaticMeshComponent> FireDoor;
    UPROPERTY(EditAnywhere, Category="Stove", meta=(ClampMin="90", ClampMax="120"))
    float OpenDegrees = 100.f;
    UPROPERTY(EditAnywhere, Category="Stove", meta=(ClampMin="0.1"))
    float TravelSeconds = .35f;
    bool IsFireboxOpen() const;
    bool IsItemUseTarget(const UPrimitiveComponent* Component) const;
    bool HasFirewood() const { return bHasFirewood; }
    bool TryLoadFirewood(const ANativePickup* Item, ANativeFPSPlayerController* Player);
    bool IsBurning() const { return bBurning; }
    bool TryUseMatches(ANativeFPSPlayerController* Player);
    void StartRitualFlame() { bRitualFlame = true; }
    UPROPERTY(EditAnywhere, Category="Stove|Ritual")
    TObjectPtr<UStaticMesh> RitualSphere;
    UPROPERTY(EditAnywhere, Category="Stove|Ritual")
    TObjectPtr<UMaterialInterface> RitualEnergy;
    UPROPERTY(EditAnywhere, Category="Stove|Ritual")
    TObjectPtr<UMaterialInterface> RitualCore;
    UPROPERTY(EditAnywhere, Category="Stove|Ritual")
    TObjectPtr<UMaterialInterface> RitualVoid;
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX")
    TObjectPtr<UStaticMesh> FXPlane;
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX")
    TObjectPtr<UMaterialInterface> FlameMaterial;
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX")
    TObjectPtr<UMaterialInterface> ChimneySmokeMaterial;
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX")
    FVector ChimneyOutlet = FVector(0,0,570);
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX", meta=(ClampMin="0"))
    float FireLightLumens = 450.f;
    UPROPERTY(EditAnywhere, Category="Stove|Fire FX", meta=(ClampMin="0", ClampMax="1"))
    float ChimneySmokeOpacity = .55f;
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const override;
    virtual void Interact(ANativeFPSPlayerController* Player) override;
    virtual void SetFocused(bool bFocused) override;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Stove|Fuel")
    TObjectPtr<UStaticMeshComponent> FuelMain;
    UPROPERTY(VisibleAnywhere, Category="Stove|Fuel")
    TObjectPtr<UStaticMeshComponent> FuelDetail;
    bool bHasFirewood = false;
    bool bBurning = false;
    bool bRitualFlame = false;
    UPROPERTY(VisibleAnywhere, Category="Stove|Fire FX")
    TObjectPtr<UPointLightComponent> FireLight;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Flames;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> FlameMIDs;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> SmokePuffs;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SmokeMIDs;
    float BurnAge = 0.f;
    void StartFireFX();
    void UpdateFireFX(float DeltaSeconds);
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<USceneComponent> Hinge;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UBoxComponent> BodyCollision;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UBoxComponent> FlueCollision;
    UPROPERTY(VisibleAnywhere, Category="Stove")
    TObjectPtr<UBoxComponent> FireboxTarget;
    FVector LocalFront = -FVector::ForwardVector;
    float DoorWidth = 63.f;
    float DoorHalfHeight = 31.f;
    float Angle = 0.f;
    float Goal = 0.f;
    bool bReady = false;
    bool IsSwingClear(float NextAngle) const;
};
