#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NativeHutInteraction.generated.h"

class AStaticMeshActor;
class ANativeFPSCharacter;
class ANativeFPSPlayerController;
class UBoxComponent;
class UMaterialInterface;

// Native base for world interactions. Future pickups, NPCs and stove can reuse it.
UCLASS(Abstract, NotBlueprintable)
class TESTFPS_API ANativeInteractable : public AActor
{
    GENERATED_BODY()
public:
    ANativeInteractable();
    UPROPERTY(EditInstanceOnly, Category="Interaction")
    TObjectPtr<AStaticMeshActor> VisualActor;
    UPROPERTY(EditAnywhere, Category="Interaction")
    TObjectPtr<UMaterialInterface> FocusMaterial;
    virtual bool MatchesHit(const AActor* HitActor) const;
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const PURE_VIRTUAL(ANativeInteractable::GetPrompt, return FString(););
    virtual void Interact(ANativeFPSPlayerController* Player) PURE_VIRTUAL(ANativeInteractable::Interact, );
    virtual void SetFocused(bool bFocused);
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

UCLASS(NotBlueprintable, meta=(DisplayName="Hut Door Interaction"))
class TESTFPS_API ANativeHutDoor : public ANativeInteractable
{
    GENERATED_BODY()
public:
    ANativeHutDoor();
    UPROPERTY(EditInstanceOnly, Category="Door")
    TObjectPtr<AStaticMeshActor> HardwareActor;
    UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="90", ClampMax="110"))
    float OpenDegrees = 100.f;
    UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="0.1"))
    float TravelSeconds = .4f;
    UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="50"))
    float PushSpeed = 240.f;
    // The imported open leaf was 110 cm wide; the closed opening needs overlap at both jambs.
    UPROPERTY(EditAnywhere, Category="Door|Fit", meta=(ClampMin="100", ClampMax="135"))
    float ClosedLeafWidth = 122.f;
    UPROPERTY(EditAnywhere, Category="Door|Fit", meta=(ClampMin="-10", ClampMax="10"))
    float LeafVerticalOffset = -2.5f;
    UPROPERTY(EditInstanceOnly, Category="Door")
    float HingeSideSign = 1.f;
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const override;
    virtual void Interact(ANativeFPSPlayerController* Player) override;
    virtual bool MatchesHit(const AActor* HitActor) const override;
    virtual void SetFocused(bool bFocused) override;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(VisibleAnywhere, Category="Door")
    TObjectPtr<UBoxComponent> DoorBox;
    TWeakObjectPtr<ANativeFPSCharacter> ActivePawn;
    FVector Outward = FVector::ForwardVector;
    float ClosedYaw = 0.f;
    float SwingSign = 1.f;
    float PanelLength = 110.f;
    float CurrentAngle = 0.f;
    float GoalAngle = 0.f;
    bool bReady = false;
    bool IsLocked() const;
    FVector DirectionAt(float Angle) const;
    bool MakeRoom(ANativeFPSCharacter* Pawn, float Angle, float DeltaSeconds);
};

UCLASS(NotBlueprintable, meta=(DisplayName="Hut Ladder Interaction"))
class TESTFPS_API ANativeHutLadder : public ANativeInteractable
{
    GENERATED_BODY()
public:
    ANativeHutLadder();
    UPROPERTY(EditAnywhere, Category="Ladder", meta=(ClampMin="50"))
    float ClimbSpeed = 150.f;
    UPROPERTY(EditAnywhere, Category="Ladder", meta=(ClampMin="50"))
    float AlignSpeed = 250.f;
    UPROPERTY(EditAnywhere, Category="Ladder", meta=(ClampMin="40"))
    float RailOffset = 60.f;
    UPROPERTY(EditAnywhere, Category="Ladder", meta=(ClampMin="100"))
    float TopExitOffset = 205.f;
    UPROPERTY(EditAnywhere, Category="Ladder")
    float BottomFloor = 18.f;
    UPROPERTY(EditAnywhere, Category="Ladder")
    float TopFloor = 320.f;
    virtual FString GetPrompt(const ANativeFPSCharacter* Pawn) const override;
    virtual void Interact(ANativeFPSPlayerController* Player) override;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    // Full ladder hit target: visibility trace only, never a movement obstacle.
    UPROPERTY(VisibleAnywhere, Category="Ladder")
    TObjectPtr<UBoxComponent> FocusBox;
    TWeakObjectPtr<ANativeFPSPlayerController> ActivePlayer;
    TWeakObjectPtr<ANativeFPSCharacter> ActivePawn;
    TArray<FVector> Route;
    int32 Waypoint = 0;
    bool bDescending = false;
    bool bReturning = false;
    bool ClearSegment(ANativeFPSCharacter* Pawn, const FVector& From, const FVector& To, FString& Blocker, bool bGroundLift = false) const;
    bool HasLandingFloor(ANativeFPSCharacter* Pawn, const FVector& Position, bool bUpper) const;
    void RecoverOrFinish(ANativeFPSCharacter* Pawn, ANativeFPSPlayerController* Player);
    bool BuildRoute(ANativeFPSCharacter* Pawn);
    void Finish();
};
