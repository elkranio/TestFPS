#include "NativeHutInteraction.h"
#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"

ANativeInteractable::ANativeInteractable()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("InteractionRoot")));
    PrimaryActorTick.bCanEverTick = false;
}

bool ANativeInteractable::MatchesHit(const AActor* HitActor) const
{
    return HitActor && (HitActor == this || HitActor == VisualActor.Get());
}

void ANativeInteractable::SetFocused(bool bFocused)
{
    if (IsValid(VisualActor))
        VisualActor->GetStaticMeshComponent()->SetOverlayMaterial(bFocused ? FocusMaterial.Get() : nullptr);
}

void ANativeInteractable::EndPlay(const EEndPlayReason::Type Reason)
{
    SetFocused(false);
    Super::EndPlay(Reason);
}

ANativeHutDoor::ANativeHutDoor()
{
    PrimaryActorTick.bCanEverTick = true;
    DoorBox = CreateDefaultSubobject<UBoxComponent>(TEXT("DoorCollision"));
    DoorBox->SetupAttachment(GetRootComponent());
    DoorBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DoorBox->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    DoorBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ANativeHutDoor::BeginPlay()
{
    Super::BeginPlay();
    if (!IsValid(VisualActor)) return;
    // Editor setup places the root at the hinge, X pointing outward, Z at leaf center.
    Outward = GetActorForwardVector().GetSafeNormal2D();
    FVector Center, Extent;
    VisualActor->GetActorBounds(false, Center, Extent);
    PanelLength = 2.f * FVector::DotProduct(Extent, Outward.GetAbs());
    const FVector Side = GetActorRightVector();
    // Setup chooses the hinge-side sign using actual imported world geometry.
    // Right vector points to one jamb; the closed leaf must point toward the doorway center.
    const float JambSign = HingeSideSign >= 0.f ? 1.f : -1.f;
    const FVector ClosedDir = -Side * JambSign;
    ClosedYaw = ClosedDir.Rotation().Yaw;
    SwingSign = FMath::FindDeltaAngleDegrees(ClosedYaw, Outward.Rotation().Yaw) >= 0.f ? 1.f : -1.f;
    if (PanelLength < 80.f || PanelLength > 150.f)
    {
        UE_LOG(LogTemp, Error, TEXT("HutDoor: unexpected length %.1f"), PanelLength);
        return;
    }
    // Move original render meshes with the native hinge; collision is a simple box.
    auto AttachVisual = [this](AStaticMeshActor* MeshActor)
    {
        if (!IsValid(MeshActor)) return;
        auto* MeshComp = MeshActor->GetStaticMeshComponent();
        MeshComp->SetMobility(EComponentMobility::Movable);
        MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MeshActor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
    };
    AttachVisual(VisualActor);
    AttachVisual(HardwareActor);
    DoorBox->SetBoxExtent(FVector(PanelLength*.5f, 6.f, Extent.Z));
    DoorBox->SetRelativeLocation(FVector(PanelLength*.5f,0,0));
    CurrentAngle = GoalAngle = OpenDegrees;
    SetActorRotation(DirectionAt(CurrentAngle).Rotation());
    DoorBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    bReady = true;
}

FVector ANativeHutDoor::DirectionAt(float Angle) const
{
    return FRotator(0, ClosedYaw + SwingSign*Angle, 0).Vector();
}

bool ANativeHutDoor::MatchesHit(const AActor* HitActor) const
{
    return bReady && (Super::MatchesHit(HitActor) || (HitActor && HitActor == HardwareActor.Get()));
}

void ANativeHutDoor::SetFocused(bool bFocused)
{
    Super::SetFocused(bFocused);
    if (IsValid(HardwareActor)) HardwareActor->GetStaticMeshComponent()->SetOverlayMaterial(bFocused ? FocusMaterial.Get() : nullptr);
}

FString ANativeHutDoor::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    return bReady ? (GoalAngle > 0.f ? TEXT("[E] Close door") : TEXT("[E] Open door")) : TEXT("");
}

void ANativeHutDoor::Interact(ANativeFPSPlayerController* Player)
{
    if (!bReady || !IsValid(Player)) return;
    ActivePawn = Cast<ANativeFPSCharacter>(Player->GetPawn());
    GoalAngle = GoalAngle > 0.f ? 0.f : OpenDegrees;
}

bool ANativeHutDoor::MakeRoom(ANativeFPSCharacter* Pawn, float Angle, float DeltaSeconds)
{
    if (!IsValid(Pawn)) return true;
    const FVector Pos = Pawn->GetActorLocation();
    const auto* Capsule = Pawn->GetCapsuleComponent();
    if (FMath::Abs(Pos.Z-GetActorLocation().Z) > Capsule->GetScaledCapsuleHalfHeight()+DoorBox->GetScaledBoxExtent().Z) return true;
    const FVector Hinge(GetActorLocation().X, GetActorLocation().Y, Pos.Z);
    const FVector Dir = DirectionAt(Angle);
    const FVector End = Hinge+Dir*PanelLength;
    const float Clearance = Capsule->GetScaledCapsuleRadius()+10.f;
    const FVector Nearest = FMath::ClosestPointOnSegment(Pos,Hinge,End);
    if (FVector::Dist2D(Pos,Nearest) >= Clearance) return true;

    FVector Target = Pos;
    const FVector ClosedDir = DirectionAt(0.f);
    const float Along = FVector::DotProduct(Pos-Hinge,ClosedDir);
    const float Across = FVector::DotProduct(Pos-Hinge,Outward);
    if (GoalAngle == 0.f && Along > -Clearance && Along < PanelLength+Clearance && FMath::Abs(Across)<Clearance)
    {
        // Closing in the doorway: push to the nearest side, not along the leaf into the jamb.
        const float Sign = Across >= 0.f ? 1.f : -1.f;
        Target += Outward*(Sign*(Clearance+3.f)-Across);
    }
    else
    {
        FVector Away = (Pos-Nearest).GetSafeNormal2D();
        if (Away.IsNearlyZero()) Away = FVector(-Dir.Y,Dir.X,0);
        Target = Nearest+Away*(Clearance+3.f);
    }
    const FVector Delta = (Target-Pos).GetClampedToMaxSize(PushSpeed*DeltaSeconds);
    // Only disable our own moving panel during the corrective sweep; walls remain solid.
    DoorBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FHitResult Hit;
    Pawn->SetActorLocation(Pos+Delta,true,&Hit);
    DoorBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    // Do not rotate into the capsule if the push is obstructed or still incomplete.
    return FVector::Dist2D(Pawn->GetActorLocation(), FMath::ClosestPointOnSegment(Pawn->GetActorLocation(),Hinge,End)) >= Clearance;
}

void ANativeHutDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bReady || FMath::IsNearlyEqual(CurrentAngle,GoalAngle,.01f)) return;
    // Substeps limit angular travel per overlap test even at a low frame rate.
    float Remaining = FMath::Min(DeltaSeconds,.1f);
    while (Remaining > KINDA_SMALL_NUMBER)
    {
        const float Step = FMath::Min(Remaining,.01f);
        const float Next = FMath::FInterpConstantTo(CurrentAngle,GoalAngle,Step,OpenDegrees/FMath::Max(.1f,TravelSeconds));
        if (!MakeRoom(ActivePawn.Get(),Next,Step)) break;
        CurrentAngle = Next;
        SetActorRotation(DirectionAt(CurrentAngle).Rotation());
        Remaining -= Step;
    }
}

ANativeHutLadder::ANativeHutLadder()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

FString ANativeHutLadder::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    if (!IsValid(Pawn) || !IsValid(VisualActor) || ActivePlayer.IsValid()) return TEXT("");
    return Pawn->GetActorLocation().Z > GetActorLocation().Z + (BottomFloor+TopFloor)*.5f+Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
        ? TEXT("[E] Descend") : TEXT("[E] Climb");
}

bool ANativeHutLadder::ClearSegment(ANativeFPSCharacter* Pawn, const FVector& From, const FVector& To) const
{
    if (From.Equals(To,.1f)) return true;
    const auto* Capsule = Pawn->GetCapsuleComponent();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HutLadderPath),false,Pawn);
    return !GetWorld()->SweepTestByChannel(From,To,FQuat::Identity,ECC_Pawn,Shape,Params);
}

bool ANativeHutLadder::BuildRoute(ANativeFPSCharacter* Pawn)
{
    const FVector Base = GetActorLocation();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const FVector Side = GetActorRightVector().GetSafeNormal2D();
    const float Half = Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Lower = Base.Z+BottomFloor+Half+3.f;
    const float Upper = Base.Z+TopFloor+Half+3.f;
    FVector Low = Base+Forward*RailOffset; Low.Z = Lower;
    FVector High = Low; High.Z = Upper;
    FVector Exit = Base+Forward*TopExitOffset; Exit.Z = Upper;
    const FVector Start = Pawn->GetActorLocation();
    bDescending = Start.Z>(Lower+Upper)*.5f;
    const FVector Entry = bDescending ? Exit : Low;
    FVector Lifted = Start; Lifted.Z = Entry.Z;
    TArray<TArray<FVector>> Candidates;
    Candidates.Add({Lifted,Entry});
    // Try either side of the rails when approached from the back.
    for (const float Sign : {-1.f,1.f})
    {
        const float Bypass = 105.f;
        FVector A = Base+Side*Sign*Bypass-Forward*70.f; A.Z = Entry.Z;
        FVector B = Entry+Side*Sign*Bypass;
        Candidates.Add({Lifted,A,B,Entry});
        Candidates.Add({Lifted,B,Entry});
    }
    float Best = TNumericLimits<float>::Max();
    Route.Reset();
    for (auto& Candidate : Candidates)
    {
        if (bDescending) { Candidate.Add(High); Candidate.Add(Low); }
        else { Candidate.Add(High); Candidate.Add(Exit); }
        FVector Prev = Start;
        float Length = 0.f;
        bool bClear = true;
        for (const FVector& Point : Candidate)
        {
            if (!ClearSegment(Pawn,Prev,Point)) { bClear = false; break; }
            Length += FVector::Distance(Prev,Point); Prev = Point;
        }
        if (bClear && Length < Best) { Best = Length; Route = Candidate; }
    }
    return Route.Num()>0;
}

void ANativeHutLadder::Interact(ANativeFPSPlayerController* Player)
{
    if (!IsValid(Player) || ActivePlayer.IsValid()) return;
    auto* Pawn = Cast<ANativeFPSCharacter>(Player->GetPawn());
    if (!IsValid(Pawn) || !Pawn->GetCharacterMovement()->IsMovingOnGround()) return;
    if (!BuildRoute(Pawn))
    {
        Player->ShowInteractionNotice(TEXT("Ladder path blocked"));
        return;
    }
    ActivePlayer = Player; ActivePawn = Pawn; Waypoint = 0;
    Pawn->SetSprinting(false); Pawn->StopJumping();
    Pawn->GetCharacterMovement()->StopMovementImmediately();
    Pawn->GetCharacterMovement()->DisableMovement();
    Player->SetTraversalLocked(true);
    SetActorTickEnabled(true);
}

void ANativeHutLadder::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Pawn = ActivePawn.Get(); auto* Player = ActivePlayer.Get();
    if (!IsValid(Pawn) || !IsValid(Player) || Waypoint >= Route.Num()) { Finish(); return; }
    const FVector Pos = Pawn->GetActorLocation();
    const FVector Target = Route[Waypoint];
    const FVector Delta = Target-Pos;
    const bool bVertical = FMath::Abs(Delta.Z)>10.f && Delta.Size2D()<2.f;
    const float Speed = bVertical ? ClimbSpeed : AlignSpeed;
    const FVector Next = FMath::VInterpConstantTo(Pos,Target,DeltaSeconds,Speed);
    const FRotator Facing(bVertical ? (bDescending?-10.f:10.f):0.f,(-GetActorForwardVector()).Rotation().Yaw,0.f);
    Player->SetControlRotation(FMath::RInterpTo(Player->GetControlRotation(),Facing,DeltaSeconds,7.f));
    FHitResult Hit;
    Pawn->SetActorLocation(Next,true,&Hit);
    if (Hit.bBlockingHit && !Pawn->GetActorLocation().Equals(Next,1.f))
    {
        Player->ShowInteractionNotice(TEXT("Ladder path blocked")); Finish(); return;
    }
    if (Pawn->GetActorLocation().Equals(Target,.5f))
    {
        ++Waypoint;
        if (Waypoint>=Route.Num()) Finish();
    }
}

void ANativeHutLadder::Finish()
{
    if (auto* Pawn = ActivePawn.Get())
    {
        Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Pawn->GetCharacterMovement()->StopMovementImmediately();
    }
    if (auto* Player = ActivePlayer.Get()) Player->SetTraversalLocked(false);
    ActivePawn.Reset(); ActivePlayer.Reset(); Route.Reset();
    SetActorTickEnabled(false);
}

void ANativeHutLadder::EndPlay(const EEndPlayReason::Type Reason)
{
    Finish(); Super::EndPlay(Reason);
}
