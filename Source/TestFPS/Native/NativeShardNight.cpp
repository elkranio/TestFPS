#include "NativeShardNight.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace
{
constexpr double StarDistance = 75000.0;
constexpr double CodeDistance = 20000.0;
constexpr double CodeSpacing = 390.0;
constexpr float MinStarScale = .85f;
constexpr float MaxStarScale = 1.65f;
// Match angular diameter rather than world-space diameter: clue stars are nearer.
FVector MatchStarScale(const FVector& Position, double BackgroundScale)
{
    return FVector(BackgroundScale*Position.Size()/StarDistance);
}
// Each lit cell is one star. Left-to-right when viewed from the safe.
const TCHAR* const Digits[3][7] = {
    {TEXT("10010"),TEXT("10010"),TEXT("10010"),TEXT("11111"),TEXT("00010"),TEXT("00010"),TEXT("00010")},
    {TEXT("11111"),TEXT("10000"),TEXT("10000"),TEXT("11110"),TEXT("00001"),TEXT("00001"),TEXT("11110")},
    {TEXT("00100"),TEXT("01100"),TEXT("00100"),TEXT("00100"),TEXT("00100"),TEXT("00100"),TEXT("01110")}
};
}

ANativeShardNight::ANativeShardNight()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("NightRoot")));
    auto SetupSkyMesh = [this](UStaticMeshComponent* Part)
    {
        Part->SetupAttachment(GetRootComponent());
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->bAffectDistanceFieldLighting = false;
    };
    SkyDome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SkyDome"));
    SetupSkyMesh(SkyDome);
    SkyDome->SetRelativeScale3D(FVector(2400)); // engine sphere radius 50 cm
    Moon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Moon"));
    SetupSkyMesh(Moon);
    Moon->SetRelativeLocation(FRotator(40,225,0).Vector()*StarDistance);
    Moon->SetRelativeScale3D(FVector(19));
    Stars = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Stars"));
    SetupSkyMesh(Stars);
    CodeStars = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("CodeStars"));
    SetupSkyMesh(CodeStars);
    SafePlinth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SafePlinth"));
    SafePlinth->SetupAttachment(GetRootComponent());
    SafePlinth->SetRelativeLocation(FVector(0,0,12));
    SafePlinth->SetRelativeScale3D(FVector(1.05,1.05,.24));
    SafePlinth->SetCollisionProfileName(TEXT("BlockAll"));
    HintLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("HintLight"));
    HintLight->SetupAttachment(GetRootComponent());
    HintLight->SetMobility(EComponentMobility::Movable);
    HintLight->SetRelativeLocation(FVector(0,0,850));
    HintLight->SetRelativeRotation(FRotator(-90,0,0));
    HintLight->SetIntensityUnits(ELightUnits::Lumens);
    HintLight->SetIntensity(0.f);
    HintLight->SetLightColor(FLinearColor(.42f,.68f,1.f));
    HintLight->SetAttenuationRadius(1300.f);
    HintLight->SetInnerConeAngle(7.f);
    HintLight->SetOuterConeAngle(17.f);
    HintLight->SetCastShadows(false);
}

void ANativeShardNight::BeginPlay()
{
    Super::BeginPlay();
    const FVector Direction = FRotator(58,HintYaw,0).Vector();
    const FVector Right = FVector::CrossProduct(FVector::UpVector,Direction).GetSafeNormal();
    const FVector Up = FVector::CrossProduct(Direction,Right).GetSafeNormal();
    const FVector Center = Direction*CodeDistance;
    FRandomStream Random(451);
    Stars->ClearInstances();
    CodeStars->ClearInstances();
    Scattered.Reset();
    Arranged.Reset();
    CodeStarSizes.Reset();
    // Override the old brighter serialized clue material on existing maps too.
    if (auto* StarMaterial = Stars->GetMaterial(0)) CodeStars->SetMaterial(0,StarMaterial);
    // Independent stream keeps all original background and scatter positions unchanged.
    FRandomStream SizeRandom(1451);
    // Background hemisphere, fixed in world space. Reserve the clue's patch of sky.
    for (int32 I=0; I<650; ++I)
    {
        const double Z = Random.FRandRange(.03f,1.f);
        const double Az = Random.FRandRange(0.f,2.f*PI);
        const double Rad = FMath::Sqrt(1.0-Z*Z);
        const FVector Dir(Rad*FMath::Cos(Az),Rad*FMath::Sin(Az),Z);
        if (FVector::DotProduct(Dir,Direction)>.89 ||
            FVector::DotProduct(Dir,Moon->GetRelativeLocation().GetSafeNormal())>.998) continue;
        const double Size = Random.FRandRange(MinStarScale,MaxStarScale);
        Stars->AddInstance(FTransform(FRotator::ZeroRotator,Dir*StarDistance,FVector(Size)));
    }
    for (int32 D=0; D<3; ++D)
        for (int32 Row=0; Row<7; ++Row)
            for (int32 Col=0; Col<5; ++Col)
            {
                if (Digits[D][Row][Col]!='1') continue;
                Arranged.Add(Center+Right*((D*7+Col-9)*CodeSpacing)+Up*((3-Row)*CodeSpacing));
                Scattered.Add(Center+Right*Random.FRandRange(-6500.f,6500.f)+Up*Random.FRandRange(-4700.f,4700.f));
                CodeStarSizes.Add(SizeRandom.FRandRange(MinStarScale,MaxStarScale));
                CodeStars->AddInstance(FTransform(FRotator::ZeroRotator,Scattered.Last(),MatchStarScale(Scattered.Last(),CodeStarSizes.Last())));
            }
    ApplyHint(0.f);
}

void ANativeShardNight::ApplyHint(float Alpha)
{
    const float Smooth = Alpha*Alpha*(3.f-2.f*Alpha);
    for (int32 I=0; I<Arranged.Num(); ++I)
    {
        const FVector Position = FMath::Lerp(Scattered[I],Arranged[I],Smooth);
        CodeStars->UpdateInstanceTransform(I,FTransform(FRotator::ZeroRotator,Position,MatchStarScale(Position,CodeStarSizes[I])),false,I==Arranged.Num()-1,true);
    }
    HintLight->SetIntensity(HintLightLumens*Smooth);
}

void ANativeShardNight::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* PC = GetWorld()->GetFirstPlayerController();
    const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(PlayerPawn)) return;
    const float Distance = static_cast<float>(FVector::Dist2D(PlayerPawn->GetActorLocation(),GetActorLocation()));
    const float Span = FMath::Max(1.f,HintStartDistance-HintFullDistance);
    const float Target = FMath::Clamp((HintStartDistance-Distance)/Span,0.f,1.f);
    float Next = FMath::FInterpTo(HintAlpha,Target,DeltaSeconds,HintResponse);
    if (FMath::Abs(Next-Target)<.001f) Next = Target;
    if (Next!=HintAlpha)
    {
        HintAlpha = Next;
        ApplyHint(HintAlpha);
    }
}
