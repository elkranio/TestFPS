#include "NativeFPSCharacter.h"
#include "NativePickup.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
constexpr float EquipSeconds = .24f;
constexpr float HolsterSeconds = .17f;
constexpr float WindupEnd = .19f;
constexpr float ImpactTime = .32f;
constexpr float SwingEnd = .66f;
float Ease(float T) { T = FMath::Clamp(T,0.f,1.f); return T*T*(3.f-2.f*T); }
}

void ANativeFPSCharacter::SetHeldItemMeshes(ANativePickup* Item)
{
    DisplayedItem = Item;
    auto CopyMesh = [](UStaticMeshComponent* Dest, const UStaticMeshComponent* Source)
    {
        Dest->SetStaticMesh(Source ? Source->GetStaticMesh() : nullptr);
        if (Source)
            for (int32 I=0; I<Source->GetNumMaterials(); ++I) Dest->SetMaterial(I,Source->GetMaterial(I));
        Dest->SetVisibility(false);
    };
    CopyMesh(HeldMain,Item ? Item->MainMesh.Get() : nullptr);
    CopyMesh(HeldDetail,Item ? Item->DetailMesh.Get() : nullptr);
    SetFirearmView(Item);
}

void ANativeFPSCharacter::ClearHeldItemView()
{
    EquipAlpha = 0.f;
    SwingAge = -1.f;
    WalkPhase = BobWeight = 0.f;
    HeldMain->SetVisibility(false);
    HeldDetail->SetVisibility(false);
    if (HeldHand) HeldHand->SetVisibility(false);
    if (HeldFlash) HeldFlash->SetVisibility(false);
    if (HeldFlashLight) HeldFlashLight->SetVisibility(false);
    WeaponShotAge = 10.f;
    if (DisplayedItem.IsValid() || HeldMain->GetStaticMesh() || HeldDetail->GetStaticMesh()) SetHeldItemMeshes(nullptr);
    DisplayedItem.Reset();
}

bool ANativeFPSCharacter::IsHeldItemReady(const ANativePickup* Item) const
{
    return Item && DisplayedItem.Get()==Item && EquipAlpha>=.98f && SwingAge<0.f;
}

void ANativeFPSCharacter::StartAxeSwing(const ANativePickup* Item)
{
    if (IsHeldItemReady(Item) && Item->ItemKind==EShardItem::Axe) SwingAge = 0.f;
}

bool ANativeFPSCharacter::UpdateHeldItemView(ANativePickup* Desired, float DeltaSeconds)
{
    // Only a local visual. World item stays stored, with collision disabled.
    if (!IsLocallyControlled()) { ClearHeldItemView(); return false; }
    if (!IsValid(Desired) || !Desired->IsStored() ||
        (Desired->ItemKind!=EShardItem::Axe && Desired->ItemKind!=EShardItem::Matches && Desired->ItemKind!=EShardItem::Firewood && Desired->ItemKind!=EShardItem::Crystal && !Desired->IsFirearm())) Desired = nullptr;
    if (!DisplayedItem.IsValid() && (HeldMain->GetStaticMesh() || HeldDetail->GetStaticMesh())) ClearHeldItemView();
    if (DisplayedItem.Get()!=Desired)
    {
        SwingAge = -1.f; // switching/holstering cancels any pending impact
        EquipAlpha = FMath::Max(0.f,EquipAlpha-DeltaSeconds/HolsterSeconds);
        if (EquipAlpha<=0.f) SetHeldItemMeshes(Desired);
    }
    if (DisplayedItem.Get()==Desired && Desired)
        EquipAlpha = FMath::Min(1.f,EquipAlpha+DeltaSeconds/EquipSeconds);
    const ANativePickup* Item = DisplayedItem.Get();
    if (!Item) return false;

    const bool bAxe = Item->ItemKind==EShardItem::Axe;
    const bool bWood = Item->ItemKind==EShardItem::Firewood;
    const bool bCrystal = Item->ItemKind==EShardItem::Crystal;
    const bool bFirearm = Item->IsFirearm();
    const bool bRifle = Item->ItemKind==EShardItem::Rifle;
    const float Speed = static_cast<float>(GetVelocity().Size2D());
    const float TargetBob = GetCharacterMovement()->IsMovingOnGround() ? FMath::Clamp(Speed/350.f,0.f,1.f) : 0.f;
    BobWeight = FMath::FInterpTo(BobWeight,TargetBob,DeltaSeconds,8.f);
    WalkPhase = FMath::Fmod(WalkPhase+DeltaSeconds*(8.f+Speed*.014f),2.f*PI);
    const float Raise = Ease(EquipAlpha);
    // Small, camera-relative meshes avoid a giant world-scale axe filling the view.
    const float FovScale = FMath::Tan(FMath::DegreesToRadians(FirstPersonCamera->FieldOfView*.5f));
    FVector Position = bAxe ? FVector(38,23*FovScale,-24*FovScale) : (bWood ? FVector(40,23*FovScale,-22*FovScale) : (bCrystal ? FVector(38,21*FovScale,-22*FovScale) : FVector(32,19*FovScale,-12*FovScale)));
    const float WeaponAim = bFirearm ? GetAimAlpha() : 0.f;
    if (bFirearm) Position = FVector(38,FMath::Lerp(19.f,9.f,WeaponAim)*FovScale,
        FMath::Lerp(-25.f,-20.f,WeaponAim)*FovScale);
    if (bRifle) Position = FVector(48,FMath::Lerp(20.f,10.f,WeaponAim)*FovScale,
        FMath::Lerp(-27.f,-22.f,WeaponAim)*FovScale);
    Position.Z -= (1.f-Raise)*30.f;
    const float AimBob = FMath::Lerp(1.f,.45f,WeaponAim);
    Position.Y += FMath::Cos(WalkPhase)*BobWeight*1.1f*AimBob;
    Position.Z += FMath::Sin(WalkPhase)*BobWeight*.75f*AimBob;
    FRotator Pose = bAxe ? FRotator(-8,12,-10) : (bWood ? FRotator(12,-18,-10) : (bCrystal ? FRotator(12,0,-12) : FRotator(65,0,-12)));
    if (bFirearm)
    {
        WeaponShotAge = FMath::Min(10.f,WeaponShotAge+DeltaSeconds);
        const float Kick = FMath::Max(0.f,1.f-WeaponShotAge/(bRifle?.10f:.15f));
        Position.X -= (bRifle?2.4f:4.f)*Kick*Kick;
        Pose = FRotator(2.f+(bRifle?5.f:14.f)*Kick*Kick,FMath::Lerp(-5.f,-1.f,WeaponAim),FMath::Lerp(-3.f,0.f,WeaponAim));
    }
    Pose.Roll -= (1.f-Raise)*22.f;
    bool bImpact = false;
    if (SwingAge>=0.f && bAxe)
    {
        const float OldAge = SwingAge;
        SwingAge = FMath::Min(SwingEnd,SwingAge+DeltaSeconds);
        bImpact = OldAge<ImpactTime && SwingAge>=ImpactTime;
        float Pitch=0.f, Roll=0.f, Forward=0.f, Side=0.f, Down=0.f;
        if (SwingAge<WindupEnd)
        {
            const float T=Ease(SwingAge/WindupEnd);
            Pitch=32.f*T; Roll=-24.f*T; Forward=-5.f*T; Side=4.f*T; Down=2.f*T;
        }
        else if (SwingAge<ImpactTime)
        {
            const float T=Ease((SwingAge-WindupEnd)/(ImpactTime-WindupEnd));
            Pitch=FMath::Lerp(32.f,-54.f,T); Roll=FMath::Lerp(-24.f,48.f,T);
            Forward=FMath::Lerp(-5.f,13.f,T); Side=FMath::Lerp(4.f,-11.f,T); Down=FMath::Lerp(2.f,-7.f,T);
        }
        else
        {
            const float T=1.f-Ease((SwingAge-ImpactTime)/(SwingEnd-ImpactTime));
            Pitch=-54.f*T; Roll=48.f*T; Forward=13.f*T; Side=-11.f*T; Down=-7.f*T;
        }
        Pose.Pitch+=Pitch; Pose.Roll+=Roll*.25f;
        // At impact the head profile lies in the forward/up chopping plane.
        Pose.Yaw*=1.f-Ease(SwingAge/WindupEnd);
        Position+=FVector(Forward,Side,Down);
        if (SwingAge>=SwingEnd) SwingAge=-1.f;
    }
    HeldItemRoot->SetRelativeLocation(Position);
    HeldItemRoot->SetRelativeRotation(Pose);
    HeldItemRoot->SetRelativeScale3D(FVector(bAxe?.42f:(bWood?.62f:(bCrystal?.8f:1.45f))));
    if (bFirearm) HeldItemRoot->SetRelativeScale3D(FVector(bRifle?.72:.95));
    // FBX may swap X/Y. Aim the offset cutting edge along camera +X,
    // not the broad cheek toward the target.
    float MeshYaw=0.f;
    if (bAxe && HeldDetail->GetStaticMesh())
    {
        const auto Bounds = HeldDetail->GetStaticMesh()->GetBounds();
        const FVector E = Bounds.BoxExtent;
        const FVector O = Bounds.Origin;
        const FVector Blade = E.X>E.Y ? FVector(FMath::Sign(O.X),0,0) : FVector(0,FMath::Sign(O.Y),0);
        MeshYaw = -Blade.Rotation().Yaw;
    }
    if (bFirearm) MeshYaw = Item->MainMesh->GetRelativeRotation().Yaw;
    HeldMain->SetRelativeRotation(FRotator(0,MeshYaw,0));
    HeldDetail->SetRelativeRotation(FRotator(0,MeshYaw,0));
    HeldMain->SetVisibility(EquipAlpha>0.f && HeldMain->GetStaticMesh()!=nullptr);
    HeldDetail->SetVisibility(EquipAlpha>0.f && HeldDetail->GetStaticMesh()!=nullptr);
    UpdateFirearmView(bFirearm ? Item : nullptr,DeltaSeconds);
    return bImpact;
}
