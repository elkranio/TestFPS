#include "NativeStove.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

void ANativeStove::StartFireFX()
{
    BurnAge = 0.f;
    FireLight->SetVisibility(true);
    FireLight->SetIntensity(FireLightLumens);
    if (!FXPlane || !FlameMaterial || !ChimneySmokeMaterial)
        UE_LOG(LogTemp, Warning, TEXT("[Stove] Missing FX assets; run Tools/ue.sh stove-fx"));
    auto CreateSprites = [this](UMaterialInterface* Material, int32 Count,
        TArray<TObjectPtr<UStaticMeshComponent>>& Sprites,
        TArray<TObjectPtr<UMaterialInstanceDynamic>>& Instances)
    {
        if (!FXPlane || !Material) return;
        for (int32 I=0; I<Count; ++I)
        {
            auto* Sprite = NewObject<UStaticMeshComponent>(this);
            Sprite->SetupAttachment(GetRootComponent());
            Sprite->SetMobility(EComponentMobility::Movable);
            Sprite->SetStaticMesh(FXPlane);
            Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Sprite->SetGenerateOverlapEvents(false);
            Sprite->SetCastShadow(false);
            Sprite->SetVisibility(false);
            AddInstanceComponent(Sprite);
            Sprite->RegisterComponent();
            Sprites.Add(Sprite);
            Instances.Add(Sprite->CreateDynamicMaterialInstance(0,Material));
        }
    };
    CreateSprites(FlameMaterial.Get(),9,Flames,FlameMIDs);
    CreateSprites(ChimneySmokeMaterial.Get(),18,SmokePuffs,SmokeMIDs);
    UpdateFireFX(0.f);
}

void ANativeStove::UpdateFireFX(float DeltaSeconds)
{
    BurnAge += DeltaSeconds;
    const float Flicker = .86f+.09f*FMath::Sin(BurnAge*13.f)+.05f*FMath::Sin(BurnAge*23.f);
    // The light is just outside the aperture, so hide it as the leaf closes.
    // Fuel and combustion continue regardless of leaf position.
    const float Aperture = FMath::Clamp(Angle/FMath::Max(1.f,OpenDegrees),0.f,1.f);
    FireLight->SetIntensity(FireLightLumens*Flicker*Aperture*(bRitualFlame?2.f:1.f));
    if (bRitualFlame) FireLight->SetLightColor(FLinearColor(.18f,.65f,1.f));
    FireLight->SetVisibility(Aperture>.01f);
    const auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    FVector CameraPosition; FRotator CameraRotation;
    PC->GetPlayerViewPoint(CameraPosition,CameraRotation);
    const FVector Right(-LocalFront.Y,LocalFront.X,0);
    for (int32 I=0; I<Flames.Num(); ++I)
    {
        const bool bCore = I%3==0;
        const float T = FMath::Frac(BurnAge*(1.1f+.08f*(I%3))+float(I)/Flames.Num());
        const float Sway = FMath::Sin(BurnAge*8.f+I*2.4f);
        const FVector Local = LocalFront*(35.f+6.f*(I%3))+Right*((I/3-1)*11.f+Sway*2.f)
            +FVector(0,0,74.f+T*13.f);
        const FVector Position = GetActorTransform().TransformPosition(Local);
        auto* Sprite = Flames[I].Get();
        Sprite->SetWorldLocation(Position);
        FVector ToCamera = CameraPosition-Position;
        ToCamera.Z=0; // upright flame cards, avoid flipping when viewed from above
        if (!ToCamera.IsNearlyZero()) Sprite->SetWorldRotation(FRotationMatrix::MakeFromZY(ToCamera.GetSafeNormal(),FVector::UpVector).Rotator());
        const float Width = (bCore?.13f:.22f)*(1.f-.35f*T);
        const float Height = (bCore?.21f:.31f)*(.80f+.20f*FMath::Sin(PI*T));
        Sprite->SetWorldScale3D(FVector(Width,Height,1));
        if (FlameMIDs[I])
        {
            FlameMIDs[I]->SetVectorParameterValue(TEXT("Tint"),bRitualFlame ? (bCore?FLinearColor(2.f,6.f,10.f):FLinearColor(.18f,2.f,8.f)) : (bCore?FLinearColor(5.f,2.6f,.50f):FLinearColor(4.f,.65f,.055f)));
            FlameMIDs[I]->SetScalarParameterValue(TEXT("Opacity"),FMath::Sin(PI*T)*.92f);
        }
        Sprite->SetVisibility(Aperture>.01f);
    }
    const FVector Outlet = GetActorTransform().TransformPosition(ChimneyOutlet);
    for (int32 I=0; I<SmokePuffs.Num(); ++I)
    {
        const float T = FMath::Frac(FMath::Max(0.f,BurnAge*.19f-float(I)/SmokePuffs.Num()));
        const float A = I*2.399963f+T*1.1f;
        const float Spread = 9.f+T*38.f;
        const FVector Position = Outlet+FVector(110.f*T+FMath::Cos(A)*Spread,FMath::Sin(A)*Spread,15.f+T*280.f);
        auto* Sprite = SmokePuffs[I].Get();
        Sprite->SetWorldLocation(Position);
        const FVector Normal = (CameraPosition-Position).GetSafeNormal();
        if (!Normal.IsNearlyZero()) Sprite->SetWorldRotation(FRotationMatrix::MakeFromZ(Normal).Rotator());
        const float Size = .42f+1.05f*T;
        Sprite->SetWorldScale3D(FVector(Size,Size,Size));
        if (SmokeMIDs[I]) SmokeMIDs[I]->SetScalarParameterValue(TEXT("Opacity"),ChimneySmokeOpacity*FMath::Sin(PI*T));
        Sprite->SetVisibility(!bRitualFlame && ChimneySmokeOpacity>0.f && BurnAge>=(float(I)/SmokePuffs.Num())/ .19f);
    }
}
