#include "NativePickup.h"
#include "NativeFPSPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"

ANativePickup::ANativePickup()
{
    auto SetupMesh = [this](UStaticMeshComponent* Mesh)
    {
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
    };
    MainMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MainMesh"));
    DetailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DetailMesh"));
    SetupMesh(MainMesh);
    SetupMesh(DetailMesh);
    PickupVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("PickupVolume"));
    PickupVolume->SetupAttachment(GetRootComponent());
    PickupVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    PickupVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    PickupVolume->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    PickupVolume->SetGenerateOverlapEvents(false);
}

void ANativePickup::BeginPlay()
{
    Super::BeginPlay();
    // Bounds deliberately include a small targeting margin. Mesh origin is at its base.
    const FVector Extent = ItemKind == EShardItem::Axe ? FVector(18,18,41) :
        (ItemKind == EShardItem::Firewood ? FVector(24,23,15) :
        (ItemKind == EShardItem::Crystal ? FVector(13,13,15) :
        (ItemKind == EShardItem::Rifle ? FVector(68,18,16) :
        (ItemKind == EShardItem::Pistol ? FVector(28,14,11) : FVector(8,8,6)))));
    PickupVolume->SetBoxExtent(Extent);
    PickupVolume->SetRelativeLocation(FVector(0,0,Extent.Z));
}

FString ANativePickup::GetItemName() const
{
    switch (ItemKind)
    {
    case EShardItem::Axe: return TEXT("Axe");
    case EShardItem::Matches: return TEXT("Matches");
    case EShardItem::Firewood: return TEXT("Firewood");
    case EShardItem::Crystal: return TEXT("Crystal");
    case EShardItem::Pistol: return TEXT("Pistol");
    case EShardItem::Rifle: return TEXT("Rifle");
    default: return TEXT("Item");
    }
}

FString ANativePickup::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    return bStored ? FString() : FString::Printf(TEXT("[E] Pick up %s"),*GetItemName());
}

void ANativePickup::Interact(ANativeFPSPlayerController* Player)
{
    if (!bStored && IsValid(Player)) Player->TryPickup(this);
}

void ANativePickup::SetFocused(bool bFocused)
{
    MainMesh->SetOverlayMaterial(bFocused && !bStored ? FocusMaterial.Get() : nullptr);
    DetailMesh->SetOverlayMaterial(bFocused && !bStored ? FocusMaterial.Get() : nullptr);
}

void ANativePickup::Store()
{
    SetFocused(false);
    bStored = true;
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
}

bool ANativePickup::TryPlace(const APawn* Pawn, float Yaw)
{
    if (!bStored || !IsValid(Pawn) || !GetWorld()) return false;
    const FVector Start = Pawn->GetActorLocation();
    const FVector Forward = FRotator(0,Yaw,0).Vector();
    const FVector Extent = PickupVolume->GetUnscaledBoxExtent();
    // Keep the imported world orientation; the axe stays upright and the matchbox flat.
    const FQuat Rotation = GetActorQuat();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ItemDrop),false,Pawn);
    Params.AddIgnoredActor(this);
    for (const float Distance : {100.f, 125.f, 80.f})
    {
        const FVector Candidate = Start+Forward*Distance;
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByChannel(Hit,Start,Candidate,ECC_Visibility,Params)) continue;
        // Never drop through an attic hatch to the storey below or on a steep surface.
        if (!GetWorld()->LineTraceSingleByChannel(Hit,Candidate+FVector(0,0,20),
            Candidate-FVector(0,0,180),ECC_Visibility,Params) || Hit.ImpactNormal.Z < .8f) continue;
        const FVector Base = Hit.ImpactPoint+FVector(0,0,2.f);
        const FVector Center = Base+FVector(0,0,Extent.Z);
        if (GetWorld()->OverlapBlockingTestByChannel(Center,Rotation,ECC_Visibility,
            FCollisionShape::MakeBox(Extent),Params)) continue;
        // Also reject non-solid interactable volumes as support (e.g. another pickup).
        if (Cast<ANativePickup>(Hit.GetActor()) || !Hit.GetComponent() ||
            Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block) continue;
        SetActorLocation(Base);
        bStored = false;
        SetActorHiddenInGame(false);
        SetActorEnableCollision(true);
        return true;
    }
    return false;
}
