#include "NativeStove.h"
#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "NativePickup.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

ANativeStove::ANativeStove()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    auto SetupMesh = [this](UStaticMeshComponent* Mesh, USceneComponent* Parent)
    {
        Mesh->SetupAttachment(Parent);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
    };
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    SetupMesh(Body, GetRootComponent());
    Firebox = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Firebox"));
    SetupMesh(Firebox, GetRootComponent());
    Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
    SetupMesh(Frame, GetRootComponent());
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("FireDoorHinge"));
    Hinge->SetupAttachment(GetRootComponent());
    FireDoor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FireDoor"));
    SetupMesh(FireDoor, Hinge);
    FuelMain = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FuelMain"));
    SetupMesh(FuelMain, GetRootComponent());
    FuelMain->SetVisibility(false);
    FuelDetail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FuelDetail"));
    SetupMesh(FuelDetail, GetRootComponent());
    FuelDetail->SetVisibility(false);
    FireLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FireLight"));
    FireLight->SetupAttachment(GetRootComponent());
    FireLight->SetMobility(EComponentMobility::Movable);
    FireLight->SetIntensityUnits(ELightUnits::Lumens);
    FireLight->SetIntensity(0.f);
    FireLight->SetAttenuationRadius(420.f);
    FireLight->SetLightColor(FLinearColor(1.f,.37f,.10f));
    FireLight->SetCastShadows(true);
    FireLight->SetVisibility(false);
    BodyCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("StoveCollision"));
    BodyCollision->SetupAttachment(GetRootComponent());
    BodyCollision->SetBoxExtent(FVector(76,76,78));
    BodyCollision->SetRelativeLocation(FVector(0,0,78));
    BodyCollision->SetCollisionProfileName(TEXT("BlockAll"));
    BodyCollision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    BodyCollision->SetGenerateOverlapEvents(false);
    FlueCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("FlueCollision"));
    FlueCollision->SetupAttachment(GetRootComponent());
    FlueCollision->SetBoxExtent(FVector(36,36,171));
    FlueCollision->SetRelativeLocation(FVector(0,0,327));
    FlueCollision->SetCollisionProfileName(TEXT("BlockAll"));
    FlueCollision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    FlueCollision->SetGenerateOverlapEvents(false);
    FireboxTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("FireboxTarget"));
    FireboxTarget->SetupAttachment(GetRootComponent());
    FireboxTarget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FireboxTarget->SetGenerateOverlapEvents(false);
}

void ANativeStove::BeginPlay()
{
    Super::BeginPlay();
    if (!Body->GetStaticMesh() || !FireDoor->GetStaticMesh()) return;
    const auto Bounds = FireDoor->GetStaticMesh()->GetBounds();
    const FVector Center = Bounds.Origin;
    // Imported front axis is cardinal but its sign depends on FBX conversion.
    LocalFront = FMath::Abs(Center.X)>FMath::Abs(Center.Y)
        ? FVector(FMath::Sign(Center.X),0,0) : FVector(0,FMath::Sign(Center.Y),0);
    const FVector Right(-LocalFront.Y,LocalFront.X,0);
    DoorWidth = static_cast<float>(2.0*FVector::DotProduct(Bounds.BoxExtent,Right.GetAbs()));
    DoorHalfHeight = static_cast<float>(Bounds.BoxExtent.Z);
    if (DoorWidth<55.f || DoorWidth>75.f || DoorHalfHeight<25.f || DoorHalfHeight>36.f)
    {
        UE_LOG(LogTemp,Error,TEXT("[Stove] Unexpected leaf bounds: %s"),*Bounds.BoxExtent.ToString());
        return;
    }
    // Use the inner panel plane, not the protruding handle, for the hinge.
    FVector Pivot = Center - Right*(DoorWidth*.5f);
    Pivot -= LocalFront*(FVector::DotProduct(Bounds.BoxExtent,LocalFront.GetAbs())-2.0);
    Hinge->SetRelativeLocation(Pivot);
    FireDoor->SetRelativeLocation(-Pivot);
    // Physical collision on the stove body is intentionally simple. The real
    // cavity is visible and the visibility-only target never blocks a pawn.
    BodyCollision->SetCollisionProfileName(TEXT("BlockAll"));
    BodyCollision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    FlueCollision->SetCollisionProfileName(TEXT("BlockAll"));
    FlueCollision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    auto VisibilityOnly = [](UPrimitiveComponent* Component)
    {
        Component->SetCollisionObjectType(ECC_WorldDynamic);
        Component->SetCollisionResponseToAllChannels(ECR_Ignore);
        Component->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    };
    VisibilityOnly(Body);
    VisibilityOnly(FireDoor);
    FireboxTarget->SetRelativeLocation(LocalFront*73.0+FVector(0,0,81));
    FireboxTarget->SetBoxExtent(LocalFront.GetAbs()*6.0+Right.GetAbs()*32.0+FVector(0,0,32));
    VisibilityOnly(FireboxTarget);
    // The lining floor is 56.1 cm above the actor origin. Keep the bundle
    // behind the front aperture; shared imported item origin is its base.
    const FVector FuelPosition = LocalFront*39.0 + FVector(0,0,57.0);
    FuelMain->SetRelativeLocation(FuelPosition);
    FuelDetail->SetRelativeLocation(FuelPosition);
    FuelMain->SetRelativeScale3D(FVector(.90));
    FuelDetail->SetRelativeScale3D(FVector(.90));
    bHasFirewood = false;
    bBurning = false;
    FireLight->SetRelativeLocation(LocalFront*82.0+FVector(0,0,81));
    FuelMain->SetVisibility(false);
    FuelDetail->SetVisibility(false);
    bReady = true;
}

bool ANativeStove::IsFireboxOpen() const
{
    return bReady && FMath::IsNearlyEqual(Angle,OpenDegrees,.5f);
}

bool ANativeStove::IsItemUseTarget(const UPrimitiveComponent* Component) const
{
    return bReady && Component && (Component == FireboxTarget.Get() ||
        (!IsFireboxOpen() && Component == FireDoor.Get()));
}

bool ANativeStove::TryLoadFirewood(const ANativePickup* Item, ANativeFPSPlayerController* Player)
{
    if (!bReady || !IsValid(Player) || !IsValid(Item) || !Item->IsStored() ||
        Item->ItemKind != EShardItem::Firewood) return false;
    if (!IsFireboxOpen())
    {
        Player->ShowInteractionNotice(TEXT("Open the stove door first."));
        return false;
    }
    if (bHasFirewood)
    {
        Player->ShowInteractionNotice(TEXT("The stove already has firewood."));
        return false;
    }
    if (!Item->MainMesh || !Item->MainMesh->GetStaticMesh())
    {
        Player->ShowInteractionNotice(TEXT("Cannot load firewood."));
        return false;
    }
    auto CopyFuel = [](UStaticMeshComponent* Dest, const UStaticMeshComponent* Source)
    {
        Dest->SetStaticMesh(Source ? Source->GetStaticMesh() : nullptr);
        if (Source)
            for (int32 I=0; I<Source->GetNumMaterials(); ++I)
                Dest->SetMaterial(I, Source->GetMaterial(I));
        Dest->SetVisibility(Dest->GetStaticMesh()!=nullptr);
    };
    CopyFuel(FuelMain,Item->MainMesh.Get());
    CopyFuel(FuelDetail,Item->DetailMesh.Get());
    bHasFirewood = true;
    Player->ShowInteractionNotice(TEXT("Firewood loaded."));
    return true;
}

bool ANativeStove::TryUseMatches(ANativeFPSPlayerController* Player)
{
    if (!bReady || !IsValid(Player)) return false;
    if (!IsFireboxOpen()) Player->ShowInteractionNotice(TEXT("Open the stove door first."));
    else if (!bHasFirewood) Player->ShowInteractionNotice(TEXT("Add firewood first."));
    else if (bBurning) Player->ShowInteractionNotice(TEXT("The fire is already burning."));
    else
    {
        bBurning = true;
        StartFireFX();
        SetActorTickEnabled(true);
        Player->ShowInteractionNotice(TEXT("Fire lit."));
        return true;
    }
    return false;
}

FString ANativeStove::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    return !bReady ? FString() : (Goal>0.f ? TEXT("[E] Close stove") : TEXT("[E] Open stove"));
}

void ANativeStove::Interact(ANativeFPSPlayerController* Player)
{
    if (!bReady || !IsValid(Player)) return;
    Goal = Goal>0.f ? 0.f : OpenDegrees;
    SetActorTickEnabled(true);
}

void ANativeStove::SetFocused(bool bFocused)
{
    // Highlight only the iron door (and its frame while open), not the entire chimney.
    FireDoor->SetOverlayMaterial(bFocused ? FocusMaterial.Get() : nullptr);
    Frame->SetOverlayMaterial(bFocused && Goal>0.f ? FocusMaterial.Get() : nullptr);
}

bool ANativeStove::IsSwingClear(float NextAngle) const
{
    const auto* PC = GetWorld()->GetFirstPlayerController();
    const auto* Pawn = PC ? Cast<ANativeFPSCharacter>(PC->GetPawn()) : nullptr;
    if (!IsValid(Pawn)) return true;
    const auto* Capsule = Pawn->GetCapsuleComponent();
    const FVector Pos = Pawn->GetActorLocation();
    const FVector H = Hinge->GetComponentLocation();
    if (FMath::Abs(Pos.Z-H.Z)>Capsule->GetScaledCapsuleHalfHeight()+DoorHalfHeight) return true;
    const FVector Right(-LocalFront.Y,LocalFront.X,0);
    const FVector Dir = GetActorTransform().TransformVectorNoScale(Right.RotateAngleAxis(-NextAngle,FVector::UpVector));
    const FVector Start(H.X,H.Y,Pos.Z);
    const FVector End = Start+Dir*DoorWidth;
    return FVector::Dist2D(Pos,FMath::ClosestPointOnSegment(Pos,Start,End)) > Capsule->GetScaledCapsuleRadius()+5.f;
}

void ANativeStove::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bReady) { SetActorTickEnabled(false); return; }
    if (bBurning) UpdateFireFX(DeltaSeconds);
    if (FMath::IsNearlyEqual(Angle,Goal,.01f))
    {
        if (!bBurning) SetActorTickEnabled(false);
        return;
    }
    float Remaining = FMath::Min(DeltaSeconds,.1f);
    while (Remaining>KINDA_SMALL_NUMBER)
    {
        const float Step = FMath::Min(Remaining,.01f);
        const float Next = FMath::FInterpConstantTo(Angle,Goal,Step,OpenDegrees/FMath::Max(.1f,TravelSeconds));
        if (!IsSwingClear(Next)) return; // wait for player to clear swing, never trap them
        Angle = Next;
        Hinge->SetRelativeRotation(FRotator(0,-Angle,0));
        if (FMath::IsNearlyEqual(Angle,Goal,.01f)) { if (!bBurning) SetActorTickEnabled(false); return; }
        Remaining -= Step;
    }
}
