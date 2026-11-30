#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerSettings.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

ANativeFPSCharacter::ANativeFPSCharacter()
{
    GetCapsuleComponent()->InitCapsuleSize(34.0f, 96.0f);
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = true;
    bUseControllerRotationRoll = false;

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
    FirstPersonCamera->bUsePawnControlRotation = true;

    HeldItemRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HeldItemRoot"));
    HeldItemRoot->SetupAttachment(FirstPersonCamera);
    auto SetupHeldMesh = [this](UStaticMeshComponent* HeldMeshComponent)
    {
        HeldMeshComponent->SetupAttachment(HeldItemRoot);
        HeldMeshComponent->SetMobility(EComponentMobility::Movable);
        HeldMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        HeldMeshComponent->SetGenerateOverlapEvents(false);
        HeldMeshComponent->SetCastShadow(false);
        HeldMeshComponent->SetOnlyOwnerSee(true);
        HeldMeshComponent->SetVisibility(false);
    };
    HeldMain = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldItemMain"));
    HeldDetail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldItemDetail"));
    SetupHeldMesh(HeldMain);
    SetupHeldMesh(HeldDetail);

    Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
    Flashlight->SetupAttachment(FirstPersonCamera);
    Flashlight->SetRelativeLocation(FVector(3.f, 0.f, -8.f));
    Flashlight->SetMobility(EComponentMobility::Movable);
    Flashlight->SetIntensityUnits(ELightUnits::Lumens);
    Flashlight->SetIntensity(900.f);
    Flashlight->SetAttenuationRadius(1800.f);
    Flashlight->SetInnerConeAngle(18.f);
    Flashlight->SetOuterConeAngle(38.f);
    Flashlight->SetCastShadows(true);
    Flashlight->SetVisibility(false);

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->bUseControllerDesiredRotation = false;
    Movement->AirControl = 0.35f;
    Movement->MaxStepHeight = 35.0f;
}

void ANativeFPSCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (const ANativeFPSPlayerSettings* Settings = ANativeFPSPlayerSettings::FindInWorld(GetWorld()))
    {
        WalkSpeed = Settings->WalkSpeed;
        SprintSpeed = Settings->SprintSpeed;
        JumpSpeed = Settings->JumpSpeed;
        EyeHeight = Settings->EyeHeight;
        FieldOfView = Settings->FieldOfView;
        Flashlight->SetIntensity(FMath::Max(0.f, Settings->FlashlightIntensity));
        Flashlight->SetAttenuationRadius(FMath::Max(100.f, Settings->FlashlightRange));
        const float OuterAngle = FMath::Clamp(Settings->FlashlightOuterAngle, 5.f, 80.f);
        Flashlight->SetInnerConeAngle(0.f);
        Flashlight->SetOuterConeAngle(OuterAngle);
        Flashlight->SetInnerConeAngle(FMath::Clamp(Settings->FlashlightInnerAngle, 0.f, OuterAngle));
        UE_LOG(LogTemp, Display, TEXT("NativeFPS: movement and camera settings from level actor"));
    }
    if (GetWorld() && GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")))
    {
        auto* MoveComp = GetCharacterMovement();
        MoveComp->GetNavAgentPropertiesRef().bCanCrouch = true;
        MoveComp->SetCrouchedHalfHeight(FMath::Clamp(CrouchHalfHeight,35.f,95.f));
        MoveComp->MaxWalkSpeedCrouched = FMath::Max(1.f,CrouchSpeed);
    }
    SetSprinting(false);
    UE_LOG(LogTemp, Display, TEXT("NativeFPS: pawn ready (walk=%.0f sprint=%.0f cm/s)"), WalkSpeed, SprintSpeed);
    GetCharacterMovement()->JumpZVelocity = FMath::Max(0.0f, JumpSpeed);
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, FMath::Clamp(EyeHeight, -80.0f, 90.0f)));
    FirstPersonCamera->SetFieldOfView(FMath::Clamp(FieldOfView, 60.0f, 120.0f));
}

void ANativeFPSCharacter::ToggleFlashlight()
{
    Flashlight->SetVisibility(!Flashlight->IsVisible());
}

void ANativeFPSCharacter::SetSprinting(bool bSprinting)
{
    const float Speed = bSprinting && !bIsCrouched && !GetCharacterMovement()->bWantsToCrouch ? SprintSpeed : WalkSpeed;
    const float NewSpeed = FMath::Max(0.0f, Speed);
    if (!FMath::IsNearlyEqual(GetCharacterMovement()->MaxWalkSpeed, NewSpeed))
    {
        GetCharacterMovement()->MaxWalkSpeed = NewSpeed;
        UE_LOG(LogTemp, Display, TEXT("NativeFPS: MaxWalkSpeed=%.0f cm/s"), NewSpeed);
    }
}

void ANativeFPSCharacter::SetCombatCrouch(bool bRequested)
{
    if (!GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"))) return;
    if (bRequested)
    {
        StopJumping();
        Crouch();
        SetSprinting(false);
    }
    else UnCrouch(); // CharacterMovement retries if standing would overlap a ceiling.
}

void ANativeFPSCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnStartCrouch(HalfHeightAdjust,ScaledHalfHeightAdjust);
    // The capsule base stays fixed on ground. Counter its instant center shift.
    if (GetCharacterMovement()->IsMovingOnGround())
        FirstPersonCamera->SetRelativeLocation(FirstPersonCamera->GetRelativeLocation()+FVector(0,0,HalfHeightAdjust));
}

void ANativeFPSCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnEndCrouch(HalfHeightAdjust,ScaledHalfHeightAdjust);
    if (GetCharacterMovement()->IsMovingOnGround())
        FirstPersonCamera->SetRelativeLocation(FirstPersonCamera->GetRelativeLocation()-FVector(0,0,HalfHeightAdjust));
}

void ANativeFPSCharacter::UpdateCrouchCamera(float DeltaSeconds)
{
    if (!GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"))) return;
    FVector Offset = FirstPersonCamera->GetRelativeLocation();
    const float Goal = bIsCrouched ? FMath::Clamp(CrouchEyeHeight,-20.f,50.f) : FMath::Clamp(EyeHeight,-80.f,90.f);
    Offset.Z = FMath::FInterpTo(static_cast<float>(Offset.Z),Goal,DeltaSeconds,FMath::Max(1.f,CrouchCameraResponse));
    FirstPersonCamera->SetRelativeLocation(Offset);
}

void ANativeFPSCharacter::UpdateCombatAim(bool bRequested, float DeltaSeconds)
{
    if (!GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"))) return;
    const float Step = FMath::Max(0.f,DeltaSeconds)/FMath::Max(.05f,AimTransitionSeconds);
    const float Next = FMath::Clamp(AimProgress+(bRequested ? Step : -Step),0.f,1.f);
    if (Next==AimProgress) return;
    AimProgress = Next;
    const float HipFov = FMath::Clamp(FieldOfView,60.f,120.f);
    const float AimFov = FMath::Clamp(AimFieldOfView,35.f,HipFov);
    FirstPersonCamera->SetFieldOfView(FMath::Lerp(HipFov,AimFov,GetAimAlpha()));
}
