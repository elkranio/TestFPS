#include "NativeFPSPlayerController.h"
#include "NativeFPSCharacter.h"
#include "NativeStove.h"
#include "NativeShardGameState.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Math/RotationMatrix.h"

namespace
{
// Contiguous ranges in the camera-owned FX pool. No particle assets or runtime loading.
constexpr int32 RitualRingCount = 64;
constexpr int32 RitualHelixStrands = 2;
constexpr int32 RitualHelixSegments = 32;
constexpr int32 RitualArcCount = 3;
constexpr int32 RitualArcSegments = 16;
constexpr int32 RitualSparkCount = 48;
constexpr int32 RitualFlowCount = 32;
constexpr int32 RingStart = 3;
constexpr int32 HelixStart = RingStart + RitualRingCount;
constexpr int32 ArcStart = HelixStart + RitualHelixStrands*RitualHelixSegments;
constexpr int32 SparkStart = ArcStart + RitualArcCount*RitualArcSegments;
constexpr int32 FlowStart = SparkStart + RitualSparkCount;
constexpr float RitualCutTime = 1.5f;
constexpr float RitualTravelTime = 8.2f;
const TCHAR* RitualWakeMap = TEXT("/Game/Awakening/Lvl_Awakening");
float RitualSmooth(float T) { T = FMath::Clamp(T,0.f,1.f); return T*T*(3.f-2.f*T); }
}

void ANativeFPSPlayerController::StartRitualPreview()
{
#if !UE_BUILD_SHIPPING
    if (bTraversalLocked || bRitualActive || !GetWorld() || !IsValid(GetPawn())) return;
    const auto* State = GetWorld()->GetGameState<ANativeShardGameState>();
    if (!State || !State->IsShardSession()) return;
    for (TActorIterator<ANativeStove> It(GetWorld()); It; ++It)
    {
        BeginRitual(*It,true);
        return;
    }
    ShowInteractionNotice(TEXT("Ritual stove missing."));
#endif
}

bool ANativeFPSPlayerController::BeginRitual(ANativeStove* Stove, bool bPreview)
{
    if (bTraversalLocked || bRitualActive || !IsValid(Stove) || !GetWorld()) return false;
    if (!bPreview && !Stove->IsFireboxOpen()) { ShowInteractionNotice(TEXT("Open the stove door first.")); return false; }
    if (!bPreview && !Stove->IsBurning()) { ShowInteractionNotice(TEXT("Light the fire first.")); return false; }
    auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    auto* State = GetWorld()->GetGameState<ANativeShardGameState>();
    if (!ControlledPawn || !PlayerCameraManager || !State || !State->IsShardSession()) return false;
#if UE_BUILD_SHIPPING
    if (bPreview) return false;
#endif
    if (!bPreview && (!ControlledPawn->GetCharacterMovement()->IsMovingOnGround() ||
        State->GetQuest().GetPhase()!=EShardQuestPhase::PrepareRitual ||
        !State->GetQuest().IsComplete(EShardObjective::Matches) || !State->GetQuest().IsComplete(EShardObjective::Firewood) ||
        !State->GetQuest().IsComplete(EShardObjective::Crystal))) return false;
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
    for (int32 I=RingStart; I<FlowStart+RitualFlowCount; ++I)
    {
        const bool bBright = (I>=SparkStart && I<FlowStart) || (I>=RingStart && I<HelixStart && I%5==0) ||
            (I>=HelixStart && I<ArcStart && I<HelixStart+RitualHelixSegments);
        AddPart(bBright ? Stove->RitualCore.Get() : Stove->RitualEnergy.Get());
    }
    if (!bPreview && !State->MarkObjectiveComplete(EShardObjective::Ritual))
    {
        RitualCamera->Destroy(); RitualCamera=nullptr; RitualParts.Reset(); return false;
    }
    RitualLight = NewObject<UPointLightComponent>(RitualCamera.Get());
    RitualLight->SetupAttachment(RitualCamera->GetRootComponent());
    RitualLight->SetAbsolute(true,true,true);
    RitualLight->SetMobility(EComponentMobility::Movable);
    RitualLight->SetIntensityUnits(ELightUnits::Lumens);
    RitualLight->SetIntensity(0.f);
    RitualLight->SetLightColor(FLinearColor(.18f,.52f,1.f));
    RitualLight->SetAttenuationRadius(1900.f);
    RitualLight->SetCastShadows(false);
    RitualCamera->AddInstanceComponent(RitualLight);
    RitualLight->RegisterComponent();
    ControlledPawn->SetSprinting(false);
    ControlledPawn->StopJumping();
    ControlledPawn->ConsumeMovementInputVector();
    ControlledPawn->GetCharacterMovement()->StopMovementImmediately();
    if (!bPreview) Stove->StartRitualFlame();
    bRitualPreview=bPreview;
    bRitualExterior=false;
    bRitualTravelIssued=false;
    RitualAge=bPreview ? RitualCutTime : 0.f;
    bRitualActive=true;
    SetTraversalLocked(true);
    if (bPreview)
    {
        // Direct exterior preview, independent of stove fuel, inventory and quest progress.
        PlayerCameraManager->SetManualCameraFade(1.f,FLinearColor(.82f,.92f,1.f),false);
        TickRitual(0.f);
    }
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
    const float Pulse=1.f+.035f*FMath::Sin(T*7.f)+.018f*FMath::Sin(T*17.f);
    const float Surge=RitualSmooth((T-6.15f)/.95f);
    const double Width=(26.0+294.0*Open)*Pulse*(1.0+.12*Surge);
    const double Height=(18.0+215.0*Open)*(1.0+.08*Surge);
    const FRotator Face=FRotationMatrix::MakeFromX(Normal).Rotator();
    auto Pose=[this](int32 I,const FVector& Pos,const FRotator& Rot,const FVector& Scale,bool Visible)
    {
        auto* Part=RitualParts[I].Get();
        if (!IsValid(Part)) return;
        if (Visible)
        {
            Part->SetWorldLocationAndRotation(Pos,Rot);
            Part->SetWorldScale3D(Scale);
        }
        Part->SetVisibility(Visible);
    };
    auto Link=[&Pose](int32 I,const FVector& A,const FVector& B,double Thickness,bool bVisible)
    {
        const FVector Delta=B-A;
        const double Length=Delta.Size();
        if (!bVisible || Length<.1)
        {
            Pose(I,A,FRotator::ZeroRotator,FVector(.01),false);
            return;
        }
        Pose(I,(A+B)*.5,FRotationMatrix::MakeFromX(Delta.GetSafeNormal()).Rotator(),
            FVector((Length+Thickness*.8)/100.0,Thickness/100.0,Thickness/100.0),true);
    };
    const bool bPortal=T>3.35f;
    const FVector BeamPos=RitualOutlet+FVector(0,0,310.f*Beam);
    Pose(0,Center-Normal*4,Face,FVector(.09,Width/50.0,Height/50.0),bPortal);
    // Narrow axial beam, with two widening helices wrapping around it.
    Pose(1,BeamPos,FRotator::ZeroRotator,FVector(.24*Pulse,.24*Pulse,FMath::Max(.01f,6.2f*Beam)),Beam>.01f);
    Pose(2,BeamPos+Normal*5.0,FRotator::ZeroRotator,FVector(.075,.075,FMath::Max(.01f,6.2f*Beam)),Beam>.01f);
    auto Helix=[&](double U,int32 Strand)
    {
        const double Radius=(13.0+U*86.0)*(.78+.22*Beam)*(1.0+.1*Surge);
        const double A=U*2.0*PI*2.1-T*4.1+Strand*PI;
        return RitualOutlet+FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,620.0*U*Beam);
    };
    for (int32 J=0;J<RitualHelixStrands;++J)
        for (int32 I=0;I<RitualHelixSegments;++I)
        {
            const double U=double(I)/RitualHelixSegments;
            const double V=double(I+1)/RitualHelixSegments;
            const double Thick=(J==0?5.0:8.0)*(1.0+.25*FMath::Sin(T*9.0+U*13.0));
            Link(HelixStart+J*RitualHelixSegments+I,Helix(U,J),Helix(V,J),Thick,Beam>.02f);
        }
    // An irregular, continuous rim instead of a perfectly rigid glowing oval.
    auto Rim=[&](double A,double Radius,double Depth)
    {
        const double Ripple=1.0+.025*FMath::Sin(A*9.0-T*5.0)+.015*FMath::Sin(A*15.0+T*8.0);
        return Center+Right*(Width*Radius*Ripple*FMath::Cos(A))+
            FVector::UpVector*(Height*Radius*Ripple*FMath::Sin(A))+Normal*Depth;
    };
    for (int32 I=0;I<RitualRingCount;++I)
    {
        const double A=2.0*PI*I/RitualRingCount;
        const double B=2.0*PI*(I+1)/RitualRingCount;
        const double Thickness=(9.0+3.0*FMath::Sin(T*9.0+I*.8))*(.5+.5*Open);
        Link(RingStart+I,Rim(A,1.0,5),Rim(B,1.0,5),Thickness,bPortal);
    }
    // Three broken orbiting arcs, offset from the rim in radius and depth.
    for (int32 J=0;J<RitualArcCount;++J)
        for (int32 I=0;I<RitualArcSegments;++I)
        {
            const double Start=T*(J==1?-1.3:1.8)+J*2.094;
            const double A=Start+1.85*I/RitualArcSegments;
            const double B=Start+1.85*(I+1)/RitualArcSegments;
            const double Radius=1.07+.045*J+.04*FMath::Sin(T*3.0+J);
            const double Thick=(3.0+3.0*FMath::Sin(PI*(I+.5)/RitualArcSegments))*Open;
            Link(ArcStart+J*RitualArcSegments+I,Rim(A,Radius,13+J*5),Rim(B,Radius,13+J*5),Thick,bPortal && Open>.05f);
        }
    for (int32 I=0;I<RitualSparkCount;++I)
    {
        const double P=FMath::Frac((T-1.8f)*(.43f+.035f*(I%5))+float(I)/RitualSparkCount);
        const double A=I*2.399963+T*(2.0+.17*(I%7))+P*5.0;
        const double Radius=10.0+P*(55.0+12.0*(I%7));
        const FVector Pos=RitualOutlet+FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,620.0*P*Beam);
        const double Fade=FMath::Sin(PI*P);
        const double Size=(.028+.013*(I%4))*Fade;
        Pose(SparkStart+I,Pos,FRotator(12*FMath::Sin(A),0,0),FVector(Size,Size,Size*(2.0+I%3)),Beam>.01f && Fade>.02);
    }
    // Curved tangential streaks spiral inward across the dark portal face. Position
    // and length evolve continuously; fade by shrinking at the ends of each orbit.
    for (int32 I=0;I<RitualFlowCount;++I)
    {
        const double P=FMath::Frac((T-3.35f)*(.35f+.03f*(I%4))+float(I)/RitualFlowCount);
        const double R=.94-.78*P;
        const double A=I*2.399963+T*1.7+P*4.7;
        const double Fade=FMath::Sin(PI*P);
        const double Length=.12*Fade;
        Link(FlowStart+I,Rim(A,R,9),Rim(A+Length,R-.025*Fade,9),
            (1.5+2.5*Fade)*Open,bPortal && Open>.05f && Fade>.03);
    }
    if (RitualLight)
    {
        RitualLight->SetWorldLocation(RitualOutlet+FVector(0,0,130+110*Open));
        RitualLight->SetIntensity(Beam*(10000.f+22000.f*Open+18000.f*Surge)*Pulse);
    }
    if (T>=RitualTravelTime)
    {
        bRitualTravelIssued=true;
        if (!bRitualPreview)
            if (auto* State=GetWorld()->GetGameState<ANativeShardGameState>()) State->CompleteEscape();
        UGameplayStatics::OpenLevel(this,FName(RitualWakeMap));
    }
}
