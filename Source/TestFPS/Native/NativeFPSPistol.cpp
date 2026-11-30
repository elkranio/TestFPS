#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "NativePickup.h"
#include "NativeTrainingDummy.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RotationMatrix.h"
#include "Materials/MaterialInterface.h"

namespace
{
float BaseCone(const ANativePickup* Item)
{
    return FMath::Clamp(Item->BaseSpreadDeg,0.f,15.f);
}
float MaxCone(const ANativePickup* Item)
{
    return FMath::Clamp(Item->MaxSpreadDeg,BaseCone(Item),15.f);
}
float RecoveredPenalty(const ANativePickup* Item, double Now)
{
    const double Age = FMath::Max(0.0,Now-Item->LastFirearmShot-FMath::Max(0.f,Item->SpreadRecoveryDelay));
    return FMath::Clamp(Item->FirearmPenalty-static_cast<float>(Age)*FMath::Max(0.f,Item->SpreadRecoveryPerSec),0.f,MaxCone(Item)-BaseCone(Item));
}
}

void ANativeFPSCharacter::SetFirearmView(ANativePickup* Item)
{
    // Reset slide translation even when switching to a non-pistol item.
    HeldDetail->SetRelativeLocation(FVector::ZeroVector);
    WeaponShotAge = 10.f;
    if (HeldHand) HeldHand->SetVisibility(false);
    if (HeldFlash) HeldFlash->SetVisibility(false);
    if (HeldFlashLight) HeldFlashLight->SetVisibility(false);
    if (!Item || !Item->IsFirearm()) return;
    auto MakePart = [this]()
    {
        auto* Part = NewObject<UStaticMeshComponent>(this);
        Part->SetupAttachment(HeldItemRoot);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->SetOnlyOwnerSee(true);
        Part->bAffectDistanceFieldLighting = false;
        Part->SetVisibility(false);
        AddInstanceComponent(Part);
        Part->RegisterComponent();
        return Part;
    };
    if (!HeldHand) HeldHand = MakePart();
    if (!HeldFlash) HeldFlash = MakePart();
    if (!HeldFlashLight)
    {
        HeldFlashLight = NewObject<UPointLightComponent>(this);
        HeldFlashLight->SetupAttachment(HeldItemRoot);
        HeldFlashLight->SetMobility(EComponentMobility::Movable);
        HeldFlashLight->SetIntensityUnits(ELightUnits::Lumens);
        HeldFlashLight->SetIntensity(1400.f);
        HeldFlashLight->SetAttenuationRadius(230.f);
        HeldFlashLight->SetLightColor(FLinearColor(1.f,.62f,.22f));
        HeldFlashLight->SetCastShadows(false);
        HeldFlashLight->SetVisibility(false);
        AddInstanceComponent(HeldFlashLight);
        HeldFlashLight->RegisterComponent();
    }
    HeldHand->SetStaticMesh(Item->PistolHandMesh);
    HeldHand->SetRelativeRotation(Item->MainMesh->GetRelativeRotation());
    HeldFlash->SetStaticMesh(Item->PistolFlashMesh);
    HeldFlash->SetRelativeLocation(Item->PistolMuzzle);
    HeldFlash->SetRelativeRotation(Item->MainMesh->GetRelativeRotation());
    HeldFlashLight->SetRelativeLocation(Item->PistolMuzzle);
}

void ANativeFPSCharacter::PlayWeaponShot(const ANativePickup* Item)
{
    if (!IsHeldItemReady(Item) || !Item->IsFirearm()) return;
    WeaponShotAge=0.f;
    UpdateFirearmView(Item,0.f);
}

void ANativeFPSCharacter::UpdateFirearmView(const ANativePickup* Item, float)
{
    if (!Item) return;
    const bool bVisible = EquipAlpha>0.f;
    // Slide moves along the canonical camera-forward axis, independently of the import yaw.
    const float Slide = FMath::Max(0.f,1.f-WeaponShotAge/.085f);
    HeldDetail->SetRelativeLocation(FVector((Item->ItemKind==EShardItem::Rifle?-1.8f:-3.2f)*Slide,0,0));
    if (HeldHand) HeldHand->SetVisibility(bVisible && HeldHand->GetStaticMesh()!=nullptr);
    const bool bFlash = bVisible && WeaponShotAge<.045f;
    if (HeldFlash) HeldFlash->SetVisibility(bFlash && HeldFlash->GetStaticMesh()!=nullptr);
    if (HeldFlashLight) HeldFlashLight->SetVisibility(bFlash);
}

void ANativeFPSPlayerController::InitializeFirearmLoadout()
{
    if (bFirearmLoadoutInitialized || !GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")) ||
        !IsValid(GetPawn()) || Inventory.Num()!=InventoryCapacity) return;
    bFirearmLoadoutInitialized = true;
    // Explicit order, independent of the actor iterator: sidearm then rifle.
    for (EShardItem Kind : {EShardItem::Pistol, EShardItem::Rifle})
    {
        for (TActorIterator<ANativePickup> It(GetWorld()); It; ++It)
        {
            if (It->ItemKind!=Kind || It->IsStored()) continue;
            ANativePickup* StartingItem = *It;
            TryPickup(StartingItem);
            const int32 Slot = Inventory.IndexOfByPredicate([StartingItem](const TWeakObjectPtr<ANativePickup>& Entry)
                { return Entry.Get()==StartingItem; });
            if (Slot!=INDEX_NONE && EquippedSlot==INDEX_NONE) EquippedSlot = Slot;
            break;
        }
    }
}

void ANativeFPSPlayerController::StopFire()
{
    AutomaticFireItem.Reset();
}

void ANativeFPSPlayerController::TickAutomaticFire()
{
    ANativePickup* Item = AutomaticFireItem.Get();
    if (!Item) return;
    auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    if (!GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")) || bTraversalLocked || Item!=GetEquippedItem() || !Item->IsFirearm() || !Item->bAutomaticFire || !IsValid(ControlledPawn))
    {
        StopFire();
        return;
    }
    if (ControlledPawn->IsHeldItemReady(Item)) FireWeapon(Item,ControlledPawn);
}

float ANativeFPSPlayerController::GetFirearmSpreadDegrees() const
{
    const ANativePickup* Item = GetEquippedItem();
    if (bTraversalLocked || !GetWorld() || !Item || !Item->IsFirearm()) return -1.f;
    const auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    const float Factor = ControlledPawn && ControlledPawn->bIsCrouched ? FMath::Clamp(Item->CrouchSpreadMultiplier,0.f,1.f) : 1.f;
    // Stance scales the accumulated penalty; aiming scales the resulting cone.
    // Neither changes the underlying penalty or cooldown. HUD and shot use this same result.
    const float Cone = BaseCone(Item)+RecoveredPenalty(Item,GetWorld()->GetTimeSeconds())*Factor;
    const float AimAlpha = ControlledPawn ? ControlledPawn->GetAimAlpha() : 0.f;
    return Cone*FMath::Lerp(1.f,FMath::Clamp(Item->AimSpreadMultiplier,.1f,1.f),AimAlpha);
}

void ANativeFPSPlayerController::FireWeapon(ANativePickup* Item, ANativeFPSCharacter* ControlledPawn)
{
    if (!IsValid(Item) || !IsValid(ControlledPawn) || !GetWorld() ||
        !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"))) return;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now-Item->LastFirearmShot < FMath::Max(.05f,Item->FireInterval)) return;
    const float Spread = GetFirearmSpreadDegrees();
    if (Spread<0.f) return;
    FVector Eye; FRotator View;
    GetPlayerViewPoint(Eye,View);
    const FVector Direction = FMath::VRandCone(View.Vector(),FMath::DegreesToRadians(Spread));
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(FirearmShot),true,ControlledPawn);
    Params.AddIgnoredActor(Item);
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Direction*10000.f,ECC_Visibility,Params);
    Item->FirearmPenalty = FMath::Clamp(RecoveredPenalty(Item,Now)+FMath::Max(0.f,Item->SpreadAddPerShot),0.f,MaxCone(Item)-BaseCone(Item));
    Item->LastFirearmShot = Now;
    ControlledPawn->PlayWeaponShot(Item);
    FRotator Aim = GetControlRotation();
    Aim.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch)+Item->RecoilPitch,-85.0,85.0);
    Aim.Yaw = FRotator::NormalizeAxis(Aim.Yaw+FMath::FRandRange(-Item->RecoilYawJitter,Item->RecoilYawJitter));
    SetControlRotation(Aim);
    if (bHit)
        if (auto* Dummy = Cast<ANativeTrainingDummy>(Hit.GetActor()))
        {
            const FString Feedback = Dummy->ReceiveTrainingHit(Hit,Item->Damage);
            if (!Feedback.IsEmpty()) ShowInteractionNotice(Feedback);
            return; // moving target gets a local reaction, not a floating wall mark
        }
    if (!bHit || !Item->PistolImpactMesh) return;
    // Tiny nonblocking surface mark; lifespan bounds actor count even during continuous testing.
    auto SpawnImpact = [this,Item,&Hit](float Offset, const FVector& Scale, float Life, UMaterialInterface* Material)
    {
        auto* FX = GetWorld()->SpawnActor<AStaticMeshActor>(Hit.ImpactPoint+Hit.ImpactNormal*Offset,
            FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator());
        if (!FX) return;
        auto* Part = FX->GetStaticMeshComponent();
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(false);
        Part->bAffectDistanceFieldLighting = false;
        FX->SetActorEnableCollision(false);
        Part->SetStaticMesh(Item->PistolImpactMesh);
        if (Material) Part->SetMaterial(0,Material);
        FX->SetActorScale3D(Scale);
        FX->SetLifeSpan(Life);
    };
    SpawnImpact(.22f,FVector(.045,.045,.008),12.f,Item->PistolImpactMaterial);
    if (Item->PistolFlashMesh)
        SpawnImpact(1.8f,FVector(.065,.065,.045),.075f,Item->PistolFlashMesh->GetMaterial(0));
}
