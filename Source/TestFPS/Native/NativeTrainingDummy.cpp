#include "NativeTrainingDummy.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ANativeTrainingDummy::ANativeTrainingDummy()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DummyRoot")));
    UpperPivot = CreateDefaultSubobject<USceneComponent>(TEXT("UpperPivot"));
    UpperPivot->SetupAttachment(GetRootComponent());
    UpperPivot->SetRelativeLocation(FVector(0,0,92));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto Part = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Shape,
        const FVector& Location, const FVector& Scale, const FRotator& Rotation,
        TArray<TObjectPtr<UStaticMeshComponent>>& Group)
    {
        auto* Component = CreateDefaultSubobject<UStaticMeshComponent>(FName(Name));
        Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Shape);
        Component->SetRelativeLocation(Location);
        Component->SetRelativeScale3D(Scale);
        Component->SetRelativeRotation(Rotation);
        Component->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Component->SetCollisionResponseToAllChannels(ECR_Ignore);
        Component->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Component->SetGenerateOverlapEvents(false);
        Group.Add(Component);
    };
    auto* Root = GetRootComponent();
    // +X is front; units are centimeters. Upper parts are relative to the waist.
    Part(TEXT("Pelvis"),Root,Cube.Object,FVector(0,0,86),FVector(.23,.32,.19),FRotator::ZeroRotator,ArmorParts);
    Part(TEXT("Waist"),Root,Sphere.Object,FVector(0,0,98),FVector(.20,.24,.17),FRotator::ZeroRotator,JointParts);
    Part(TEXT("Chest"),UpperPivot,Cube.Object,FVector(0,0,30),FVector(.26,.42,.43),FRotator::ZeroRotator,ArmorParts);
    Part(TEXT("ChestPlate"),UpperPivot,Cube.Object,FVector(14,0,33),FVector(.055,.31,.27),FRotator::ZeroRotator,JointParts);
    Part(TEXT("Neck"),UpperPivot,Sphere.Object,FVector(0,0,56),FVector(.13,.13,.13),FRotator::ZeroRotator,JointParts);
    Part(TEXT("Head"),UpperPivot,Sphere.Object,FVector(0,0,73),FVector(.23,.24,.29),FRotator::ZeroRotator,ArmorParts);
    Part(TEXT("Visor"),UpperPivot,Cube.Object,FVector(10,0,76),FVector(.065,.20,.08),FRotator::ZeroRotator,VisorParts);
    for (int32 Side : {-1,1})
    {
        const FString S = Side<0 ? TEXT("L") : TEXT("R");
        const double Y = Side;
        Part(*(TEXT("Shoulder_")+S),UpperPivot,Sphere.Object,FVector(0,26*Y,45),FVector(.19,.20,.20),FRotator::ZeroRotator,JointParts);
        Part(*(TEXT("UpperArm_")+S),UpperPivot,Cube.Object,FVector(0,30*Y,28),FVector(.15,.15,.29),FRotator(0,0,8*Y),ArmorParts);
        Part(*(TEXT("Elbow_")+S),UpperPivot,Sphere.Object,FVector(0,32*Y,12),FVector(.13,.13,.13),FRotator::ZeroRotator,JointParts);
        Part(*(TEXT("Forearm_")+S),UpperPivot,Cube.Object,FVector(2,33*Y,-1),FVector(.15,.15,.23),FRotator(0,0,-4*Y),ArmorParts);
        Part(*(TEXT("Hand_")+S),UpperPivot,Sphere.Object,FVector(4,33*Y,-17),FVector(.13,.13,.17),FRotator::ZeroRotator,JointParts);
        Part(*(TEXT("Thigh_")+S),Root,Cube.Object,FVector(0,12*Y,66),FVector(.20,.19,.30),FRotator::ZeroRotator,ArmorParts);
        Part(*(TEXT("Knee_")+S),Root,Sphere.Object,FVector(1,12*Y,47),FVector(.18,.18,.17),FRotator::ZeroRotator,JointParts);
        Part(*(TEXT("Shin_")+S),Root,Cube.Object,FVector(0,12*Y,26),FVector(.19,.18,.31),FRotator::ZeroRotator,ArmorParts);
        Part(*(TEXT("Foot_")+S),Root,Cube.Object,FVector(6,12*Y,6),FVector(.31,.21,.12),FRotator::ZeroRotator,JointParts);
    }
    auto* Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("PawnBlocker"));
    Blocker->SetupAttachment(Root);
    Blocker->SetRelativeLocation(FVector(0,0,86));
    Blocker->SetBoxExtent(FVector(20,38,86));
    Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
    Blocker->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    Blocker->SetGenerateOverlapEvents(false);
}

void ANativeTrainingDummy::ApplyMaterials()
{
    auto Apply = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Parts, UMaterialInterface* Material)
    {
        if (Material) for (const auto& Component : Parts) if (Component) Component->SetMaterial(0,Material);
    };
    Apply(ArmorParts,ArmorMaterial.Get());
    Apply(JointParts,JointMaterial.Get());
    Apply(VisorParts,VisorMaterial.Get());
}

void ANativeTrainingDummy::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyMaterials();
}

void ANativeTrainingDummy::BeginPlay()
{
    Super::BeginPlay();
    Health = FMath::Max(1.f,MaxHealth);
    HitCount = 0;
    ApplyMaterials();
}

void ANativeTrainingDummy::RestoreHit()
{
    if (HitPart.IsValid()) HitPart->SetMaterial(0,OriginalHitMaterial.Get());
    HitPart.Reset();
    OriginalHitMaterial = nullptr;
}

FString ANativeTrainingDummy::ReceiveTrainingHit(const FHitResult& Hit, float BaseDamage)
{
    if (bDead || Hit.GetActor()!=this) return FString();
    auto* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
    if (!IsValid(Component)) return FString();
    // Use the actual struck component, not a second approximate capsule test.
    const FString PartName = Component->GetName();
    const bool bHead = PartName == TEXT("Head") || PartName == TEXT("Visor");
    const bool bLimb = PartName.EndsWith(TEXT("_L")) || PartName.EndsWith(TEXT("_R"));
    const float Multiplier = bHead ? HeadDamageMultiplier : (bLimb ? LimbDamageMultiplier : 1.f);
    const float Damage = FMath::Max(0.f,BaseDamage)*FMath::Max(0.f,Multiplier);
    RestoreHit();
    ++HitCount;
    HitPart = Component;
    OriginalHitMaterial = Component->GetMaterial(0);
    if (HitMaterial) Component->SetMaterial(0,HitMaterial);
    ReactionAge = 0.f;
    if (!bInvulnerable) Health = FMath::Max(0.f,Health-Damage);
    const TCHAR* Zone = bHead ? TEXT("Headshot") : (bLimb ? TEXT("Limb") : TEXT("Body"));
    UE_LOG(LogTemp,Display,TEXT("[Dummy] %s hit #%d: %s | damage %.1f | HP %.1f/%.1f"),
        *GetName(),HitCount,*PartName,Damage,Health,MaxHealth);
    if (Health<=0.f && !bInvulnerable)
    {
        BeginDeath();
        return FString::Printf(TEXT("%s | Eliminated"),Zone);
    }
    SetActorTickEnabled(true);
    return FString::Printf(TEXT("%s | %.0f damage | %.0f HP"),Zone,Damage,Health);
}

void ANativeTrainingDummy::BeginDeath()
{
    if (bDead) return;
    bDead = true;
    DeathAge = 0.f;
    DeathStartLocation = GetActorLocation();
    DeathStartRotation = GetActorQuat();
    // Disable all body hit zones and the pawn blocker at once. Corpses are visual only.
    SetActorEnableCollision(false);
    SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("[Dummy] %s eliminated after %d hits"),*GetName(),HitCount);
}

void ANativeTrainingDummy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ReactionAge += DeltaSeconds;
    const float T = FMath::Clamp(ReactionAge/FMath::Max(.05f,ReactionSeconds),0.f,1.f);
    if (bDead)
    {
        DeathAge += DeltaSeconds;
        const float Fall = FMath::Clamp(DeathAge/FMath::Max(.1f,DeathSeconds),0.f,1.f);
        // Accelerate into a backwards fall; lift the root slightly as the torso reaches the floor.
        const float Angle = 90.f*Fall*Fall;
        SetActorRotation(DeathStartRotation*FRotator(Angle,0,0).Quaternion());
        SetActorLocation(DeathStartLocation+FVector(0,0,22.f*Fall*Fall));
        UpperPivot->SetRelativeRotation(FRotator(-7.f*FMath::Sin(PI*T),0,0));
        if (T>=1.f && HitPart.IsValid()) RestoreHit();
        if (Fall>=1.f)
        {
            RestoreHit();
            UpperPivot->SetRelativeRotation(FRotator::ZeroRotator);
            if (JointMaterial) for (const auto& Part : VisorParts) if (Part) Part->SetMaterial(0,JointMaterial.Get());
            SetActorTickEnabled(false);
        }
        return;
    }
    UpperPivot->SetRelativeRotation(FRotator(-7.f*FMath::Sin(PI*T),0,0));
    if (T>=1.f)
    {
        RestoreHit();
        UpperPivot->SetRelativeRotation(FRotator::ZeroRotator);
        SetActorTickEnabled(false);
    }
}
