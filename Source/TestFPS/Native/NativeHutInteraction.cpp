#include "NativeHutInteraction.h"
#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "NativeShardGameState.h"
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
    // Stretch the leaf along its open direction about the hinge, not its mesh origin.
    // Both imported meshes share the same origin; transform the hardware identically.
    const float FitScale = FMath::Clamp(ClosedLeafWidth,100.f,135.f)/PanelLength;
    PanelLength *= FitScale;
    // Move original render meshes with the native hinge; collision is a simple box.
    auto AttachVisual = [this, FitScale](AStaticMeshActor* MeshActor)
    {
        if (!IsValid(MeshActor)) return;
        auto* MeshComp = MeshActor->GetStaticMeshComponent();
        MeshComp->SetMobility(EComponentMobility::Movable);
        MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        MeshActor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
        auto* MeshRoot = MeshActor->GetRootComponent();
        FVector RelativePosition = MeshRoot->GetRelativeLocation();
        RelativePosition.X *= FitScale;
        RelativePosition.Z += LeafVerticalOffset;
        // FBX actors can be mirrored/rotated by 90 or 180 degrees. Find the mesh axis
        // that is aligned with the hinge's local X rather than assuming mesh X.
        const FVector AlongMesh = MeshRoot->GetRelativeTransform().GetRotation()
            .UnrotateVector(FVector::ForwardVector).GetAbs();
        FVector RelativeScale = MeshRoot->GetRelativeScale3D();
        if (AlongMesh.X >= AlongMesh.Y) RelativeScale.X *= FitScale;
        else RelativeScale.Y *= FitScale;
        MeshRoot->SetRelativeLocation(RelativePosition);
        MeshRoot->SetRelativeScale3D(RelativeScale);
    };
    AttachVisual(VisualActor);
    AttachVisual(HardwareActor);
    DoorBox->SetBoxExtent(FVector(PanelLength*.5f, 6.f, Extent.Z));
    DoorBox->SetRelativeLocation(FVector(PanelLength*.5f,0,LeafVerticalOffset));
    CurrentAngle = GoalAngle = IsLocked() ? 0.f : OpenDegrees;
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

bool ANativeHutDoor::IsLocked() const
{
    const UWorld* World = GetWorld();
    const auto* State = World ? World->GetGameState<ANativeShardGameState>() : nullptr;
    return State && State->IsShardSession() && State->GetQuest().GetPhase() == EShardQuestPhase::FindHelp;
}

FString ANativeHutDoor::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    if (bReady && IsLocked()) return TEXT("[E] Locked");
    return bReady ? (GoalAngle > 0.f ? TEXT("[E] Close door") : TEXT("[E] Open door")) : TEXT("");
}

void ANativeHutDoor::Interact(ANativeFPSPlayerController* Player)
{
    if (!bReady || !IsValid(Player)) return;
    if (IsLocked()) { Player->ShowInteractionNotice(TEXT("The door is locked")); return; }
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
    FocusBox = CreateDefaultSubobject<UBoxComponent>(TEXT("LadderFocusVolume"));
    FocusBox->SetupAttachment(GetRootComponent());
    FocusBox->SetBoxExtent(FVector(16.f,50.f,180.f));
    FocusBox->SetRelativeLocation(FVector(0,0,197.f));
    FocusBox->SetCollisionObjectType(ECC_WorldDynamic);
    FocusBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    FocusBox->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    FocusBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    FocusBox->SetGenerateOverlapEvents(false);
    FocusBox->SetHiddenInGame(true);
}

void ANativeHutLadder::BeginPlay()
{
    Super::BeginPlay();
    if (!IsValid(VisualActor))
    {
        FocusBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return;
    }
    FVector Center, Extent;
    VisualActor->GetActorBounds(false,Center,Extent);
    FocusBox->SetWorldLocation(Center);
    FocusBox->SetBoxExtent(FVector(
        FMath::Max(16.f,static_cast<float>(FVector::DotProduct(Extent,GetActorForwardVector().GetAbs()))+4.f),
        FVector::DotProduct(Extent,GetActorRightVector().GetAbs())+5.f,
        Extent.Z+8.f));
    // Reassert after loading existing map instances. Not a physical blocker.
    FocusBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    FocusBox->SetCollisionResponseToAllChannels(ECR_Ignore);
    FocusBox->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
}

FString ANativeHutLadder::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    if (!IsValid(Pawn) || !IsValid(VisualActor) || ActivePlayer.IsValid()) return TEXT("");
    return Pawn->GetActorLocation().Z > GetActorLocation().Z + (BottomFloor+TopFloor)*.5f+Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
        ? TEXT("[E] Descend") : TEXT("[E] Climb");
}

bool ANativeHutLadder::ClearSegment(ANativeFPSCharacter* Pawn, const FVector& From, const FVector& To, FString& Blocker, bool bGroundLift) const
{
    if (From.Equals(To,.1f)) return true;
    const auto* Capsule = Pawn->GetCapsuleComponent();
    // Only the initial lift off the floor tolerates grounded contact. Every
    // subsequent segment must fit the actual capsule, including roof clearance.
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float Half = FMath::Max(Radius,Capsule->GetScaledCapsuleHalfHeight()-(bGroundLift ? 2.f : 0.f));
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius,Half);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HutLadderPath),false,Pawn);
    Params.AddIgnoredActor(this); // the visibility-only focus volume is not geometry
    FHitResult Hit;
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    if (!GetWorld()->SweepSingleByChannel(Hit,From,To,FQuat::Identity,Capsule->GetCollisionObjectType(),Shape,Params,Responses)) return true;
    Blocker = FString::Printf(TEXT("%s / %s at %s (start overlap=%d, from %s to %s)"),
        *GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToCompactString(),
        Hit.bStartPenetrating?1:0,*From.ToCompactString(),*To.ToCompactString());
    return false;
}

bool ANativeHutLadder::HasLandingFloor(ANativeFPSCharacter* Pawn, const FVector& Position, bool bUpper) const
{
    const auto* Capsule = Pawn->GetCapsuleComponent();
    const float FloorZ = GetActorLocation().Z+(bUpper ? TopFloor : BottomFloor);
    const float FeetZ = Position.Z-Capsule->GetScaledCapsuleHalfHeight();
    if (FMath::Abs(FeetZ-FloorZ)>12.f) return false;
    // Require the center AND four points inside the footprint to be supported
    // at the intended storey. A tiny sphere tolerates seams between planks.
    const float Margin = Capsule->GetScaledCapsuleRadius()*.7f;
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D()*Margin;
    const FVector Side = GetActorRightVector().GetSafeNormal2D()*Margin;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HutLadderLanding),false,Pawn);
    Params.AddIgnoredActor(this);
    if (IsValid(VisualActor)) Params.AddIgnoredActor(VisualActor);
    const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
    for (const FVector& Offset : {FVector::ZeroVector,Forward,-Forward,Side,-Side})
    {
        FVector Above = Position+Offset; Above.Z=FloorZ+12.f;
        FVector Below = Above; Below.Z=FloorZ-12.f;
        FHitResult Hit;
        if (!GetWorld()->SweepSingleByChannel(Hit,Above,Below,FQuat::Identity,
            Capsule->GetCollisionObjectType(),FCollisionShape::MakeSphere(2.f),Params,Responses)
            || Hit.bStartPenetrating || Hit.ImpactNormal.Z<.7f || FMath::Abs(Hit.ImpactPoint.Z-FloorZ)>8.f)
            return false;
    }
    return true;
}

bool ANativeHutLadder::BuildRoute(ANativeFPSCharacter* Pawn)
{
    const FVector Base = GetActorLocation();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const FVector Side = GetActorRightVector().GetSafeNormal2D();
    const float Half = Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Lower = Base.Z+BottomFloor+Half+6.f;
    const float Upper = Base.Z+TopFloor+Half+6.f;
    const FVector Start = Pawn->GetActorLocation();
    bDescending = Start.Z>(Lower+Upper)*.5f;
    const FVector Lifted(Start.X,Start.Y,bDescending?Upper:Lower);
    float Best = TNumericLimits<float>::Max();
    FString FirstBlock, LastBlock;
    int32 Attempts = 0;
    Route.Reset();
    // Prefer the centered climbing line, even if an offset route is shorter.
    // Try side exits at each offset before falling back to an off-center line.
    for (const float Offset : {0.f,-25.f,25.f,-35.f,35.f})
    {
        FVector Low = Base+Forward*RailOffset+Side*Offset; Low.Z = Lower;
        FVector High = Low; High.Z = Upper;
        TArray<FVector> Exits;
        Exits.Add(Base+Forward*TopExitOffset+Side*Offset);
        // Try progressively deeper landings, including toward the roof ridge.
        // Never choose an endpoint that is still over the hatch.
        for (const float Distance : {135.f,150.f,165.f,180.f})
        {
            Exits.Add(Base+Forward*RailOffset+Side*Distance);
            Exits.Add(Base+Forward*RailOffset-Side*Distance);
        }
        Exits.Add(Base+Forward*(TopExitOffset+25.f)+Side*Offset);
        Exits.Add(Base+Forward*(TopExitOffset+50.f)+Side*Offset);
        for (FVector Exit : Exits)
        {
            Exit.Z = Upper;
            if (!HasLandingFloor(Pawn,Exit,true))
            {
                LastBlock = FString::Printf(TEXT("no safe loft floor at %s"),*Exit.ToCompactString());
                if (FirstBlock.IsEmpty()) FirstBlock = LastBlock;
                continue;
            }
            if (!HasLandingFloor(Pawn,Low,false)) continue;
            const FVector Entry = bDescending ? Exit : Low;
            TArray<TArray<FVector>> Candidates;
            Candidates.Add({Lifted,Entry});
            if (!bDescending)
            {
                // Walk around the back of either rail rather than through it.
                for (const float Sign : {-1.f,1.f})
                {
                    const float Bypass = 105.f;
                    FVector A = Base+Side*Sign*Bypass-Forward*70.f; A.Z = Lower;
                    FVector B = Base+Side*Sign*Bypass+Forward*RailOffset; B.Z = Lower;
                    Candidates.Add({Lifted,A,B,Entry});
                    Candidates.Add({Lifted,B,Entry});
                }
            }
            for (auto& Candidate : Candidates)
            {
                if (bDescending) { Candidate.Add(High); Candidate.Add(Low); }
                else { Candidate.Add(High); Candidate.Add(Exit); }
                FVector Prev = Start;
                float Length = 0.f;
                bool bClear = true;
                ++Attempts;
                for (const FVector& Point : Candidate)
                {
                    if (!ClearSegment(Pawn,Prev,Point,LastBlock,Prev.Equals(Start,.1f) && Point.Equals(Lifted,.1f)))
                    {
                        if (FirstBlock.IsEmpty()) FirstBlock = LastBlock;
                        bClear = false; break;
                    }
                    Length += FVector::Distance(Prev,Point); Prev = Point;
                }
                if (bClear && Length < Best) { Best = Length; Route = Candidate; }
            }
        }
        if (!Route.IsEmpty()) break; // offsets are fallback, not a shortcut
    }
    if (Route.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("[HutLadder] no route after %d attempts. First: %s; Last: %s"),Attempts,*FirstBlock,*LastBlock);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("[HutLadder] %s: %d waypoints, %.0f cm, landing %s"),bDescending?TEXT("descend"):TEXT("climb"),Route.Num(),Best,*Route.Last().ToCompactString());
    return true;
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
    ActivePlayer = Player; ActivePawn = Pawn; Waypoint = 0; bReturning = false;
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
    // Look at the middle of the rails even on a fallback lateral route.
    float FacingYaw = (-GetActorForwardVector()).Rotation().Yaw;
    if (bVertical && IsValid(VisualActor))
    {
        FVector RailCenter, RailExtent;
        VisualActor->GetActorBounds(false, RailCenter, RailExtent);
        const FVector ToRails = (RailCenter - Pos).GetSafeNormal2D();
        if (!ToRails.IsNearlyZero()) FacingYaw = ToRails.Rotation().Yaw;
    }
    const FRotator Facing(bVertical ? (bDescending?-10.f:10.f):0.f,FacingYaw,0.f);
    Player->SetControlRotation(FMath::RInterpTo(Player->GetControlRotation(),Facing,DeltaSeconds,7.f));
    FHitResult Hit;
    Pawn->SetActorLocation(Next,true,&Hit);
    if (Hit.bBlockingHit && !Pawn->GetActorLocation().Equals(Target,.5f))
    {
        UE_LOG(LogTemp, Warning, TEXT("[HutLadder] traversal blocked at waypoint %d by %s / %s, start overlap=%d, target=%s"),
            Waypoint,*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),Hit.bStartPenetrating?1:0,*Target.ToCompactString());
        RecoverOrFinish(Pawn,Player); return;
    }
    if (Pawn->GetActorLocation().Equals(Target,.5f))
    {
        ++Waypoint;
        if (Waypoint>=Route.Num())
        {
            const bool bUpperLanding = bReturning ? bDescending : !bDescending;
            if (!HasLandingFloor(Pawn,Pawn->GetActorLocation(),bUpperLanding))
            {
                UE_LOG(LogTemp, Warning, TEXT("[HutLadder] landing lost at %s"),*Pawn->GetActorLocation().ToCompactString());
                RecoverOrFinish(Pawn,Player);
                return;
            }
            UE_LOG(LogTemp, Display, TEXT("[HutLadder] %s on %s floor at %s"),bReturning?TEXT("returned"):TEXT("landed"),bUpperLanding?TEXT("upper"):TEXT("lower"),*Pawn->GetActorLocation().ToCompactString());
            Finish();
        }
    }
}

void ANativeHutLadder::RecoverOrFinish(ANativeFPSCharacter* Pawn, ANativeFPSPlayerController* Player)
{
    // Do not release control over the hatch after a blocked exit. Retrace
    // already reached waypoints back to the original storey with sweeps on.
    if (!bReturning && Waypoint>0 && !Route.IsEmpty())
    {
        TArray<FVector> ReturnRoute;
        for (int32 Index=FMath::Min(Waypoint-1,Route.Num()-1); Index>=0; --Index)
            ReturnRoute.Add(Route[Index]);
        Route=MoveTemp(ReturnRoute);
        Waypoint=0;
        bReturning=true;
        Player->ShowInteractionNotice(TEXT("Ladder blocked - returning"));
        return;
    }
    // Emergency escape: do not permanently lock the player if even the
    // previously traversed path has become obstructed.
    UE_LOG(LogTemp, Warning, TEXT("[HutLadder] recovery unavailable at %s"),*Pawn->GetActorLocation().ToCompactString());
    Player->ShowInteractionNotice(TEXT("Ladder path blocked"));
    Finish();
}

void ANativeHutLadder::Finish()
{
    if (auto* Pawn = ActivePawn.Get())
    {
        auto* Movement = Pawn->GetCharacterMovement();
        Movement->StopMovementImmediately();
        // On a verified landing, restore normal walking; otherwise falling
        // is the emergency escape (including actor destruction/EndPlay).
        const FVector Position = Pawn->GetActorLocation();
        const bool bUpper = Position.Z > GetActorLocation().Z+(BottomFloor+TopFloor)*.5f+Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        Movement->SetMovementMode(HasLandingFloor(Pawn,Position,bUpper) ? MOVE_Walking : MOVE_Falling);
    }
    if (auto* Player = ActivePlayer.Get()) Player->SetTraversalLocked(false);
    ActivePawn.Reset(); ActivePlayer.Reset(); Route.Reset();
    SetActorTickEnabled(false);
}

void ANativeHutLadder::EndPlay(const EEndPlayReason::Type Reason)
{
    Finish(); Super::EndPlay(Reason);
}
