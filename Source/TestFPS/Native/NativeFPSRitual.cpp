#include "NativeFPSPlayerController.h"
#include "NativeFPSCharacter.h"
#include "NativeStove.h"
#include "NativeShardGameState.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Math/RotationMatrix.h"

namespace
{
constexpr int32 RitualRingCount = 48;
constexpr int32 RitualSparkCount = 24;
constexpr float RitualCutTime = 1.5f;
constexpr float RitualTravelTime = 8.2f;
const TCHAR* RitualWakeMap = TEXT("/Game/Awakening/Lvl_Awakening");
float RitualSmooth(float T) { T = FMath::Clamp(T,0.f,1.f); return T*T*(3.f-2.f*T); }
}

bool ANativeFPSPlayerController::BeginRitual(ANativeStove* Stove)
{
    if (bTraversalLocked || bRitualActive || !IsValid(Stove) || !GetWorld()) return false;
    if (!Stove->IsFireboxOpen()) { ShowInteractionNotice(TEXT("Open the stove door first.")); return false; }
    if (!Stove->IsBurning()) { ShowInteractionNotice(TEXT("Light the fire first.")); return false; }
    auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    auto* State = GetWorld()->GetGameState<ANativeShardGameState>();
    if (!ControlledPawn || !PlayerCameraManager || !ControlledPawn->GetCharacterMovement()->IsMovingOnGround() || !State ||
        !State->IsShardSession() || State->GetQuest().GetPhase()!=EShardQuestPhase::PrepareRitual ||
        !State->GetQuest().IsComplete(EShardObjective::Matches) || !State->GetQuest().IsComplete(EShardObjective::Firewood) ||
        !State->GetQuest().IsComplete(EShardObjective::Crystal)) return false;
    if (!FPackageName::DoesPackageExist(FString(RitualWakeMap)) || !Stove->RitualSphere || !Stove->RitualEnergy || !Stove->RitualCore || !Stove->RitualVoid)
    {
        ShowInteractionNotice(TEXT("Ritual assets missing. Run Tools/ue.sh ritual."));
        return false;
    }
    RitualOutlet = Stove->GetActorTransform().TransformPosition(Stove->ChimneyOutlet);
    const FVector CameraPos = RitualOutlet+FVector(850,-950,100);
    RitualCamera = GetWorld()->SpawnActor<ACameraActor>(CameraPos,(RitualOutlet+FVector(0,0,100)-CameraPos).Rotation());
    if (!IsValid(RitualCamera)) return false;
    RitualCamera->GetCameraComponent()->SetFieldOfView(75.f);
    RitualCamera->GetCameraComponent()->bConstrainAspectRatio = false;
    // All FX are world-space components owned by the temporary camera, with absolute transforms.
    auto AddPart = [this,Stove](UMaterialInterface* Mat)
    {
        auto* Part = NewObject<UStaticMeshComponent>(RitualCamera.Get());
        Part->SetupAttachment(RitualCamera->GetRootComponent());
        Part->SetAbsolute(true,true,true);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Stove->RitualSphere.Get());
        Part->SetMaterial(0,Mat);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->bAffectDistanceFieldLighting = false;
        Part->SetVisibility(false);
        RitualCamera->AddInstanceComponent(Part);
        Part->RegisterComponent();
        RitualParts.Add(Part);
    };
    AddPart(Stove->RitualVoid.Get()); // portal interior
    AddPart(Stove->RitualEnergy.Get()); // energy column
    AddPart(Stove->RitualCore.Get()); // bright column core
    for (int32 I=0; I<RitualRingCount; ++I) AddPart(I%4==0?Stove->RitualCore.Get():Stove->RitualEnergy.Get());
    for (int32 I=0; I<RitualSparkCount; ++I) AddPart(Stove->RitualCore.Get());
    if (!State->MarkObjectiveComplete(EShardObjective::Ritual))
    {
        RitualCamera->Destroy(); RitualCamera=nullptr; RitualParts.Reset(); return false;
    }
    ControlledPawn->SetSprinting(false);
    ControlledPawn->StopJumping();
    ControlledPawn->ConsumeMovementInputVector();
    ControlledPawn->GetCharacterMovement()->StopMovementImmediately();
    Stove->StartRitualFlame();
    RitualAge=0.f;
    bRitualActive=true;
    SetTraversalLocked(true);
    return true;
}

void ANativeFPSPlayerController::TickRitual(float DeltaTime)
{
    if (bRitualTravelIssued || !IsValid(RitualCamera) || !PlayerCameraManager) return;
    RitualAge+=DeltaTime;
    const float T=RitualAge;
    const FLinearColor Flash(.82f,.92f,1.f);
    if (T<RitualCutTime)
    {
        PlayerCameraManager->SetManualCameraFade(RitualSmooth((T-1.08f)/.42f),Flash,false);
        return;
    }
    if (!bRitualExterior)
    {
        bRitualExterior=true;
        SetViewTarget(RitualCamera.Get()); // hidden by the interior-to-exterior flash
    }
    const float Pull=RitualSmooth((T-RitualCutTime)/5.5f);
    const FVector CamPos=RitualOutlet+FMath::Lerp(FVector(850,-950,100),FVector(1550,-1850,420),Pull);
    const FVector Aim=RitualOutlet+FMath::Lerp(FVector(0,0,-100),FVector(0,0,210),Pull);
    RitualCamera->SetActorLocationAndRotation(CamPos,(Aim-CamPos).Rotation());
    PlayerCameraManager->SetManualCameraFade(FMath::Max(1.f-RitualSmooth((T-RitualCutTime)/.55f),RitualSmooth((T-7.25f)/.65f)),Flash,false);
    const FVector Center=RitualOutlet+FVector(0,0,620);
    const FVector Normal=FVector(CamPos.X-Center.X,CamPos.Y-Center.Y,0).GetSafeNormal();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Normal).GetSafeNormal();
    const float Beam=RitualSmooth((T-1.8f)/1.5f);
    const float Open=RitualSmooth((T-3.35f)/2.7f);
    const float Pulse=1.f+.045f*FMath::Sin(T*10.f);
    auto Pose=[this](int32 I,const FVector& Pos,const FRotator& Rot,const FVector& Scale,bool Visible)
    {
        auto* Part=RitualParts[I].Get();
        if (!IsValid(Part)) return;
        Part->SetWorldLocationAndRotation(Pos,Rot);
        Part->SetWorldScale3D(Scale);
        Part->SetVisibility(Visible);
    };
    const double Width=(26.0+294.0*Open)*Pulse;
    const double Height=18.0+215.0*Open;
    const FRotator Face=FRotationMatrix::MakeFromX(Normal).Rotator();
    Pose(0,Center-Normal*4,Face,FVector(.09,Width/50.0,Height/50.0),T>3.35f);
    const FVector BeamPos=RitualOutlet+FVector(0,0,310.f*Beam);
    Pose(1,BeamPos,FRotator::ZeroRotator,FVector(.28*Pulse,.28*Pulse,FMath::Max(.01f,6.2f*Beam)),Beam>.01f);
    Pose(2,BeamPos+Normal*12.0,FRotator::ZeroRotator,FVector(.10,.10,FMath::Max(.01f,6.2f*Beam)),Beam>.01f);
    for (int32 I=0;I<RitualRingCount;++I)
    {
        const double A=2.0*PI*I/RitualRingCount;
        const FVector Offset=Right*(Width*FMath::Cos(A))+FVector::UpVector*(Height*FMath::Sin(A));
        const FVector Tangent=Right*(-Width*FMath::Sin(A))+FVector::UpVector*(Height*FMath::Cos(A));
        const double Length=FMath::Max(12.0,Tangent.Size()*2.0*PI/RitualRingCount*1.30);
        const double Thickness=7.0+3.0*FMath::Sin(T*9.0+I*.8);
        Pose(3+I,Center+Offset+Normal*5,FRotationMatrix::MakeFromX(Tangent.GetSafeNormal()).Rotator(),FVector(Length/100.0,Thickness/100.0,Thickness/100.0),T>3.35f);
    }
    for (int32 I=0;I<RitualSparkCount;++I)
    {
        const float P=FMath::Frac((T-1.8f)*.55f+float(I)/RitualSparkCount);
        const double A=I*2.399963+T*3.0;
        const double Radius=15.0+P*42.0;
        const FVector Pos=RitualOutlet+FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,620.0*P*Beam);
        Pose(3+RitualRingCount+I,Pos,FRotator::ZeroRotator,FVector(.045,.045,.23),Beam>.01f);
    }
    if (T>=RitualTravelTime)
    {
        bRitualTravelIssued=true;
        if (auto* State=GetWorld()->GetGameState<ANativeShardGameState>()) State->CompleteEscape();
        UGameplayStatics::OpenLevel(this,FName(RitualWakeMap));
    }
}
