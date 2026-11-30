#include "NativeChoppableTree.h"
#include "NativeFPSPlayerController.h"
#include "NativePickup.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

ANativeChoppableTree::ANativeChoppableTree()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("TreeRoot")));
    VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ShakeRoot"));
    VisualRoot->SetupAttachment(GetRootComponent());
    auto Setup = [](UStaticMeshComponent* Part, USceneComponent* Parent)
    {
        Part->SetupAttachment(Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
    };
    Trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk")); Setup(Trunk,VisualRoot);
    Crown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crown")); Setup(Crown,VisualRoot);
    Stump = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stump")); Setup(Stump,GetRootComponent());
    Stump->SetVisibility(false);
    TrunkCollision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("TrunkCollision"));
    TrunkCollision->SetupAttachment(GetRootComponent());
    TrunkCollision->InitCapsuleSize(25.f,145.f);
    TrunkCollision->SetRelativeLocation(FVector(0,0,145));
    TrunkCollision->SetCollisionProfileName(TEXT("BlockAll"));
    TrunkCollision->SetGenerateOverlapEvents(false);
}

void ANativeChoppableTree::BeginPlay()
{
    Super::BeginPlay();
    Stump->SetVisibility(false);
}

FVector ANativeChoppableTree::GetResourceLocation() const
{
    const ANativePickup* Wood = DroppedWood.Get();
    return IsValid(Wood) && !Wood->IsStored() ? Wood->GetActorLocation() : GetActorLocation();
}

bool ANativeChoppableTree::SpawnFirewood(ANativeFPSPlayerController* Player)
{
    UWorld* World = GetWorld();
    if (!World || !FirewoodMesh || !FirewoodEndsMesh) return false;
    // Place on level ground beside the stump, away from the attacking pawn.
    FVector Away = Player && Player->GetPawn() ? (GetActorLocation()-Player->GetPawn()->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
    if (Away.IsNearlyZero()) Away = FVector::ForwardVector;
    const FTransform SpawnTransform(FRotator(0,Away.Rotation().Yaw,0),GetActorLocation()+Away*90.f+FVector(0,0,2));
    auto* Wood = World->SpawnActorDeferred<ANativePickup>(ANativePickup::StaticClass(),SpawnTransform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Wood)) return false;
    Wood->ItemKind = EShardItem::Firewood;
    Wood->MainMesh->SetStaticMesh(FirewoodMesh);
    Wood->DetailMesh->SetStaticMesh(FirewoodEndsMesh);
    Wood->FocusMaterial = PickupFocusMaterial;
    UGameplayStatics::FinishSpawningActor(Wood,SpawnTransform);
    if (!IsValid(Wood)) return false;
    DroppedWood = Wood;
    return true;
}

void ANativeChoppableTree::ReceiveAxeHit(ANativeFPSPlayerController* Player)
{
    if (bChopped || !bCanBeChopped || !IsValid(Player)) return;
    const int32 Required = FMath::Max(1,HitsToChop);
    if (Hits+1 >= Required)
    {
        if (!SpawnFirewood(Player))
        {
            UE_LOG(LogTemp,Error,TEXT("[Tree] Firewood spawn failed; tree retained"));
            return;
        }
        ++Hits;
        bChopped = true;
        SetActorTickEnabled(false);
        VisualRoot->SetRelativeRotation(FRotator::ZeroRotator);
        Trunk->SetVisibility(false);
        Crown->SetVisibility(false);
        Stump->SetVisibility(true);
        TrunkCollision->SetCapsuleSize(24.f,26.f);
        TrunkCollision->SetRelativeLocation(FVector(0,0,26));
        Player->ShowInteractionNotice(TEXT("Tree chopped"));
        return;
    }
    ++Hits;
    ShakeAge = 0.f;
    SetActorTickEnabled(true);
    Player->ShowInteractionNotice(FString::Printf(TEXT("Chop tree: %d/%d"),Hits,Required));
}

void ANativeChoppableTree::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ShakeAge += DeltaSeconds;
    const float Fade = FMath::Max(0.f,1.f-ShakeAge/.30f);
    VisualRoot->SetRelativeRotation(FRotator(1.8f*Fade*FMath::Sin(ShakeAge*43.f),0,0));
    if (Fade<=0.f) SetActorTickEnabled(false);
}
