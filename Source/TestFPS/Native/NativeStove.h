#pragma once

#include "CoreMinimal.h"
#include "NativeHutInteraction.h"
#include "NativeStove.generated.h"

class ANativePickup;
class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;

// Door motion is independent of the fuel state. Ignition follows in UE-04C.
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
    void TryUseMatches(ANativeFPSPlayerController* Player);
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
