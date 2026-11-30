#include "NativeTrainingDummy.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Math/RandomStream.h"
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
    CacheLimbs();
    // Stable variation per placed robot; avoid perfectly synchronized pursuit.
    const FVector Start = GetActorLocation();
    FRandomStream Random(static_cast<int32>(Start.X*31+Start.Y*17));
    SpeedFactor = Random.FRandRange(.88f,1.12f);
    PlanInterval = Random.FRandRange(.42f,.68f);
    NextPlan = Random.FRandRange(0.f,.18f);
    GaitPhase = Random.FRandRange(0.f,2.f*PI);
    ReactionAge = ReactionSeconds;
    SetActorTickEnabled(bEnableAI && GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")));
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
    bAlerted = true; // being hit also alerts a robot that has not seen the player yet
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
    Route.Reset();
    GaitWeight = 0.f;
    AnimateWalk(0.f,0.f);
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
    const bool bChase = bEnableAI && GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"));
    if (bChase) TickChase(DeltaSeconds);
    UpperPivot->SetRelativeRotation(FRotator(-7.f*FMath::Sin(PI*T),0,0));
    if (T>=1.f)
    {
        RestoreHit();
        UpperPivot->SetRelativeRotation(FRotator::ZeroRotator);
        if (!bChase) SetActorTickEnabled(false);
    }
}


void ANativeTrainingDummy::CacheLimbs()
{
    Limbs.Reset();
    auto Cache = [this](const TArray<TObjectPtr<UStaticMeshComponent>>& Group)
    {
        for (const auto& Part : Group)
        {
            if (!Part) continue;
            const FString Name = Part->GetName();
            if (!Name.EndsWith(TEXT("_L")) && !Name.EndsWith(TEXT("_R"))) continue;
            const float Side = Name.EndsWith(TEXT("_L")) ? -1.f : 1.f;
            const bool bArm = Part->GetAttachParent()==UpperPivot.Get();
            FLimbPose Pose;
            Pose.Part = Part.Get();
            Pose.Rest = Part->GetRelativeTransform();
            Pose.Side = Side;
            Pose.bArm = bArm;
            Pose.Pivot = bArm ? FVector(0,26*Side,45) : FVector(0,12*Side,82);
            Limbs.Add(Pose);
        }
    };
    Cache(ArmorParts);
    Cache(JointParts);
}

void ANativeTrainingDummy::AnimateWalk(float Distance, float DeltaSeconds)
{
    if (DeltaSeconds>0.f)
    {
        // One cycle per 115 cm of actual travel. No treadmill animation while blocked.
        GaitPhase = FMath::Fmod(GaitPhase+Distance*(2.f*PI/115.f),2.f*PI);
        const float Weight = FMath::Clamp(Distance/(DeltaSeconds*FMath::Max(1.f,MoveSpeed*SpeedFactor)),0.f,1.f);
        GaitWeight = FMath::FInterpTo(GaitWeight,Weight,DeltaSeconds,10.f);
    }
    const float Swing = FMath::Sin(GaitPhase)*GaitWeight;
    for (const FLimbPose& Pose : Limbs)
        if (auto* Part = Pose.Part.Get())
        {
            const float Angle = Swing*Pose.Side*(Pose.bArm ? -22.f : 25.f);
            const FQuat Rotation(FVector::RightVector,FMath::DegreesToRadians(Angle));
            FTransform Animated = Pose.Rest;
            Animated.SetLocation(Pose.Pivot+Rotation.RotateVector(Pose.Rest.GetLocation()-Pose.Pivot));
            Animated.SetRotation(Rotation*Pose.Rest.GetRotation());
            Part->SetRelativeTransform(Animated);
        }
}

bool ANativeTrainingDummy::CanSeePlayer(const APawn* Target) const
{
    if (!IsValid(Target)) return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(DummySight),false,this);
    FHitResult Hit;
    const FVector Eye = GetActorLocation()+FVector(0,0,153);
    return !GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target->GetActorLocation(),ECC_Visibility,Params)
        || Hit.GetActor()==Target;
}

bool ANativeTrainingDummy::ClearPath(const FVector& From, const FVector& To, const APawn* IgnoreTarget) const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(DummyMove),false,this);
    if (IgnoreTarget) Params.AddIgnoredActor(IgnoreTarget);
    // Root is at floor height; use an explicit upright capsule because the scene root has no collision.
    const FVector Lift(0,0,86);
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(40.f,82.f);
    if (GetWorld()->OverlapBlockingTestByChannel(From+Lift,FQuat::Identity,ECC_Pawn,Shape,Params)) return false;
    if (From.Equals(To,.1)) return true;
    FHitResult Hit;
    return !GetWorld()->SweepSingleByChannel(Hit,From+Lift,To+Lift,FQuat::Identity,ECC_Pawn,Shape,Params);
}

void ANativeTrainingDummy::PlanRoute(const FVector& Goal, const APawn* Target)
{
    Route.Reset();
    RouteIndex = 0;
    const FVector Start = GetActorLocation();
    if (ClearPath(Start,Goal,Target)) { Route.Add(Goal); return; }

    // Awakening is a flat 40 m arena. A bounded grid keeps this prototype independent of
    // navmesh baking and retains the already placed segmented actors. Four-neighbor edges
    // are capsule-swept; smoothing is also swept, so corners cannot be cut through cover.
    constexpr int32 N = 37;
    constexpr int32 Count = N*N;
    constexpr double Cell = 100.0;
    constexpr double Origin = -1800.0;
    auto Point = [Start](int32 Index)
    { return FVector(Origin+(Index%N)*Cell,Origin+(Index/N)*Cell,Start.Z); };
    auto GridIndex = [](const FVector& Position)
    {
        const int32 X = FMath::Clamp(static_cast<int32>(FMath::RoundToInt((Position.X-Origin)/Cell)),0,N-1);
        const int32 Y = FMath::Clamp(static_cast<int32>(FMath::RoundToInt((Position.Y-Origin)/Cell)),0,N-1);
        return Y*N+X;
    };
    const int32 Near = GridIndex(Start);
    int32 First = INDEX_NONE;
    double FirstDist = TNumericLimits<double>::Max();
    for (int32 DY=-2; DY<=2; ++DY)
        for (int32 DX=-2; DX<=2; ++DX)
        {
            const int32 X=Near%N+DX,Y=Near/N+DY;
            if (X<0 || Y<0 || X>=N || Y>=N) continue;
            const int32 I=Y*N+X;
            const double D=FVector::DistSquared2D(Start,Point(I));
            if (D<FirstDist && ClearPath(Start,Point(I),Target)) { First=I; FirstDist=D; }
        }
    if (First==INDEX_NONE) return;
    TArray<float> Cost; Cost.Init(TNumericLimits<float>::Max(),Count);
    TArray<int32> Parent; Parent.Init(INDEX_NONE,Count);
    TArray<uint8> Closed; Closed.Init(0,Count);
    TArray<int32> Open; Open.Add(First);
    Cost[First]=0.f;
    int32 Best=First;
    double BestDist=FVector::DistSquared2D(Point(First),Goal);
    // Bound work on each replanning tick, even if the goal is fully occluded.
    for (int32 Iter=0; Iter<600 && Open.Num(); ++Iter)
    {
        int32 BestSlot=0;
        double Score=TNumericLimits<double>::Max();
        for (int32 K=0; K<Open.Num(); ++K)
        {
            const int32 I=Open[K];
            const double F=Cost[I]+FVector::Dist2D(Point(I),Goal);
            if (F<Score) { Score=F; BestSlot=K; }
        }
        const int32 Current=Open[BestSlot];
        Open.RemoveAtSwap(BestSlot);
        if (Closed[Current]) continue;
        Closed[Current]=1;
        const FVector Here=Point(Current);
        const double D=FVector::DistSquared2D(Here,Goal);
        if (D<BestDist) { BestDist=D; Best=Current; }
        if (D<=250.f*250.f && ClearPath(Here,Goal,Target)) { Best=Current; break; }
        for (const FIntPoint& Step : {FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)})
        {
            const int32 X=Current%N+Step.X,Y=Current/N+Step.Y;
            if (X<0 || Y<0 || X>=N || Y>=N) continue;
            const int32 Next=Y*N+X;
            const float NewCost=Cost[Current]+static_cast<float>(Cell);
            if (Closed[Next] || NewCost>=Cost[Next] || !ClearPath(Here,Point(Next),Target)) continue;
            Cost[Next]=NewCost; Parent[Next]=Current; Open.AddUnique(Next);
        }
    }
    for (int32 I=Best; I!=INDEX_NONE; I=Parent[I]) Route.Insert(Point(I),0);
    if (ClearPath(Point(Best),Goal,Target)) Route.Add(Goal);
    // Skip all intermediate points directly reachable from the current location.
    for (int32 I=Route.Num()-1; I>=0; --I)
        if (ClearPath(Start,Route[I],Target)) { RouteIndex=I; break; }
}

void ANativeTrainingDummy::TickChase(float DeltaSeconds)
{
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const APawn* Target=PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Target)) { AnimateWalk(0.f,DeltaSeconds); return; }
    const FVector Start=GetActorLocation();
    FVector Goal=Target->GetActorLocation(); Goal.Z=Start.Z;
    const double Distance=FVector::Dist2D(Start,Goal);
    const bool bVisible=CanSeePlayer(Target);
    if (!bAlerted && Distance<=DetectionRange && bVisible) bAlerted=true;
    if (!bAlerted) { AnimateWalk(0.f,DeltaSeconds); return; }
    const float Stop=FMath::Max(100.f,StopDistance);
    FVector Heading=Goal-Start;
    float Moved=0.f;
    if (Distance>Stop || !bVisible)
    {
        NextPlan-=DeltaSeconds;
        if (NextPlan<=0.f)
        {
            // Approach to a point just outside the stand-off distance when visible.
            const FVector Approach=Goal-Heading.GetSafeNormal()*FMath::Max(0.f,Stop-15.f);
            PlanRoute(bVisible ? Approach : Goal,Target);
            NextPlan=PlanInterval;
        }
        const int32 PreviousIndex=RouteIndex;
        while (Route.IsValidIndex(RouteIndex) && FVector::DistSquared2D(Start,Route[RouteIndex])<18.f*18.f) ++RouteIndex;
        if (Route.IsValidIndex(RouteIndex))
        {
            if (PreviousIndex!=RouteIndex)
                for (int32 I=Route.Num()-1; I>RouteIndex; --I)
                    if (ClearPath(Start,Route[I],Target)) { RouteIndex=I; break; }
            Heading=Route[RouteIndex]-Start;
            Heading.Z=0;
            const double Alignment=FMath::Clamp(FVector::DotProduct(GetActorForwardVector(),Heading.GetSafeNormal()),0.0,1.0);
            const double Step=FMath::Min(Heading.Size(),static_cast<double>(FMath::Max(0.f,MoveSpeed)*SpeedFactor*DeltaSeconds)*Alignment);
            const FVector Next=Start+Heading.GetSafeNormal()*Step;
            // The actual move includes the player and every live robot, unlike the goal query.
            if (Step>0.01 && ClearPath(Start,Next,nullptr))
            {
                SetActorLocation(Next);
                Moved=static_cast<float>(Step);
            }
            else if (Step>0.01) NextPlan=FMath::Min(NextPlan,.15f);
        }
    }
    else { Route.Reset(); RouteIndex=0; NextPlan=0.f; }
    if (!Heading.IsNearlyZero())
    {
        const float Desired=Heading.Rotation().Yaw;
        const float Current=GetActorRotation().Yaw;
        SetActorRotation(FRotator(0,FMath::FixedTurn(Current,Desired,FMath::Max(1.f,TurnSpeed)*DeltaSeconds),0));
    }
    AnimateWalk(Moved,DeltaSeconds);
}
