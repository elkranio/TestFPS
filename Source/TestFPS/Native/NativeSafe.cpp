#include "NativeSafe.h"
#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "NativePickup.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

ANativeSafe::ANativeSafe()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    // Local +X is the front, +Y is the viewer's left. Bottom of safe is Z=0.
    auto Part = [this](const FName Name, USceneComponent* Parent, UStaticMesh* Shape,
        const FVector& Location, const FVector& Dimensions, const FName MaterialTag, bool bSolid)
    {
        auto* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Shape);
        Component->SetRelativeLocation(Location);
        Component->SetRelativeScale3D(Dimensions/100.0);
        Component->ComponentTags.Add(MaterialTag);
        Component->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
        Component->SetGenerateOverlapEvents(false);
        return Component;
    };
    USceneComponent* Root = GetRootComponent();
    Part(TEXT("SafeBack"),Root,Cube.Object,FVector(-37,0,43),FVector(8,88,86),TEXT("SafeSteel"),true);
    Part(TEXT("SafeLeft"),Root,Cube.Object,FVector(3,40,43),FVector(72,8,86),TEXT("SafeSteel"),true);
    Part(TEXT("SafeRight"),Root,Cube.Object,FVector(3,-40,43),FVector(72,8,86),TEXT("SafeSteel"),true);
    Part(TEXT("SafeTop"),Root,Cube.Object,FVector(3,0,82),FVector(72,72,8),TEXT("SafeSteel"),true);
    Part(TEXT("SafeFloor"),Root,Cube.Object,FVector(3,0,5),FVector(72,72,10),TEXT("SafeSteel"),true);
    // A rim gives the front a readable silhouette and hides wheel backs.
    Part(TEXT("TopRim"),Root,Cube.Object,FVector(39,0,81),FVector(4,88,10),TEXT("SafeTrim"),false);
    Part(TEXT("BottomRim"),Root,Cube.Object,FVector(39,0,5),FVector(4,88,10),TEXT("SafeTrim"),false);
    Part(TEXT("LeftRim"),Root,Cube.Object,FVector(39,40,43),FVector(4,8,70),TEXT("SafeTrim"),false);
    Part(TEXT("RightRim"),Root,Cube.Object,FVector(39,-40,43),FVector(4,8,70),TEXT("SafeTrim"),false);
    DoorHinge = CreateDefaultSubobject<USceneComponent>(TEXT("SafeHinge"));
    DoorHinge->SetupAttachment(Root);
    DoorHinge->SetRelativeLocation(FVector(42,39,0));
    DoorLeaf = Part(TEXT("SafeDoor"),DoorHinge,Cube.Object,FVector(0,-39,43),FVector(8,76,70),TEXT("SafeDoor"),false);
    // Door is trace-blocking but does not push a player during the opening animation.
    DoorLeaf->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    DoorLeaf->SetCollisionResponseToAllChannels(ECR_Ignore);
    DoorLeaf->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    auto* LockPlate = Part(TEXT("LockPlate"),DoorHinge,Cube.Object,FVector(5,-39,53),FVector(4,72,26),TEXT("SafeTrim"),false);
    LockPlate->SetCastShadow(false);
    Part(TEXT("Handle"),DoorHinge,Cube.Object,FVector(9,-39,24),FVector(12,29,5),TEXT("SafeBrass"),false);
    for (int32 I=0; I<2; ++I)
        Part(FName(*FString::Printf(TEXT("HingeDetail%d"),I)),Root,Cylinder.Object,FVector(43,41,21+I*44),FVector(10,10,19),TEXT("SafeBrass"),false);
    for (int32 I=0; I<3; ++I)
    {
        auto* Pivot = CreateDefaultSubobject<USceneComponent>(FName(*FString::Printf(TEXT("WheelPivot%d"),I)));
        Pivot->SetupAttachment(DoorHinge);
        Pivot->SetRelativeLocation(FVector(9,-39+22*(1-I),53));
        WheelPivots.Add(Pivot);
        auto* Drum = Part(FName(*FString::Printf(TEXT("WheelDrum%d"),I)),Pivot,Cylinder.Object,FVector::ZeroVector,FVector(20,20,17),TEXT("SafeWheel"),false);
        Drum->SetRelativeRotation(FRotator(0,0,90));
        Drum->SetCastShadow(false);
        for (int32 D=0; D<10; ++D)
        {
            auto* Numeral = CreateDefaultSubobject<UTextRenderComponent>(FName(*FString::Printf(TEXT("Wheel%dDigit%d"),I,D)));
            Numeral->SetupAttachment(Pivot);
            const FRotator Radial(D*36.0,0,0);
            Numeral->SetRelativeLocation(Radial.Vector()*10.35);
            Numeral->SetRelativeRotation(Radial);
            Numeral->SetHorizontalAlignment(EHTA_Center);
            Numeral->SetVerticalAlignment(EVRTA_TextCenter);
            Numeral->SetWorldSize(5.5f);
            Numeral->SetText(FText::FromString(FString::FromInt(D)));
            Numeral->SetTextRenderColor(FColor(232,238,245));
            Numeral->SetCastShadow(false);
            Numeral->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            WheelDigits.Add(Numeral);
        }
    }
}

void ANativeSafe::BeginPlay()
{
    Super::BeginPlay();
    if (!CrystalMesh || !GetWorld())
    {
        UE_LOG(LogTemp,Error,TEXT("[Safe] Missing crystal mesh; lock disabled"));
        return;
    }
    const FTransform SpawnTransform(GetActorRotation(),GetActorTransform().TransformPosition(FVector(-5,0,11)));
    auto* Crystal = GetWorld()->SpawnActorDeferred<ANativePickup>(ANativePickup::StaticClass(),SpawnTransform,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Crystal)) return;
    Crystal->ItemKind = EShardItem::Crystal;
    Crystal->MainMesh->SetStaticMesh(CrystalMesh);
    Crystal->FocusMaterial = PickupFocusMaterial;
    Crystal->SetActorHiddenInGame(true);
    Crystal->SetActorEnableCollision(false);
    UGameplayStatics::FinishSpawningActor(Crystal,SpawnTransform);
    Reward = Crystal;
    bReady = IsValid(Crystal);
}

bool ANativeSafe::CanEnter(const ANativeFPSCharacter* Pawn) const
{
    if (!bReady || bUnlocked || !Reward.IsValid() || !IsValid(Pawn)) return false;
    const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
    // Approach the front only, so the focus camera never travels through the safe.
    return Local.X>55.0 && FMath::Abs(Local.Y)<Local.X;
}

FString ANativeSafe::GetPrompt(const ANativeFPSCharacter* Pawn) const
{
    return CanEnter(Pawn) ? TEXT("[E] Examine safe") : FString();
}

void ANativeSafe::Interact(ANativeFPSPlayerController* Player)
{
    if (IsValid(Player) && CanEnter(Cast<ANativeFPSCharacter>(Player->GetPawn()))) Player->BeginSafeFocus(this);
}

void ANativeSafe::SetFocused(bool bFocused)
{
    DoorLeaf->SetOverlayMaterial(bFocused && !bUnlocked ? FocusMaterial.Get() : nullptr);
}

FTransform ANativeSafe::GetFocusCameraTransform() const
{
    const FVector Eye = GetActorTransform().TransformPosition(FVector(150,0,56));
    const FVector Look = GetActorTransform().TransformPosition(FVector(48,0,53));
    return FTransform((Look-Eye).Rotation(),Eye);
}

void ANativeSafe::SetSelectedWheel(int32 Index)
{
    for (int32 I=0; I<WheelDigits.Num(); ++I)
        WheelDigits[I]->SetTextRenderColor(I/10==Index ? FColor(255,190,74) : FColor(232,238,245));
}

void ANativeSafe::StepWheel(int32 Index, int32 Direction)
{
    if (!bReady || bUnlocked || Index<0 || Index>=3 || (Direction!=1 && Direction!=-1)) return;
    Digits[Index] = (Digits[Index]+Direction+10)%10;
    WheelTargets[Index] -= 36.f*Direction;
    if (Digits[0]==4 && Digits[1]==5 && Digits[2]==1)
    {
        bUnlocked = true;
        UnlockDelay = .22f;
        SetFocused(false);
        SetSelectedWheel(INDEX_NONE);
        UE_LOG(LogTemp,Display,TEXT("[Safe] Correct combination"));
    }
    SetActorTickEnabled(true);
}

void ANativeSafe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    bool bWheelsMoving = false;
    for (int32 I=0; I<3; ++I)
    {
        WheelAngles[I] = FMath::FInterpConstantTo(WheelAngles[I],WheelTargets[I],DeltaSeconds,720.f);
        WheelPivots[I]->SetRelativeRotation(FRotator(WheelAngles[I],0,0));
        bWheelsMoving |= !FMath::IsNearlyEqual(WheelAngles[I],WheelTargets[I],.01f);
    }
    if (bUnlocked && !bOpen && !bWheelsMoving)
    {
        UnlockDelay = FMath::Max(0.f,UnlockDelay-DeltaSeconds);
        if (UnlockDelay<=0.f)
        {
            DoorAngle = FMath::FInterpConstantTo(DoorAngle,105.f,DeltaSeconds,105.f/FMath::Max(.1f,DoorTravelSeconds));
            DoorHinge->SetRelativeRotation(FRotator(0,DoorAngle,0));
            if (DoorAngle>=104.99f)
            {
                bOpen = true;
                if (Reward.IsValid())
                {
                    Reward->SetActorHiddenInGame(false);
                    Reward->SetActorEnableCollision(true);
                }
            }
        }
    }
    if (!bWheelsMoving && (!bUnlocked || bOpen)) SetActorTickEnabled(false);
}
