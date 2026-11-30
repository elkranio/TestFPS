#include "NativeShade.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

ANativeShade::ANativeShade()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ShadeRoot")));
    VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
    VisualRoot->SetupAttachment(GetRootComponent());
    TalkVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("TalkVolume"));
    TalkVolume->SetupAttachment(VisualRoot);
    TalkVolume->SetRelativeLocation(FVector(0,0,115.f));
    TalkVolume->SetBoxExtent(FVector(48.f,48.f,110.f));
    TalkVolume->SetCollisionObjectType(ECC_WorldDynamic);
    TalkVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    TalkVolume->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    TalkVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TalkVolume->SetGenerateOverlapEvents(false);
    TalkVolume->SetHiddenInGame(true);
    auto Setup = [this](UStaticMeshComponent* Mesh)
    {
        Mesh->SetupAttachment(VisualRoot);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
    };
    Robe = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Robe")); Setup(Robe);
    Face = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Face")); Setup(Face);
    Eyes = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Eyes")); Setup(Eyes);
}

void ANativeShade::BeginPlay()
{
    Super::BeginPlay();
    // Reassert the query-only settings for an actor already saved in the map.
    TalkVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TalkVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    TalkVolume->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    // The eyes' imported bounds identify the actual model-facing axis after FBX conversion.
    if (const UStaticMesh* Mesh = Eyes->GetStaticMesh())
    {
        const FVector Front = Mesh->GetBounds().Origin.GetSafeNormal2D();
        if (!Front.IsNearlyZero()) ModelForwardYaw = Front.Rotation().Yaw;
    }
    EyeMID = Eyes->CreateDynamicMaterialInstance(0);
    if (!SmokeMesh || !SmokeMaterial) return;
    constexpr int32 Count = 16;
    for (int32 I = 0; I < Count; ++I)
    {
        UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this);
        Puff->SetupAttachment(GetRootComponent());
        Puff->SetMobility(EComponentMobility::Movable);
        Puff->SetStaticMesh(SmokeMesh);
        Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Puff->SetGenerateOverlapEvents(false);
        Puff->CastShadow = false;
        Puff->SetVisibility(false);
        AddInstanceComponent(Puff);
        Puff->RegisterComponent();
        Puffs.Add(Puff);
        PuffMaterials.Add(Puff->CreateDynamicMaterialInstance(0, SmokeMaterial));
    }
}

FVector ANativeShade::GetDialogueLookTarget() const
{
    // Imported eye mesh has a common origin at ground level; use its actual bounds.
    return Eyes && Eyes->GetStaticMesh() ? Eyes->Bounds.Origin : GetActorLocation()+FVector(0,0,180.f);
}

void ANativeShade::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    const float Wave = FMath::Sin(Age*2.f*PI*BobFrequency);
    VisualRoot->SetRelativeLocation(FVector(0,0,Wave*BobAmplitude));
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
    if (IsValid(PlayerPawn))
    {
        const FVector Delta = PlayerPawn->GetActorLocation()-GetActorLocation();
        if (Delta.SizeSquared2D() <= FMath::Square(TurnRange) && !Delta.GetSafeNormal2D().IsNearlyZero())
        {
            const FRotator Target(0,Delta.Rotation().Yaw-ModelForwardYaw,0);
            SetActorRotation(FMath::RInterpTo(GetActorRotation(),Target,DeltaSeconds,TurnSpeed));
        }
    }
    VisualRoot->SetRelativeRotation(FRotator(1.5f*FMath::Sin(Age*1.1f),0,2.f*FMath::Sin(Age*.8f)));
    if (EyeMID) EyeMID->SetScalarParameterValue(TEXT("Glow"),EyeIntensity*(.86f+.14f*FMath::Sin(Age*2.1f)));
    if (!PC) return;
    FVector CameraPosition; FRotator CameraRotation;
    PC->GetPlayerViewPoint(CameraPosition,CameraRotation);
    for (int32 I = 0; I < Puffs.Num(); ++I)
    {
        // Staggered deterministic lifetimes, fading both ends; no spawn churn.
        const float T = FMath::Frac(Age*.37f + static_cast<float>(I)/Puffs.Num());
        const float A = I*2.399963f + T*1.1f;
        const float Radius = 13.f+T*43.f;
        const FVector Location = GetActorLocation()+FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,
            58.f-30.f*T+Wave*BobAmplitude*.45f+9.f*FMath::Sin(A*1.7f));
        auto* Puff = Puffs[I].Get();
        Puff->SetWorldLocation(Location);
        const FVector ToCamera = (CameraPosition-Location).GetSafeNormal();
        if (!ToCamera.IsNearlyZero()) Puff->SetWorldRotation(FRotationMatrix::MakeFromZ(ToCamera).Rotator());
        const float Size = .36f+.72f*T;
        Puff->SetWorldScale3D(FVector(Size,Size,Size));
        if (PuffMaterials[I]) PuffMaterials[I]->SetScalarParameterValue(TEXT("Opacity"),SmokeOpacity*FMath::Sin(PI*T));
        Puff->SetVisibility(SmokeOpacity>0.f);
    }
}
