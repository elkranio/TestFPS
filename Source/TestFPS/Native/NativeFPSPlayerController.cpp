#include "NativeFPSPlayerController.h"
#include "NativeFPSCharacter.h"
#include "NativeHutInteraction.h"
#include "NativeShade.h"
#include "NativeShadeDialogue.h"
#include "NativeShardGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "NativeFPSPlayerSettings.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "Math/RotationMatrix.h"

void ANativeFPSPlayerController::BeginPlay()
{
    Super::BeginPlay();
    const ANativeFPSPlayerSettings* Settings = ANativeFPSPlayerSettings::FindInWorld(GetWorld());
    if (Settings)
    {
        MouseSensitivity = FMath::Max(0.001f, Settings->MouseSensitivity);
        bInvertMouseY = Settings->bInvertMouseY;
    }
    UE_LOG(LogTemp, Display, TEXT("NativeFPS: mouse sensitivity=%.3f (%s)"), MouseSensitivity,
        Settings ? TEXT("level actor") : TEXT("config defaults"));
}

void ANativeFPSPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
    ULocalPlayer* LocalPlayer = GetLocalPlayer();
    UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer
        ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer) : nullptr;
    if (!Input || !Subsystem)
    {
        UE_LOG(LogTemp, Error, TEXT("NativeFPS: Enhanced Input component or local subsystem unavailable"));
        return;
    }
    if (MappingContext)
    {
        return;
    }

    MappingContext = NewObject<UInputMappingContext>(this);
    auto MakeAction = [this](const FKey& Key, EInputActionValueType Type)
    {
        UInputAction* Action = NewObject<UInputAction>(this);
        Action->ValueType = Type;
        RuntimeActions.Add(Action);
        MappingContext->MapKey(Action, Key);
        return Action;
    };

    // Independent digital actions allow opposing directions to cancel normally.
    Input->BindAction(MakeAction(EKeys::W, EInputActionValueType::Boolean), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::MoveForward);
    Input->BindAction(MakeAction(EKeys::S, EInputActionValueType::Boolean), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::MoveBackward);
    Input->BindAction(MakeAction(EKeys::D, EInputActionValueType::Boolean), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::MoveRight);
    Input->BindAction(MakeAction(EKeys::A, EInputActionValueType::Boolean), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::MoveLeft);
    Input->BindAction(MakeAction(EKeys::Mouse2D, EInputActionValueType::Axis2D), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::Look);

    UInputAction* Sprint = MakeAction(EKeys::LeftShift, EInputActionValueType::Boolean);
    Input->BindAction(Sprint, ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::StartSprint);
    Input->BindAction(Sprint, ETriggerEvent::Completed, this, &ANativeFPSPlayerController::StopSprint);
    Input->BindAction(Sprint, ETriggerEvent::Canceled, this, &ANativeFPSPlayerController::StopSprint);

    UInputAction* Jump = MakeAction(EKeys::SpaceBar, EInputActionValueType::Boolean);
    Input->BindAction(Jump, ETriggerEvent::Started, this, &ANativeFPSPlayerController::StartJump);
    Input->BindAction(Jump, ETriggerEvent::Completed, this, &ANativeFPSPlayerController::StopJump);
    Input->BindAction(Jump, ETriggerEvent::Canceled, this, &ANativeFPSPlayerController::StopJump);

    Input->BindAction(MakeAction(EKeys::E, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::UseFocused);
    Input->BindAction(MakeAction(EKeys::F, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::ToggleFlashlight);
    Input->BindAction(MakeAction(EKeys::One, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::AdvanceDialogue);
    Subsystem->AddMappingContext(MappingContext, 0);
    UE_LOG(LogTemp, Display, TEXT("NativeFPS: runtime input mapping ready"));
}

void ANativeFPSPlayerController::RemoveMapping()
{
    if (MappingContext)
    {
        if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
        {
            if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
            {
                Subsystem->RemoveMappingContext(MappingContext);
            }
        }
    }
}

void ANativeFPSPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (FocusedActor.IsValid()) FocusedActor->SetFocused(false);
    FocusedActor.Reset();
    FocusedShade.Reset();
    DialogueShade.Reset();
    DialogueStep = INDEX_NONE;
    RemoveMapping();
    Super::EndPlay(EndPlayReason);
}

void ANativeFPSPlayerController::MoveForward()  { Move(1.0f, 0.0f); }
void ANativeFPSPlayerController::MoveBackward() { Move(-1.0f, 0.0f); }
void ANativeFPSPlayerController::MoveRight()    { Move(0.0f, 1.0f); }
void ANativeFPSPlayerController::MoveLeft()     { Move(0.0f, -1.0f); }

void ANativeFPSPlayerController::Move(float Forward, float Right)
{
    if (bTraversalLocked) return;
    if (ANativeFPSCharacter* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn()))
    {
        const FRotator YawOnly(0.0f, GetControlRotation().Yaw, 0.0f);
        ControlledCharacter->AddMovementInput(YawOnly.Vector(), Forward);
        ControlledCharacter->AddMovementInput(FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y), Right);
    }
}

void ANativeFPSPlayerController::Look(const FInputActionValue& Value)
{
    if (bTraversalLocked || !GetPawn() || IsLookInputIgnored())
    {
        return;
    }
    const FVector2D Delta = Value.Get<FVector2D>();
    FRotator Rotation = GetControlRotation();
    Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + Delta.X * MouseSensitivity);
    const float PitchSign = bInvertMouseY ? -1.0f : 1.0f;
    Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + Delta.Y * MouseSensitivity * PitchSign, -85.0, 85.0);
    Rotation.Roll = 0.0f;
    SetControlRotation(Rotation);
}

void ANativeFPSPlayerController::StartSprint()
{
    if (bTraversalLocked) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) { ControlledCharacter->SetSprinting(true); }
}

void ANativeFPSPlayerController::StopSprint()
{
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) { ControlledCharacter->SetSprinting(false); }
}

void ANativeFPSPlayerController::StartJump()
{
    if (bTraversalLocked) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) { ControlledCharacter->Jump(); }
}

void ANativeFPSPlayerController::StopJump()
{
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) { ControlledCharacter->StopJumping(); }
}

void ANativeFPSPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if (!IsLocalPlayerController() || !GetWorld()) return;
    if (IsDialogueActive())
    {
        if (!DialogueShade.IsValid() || !IsValid(GetPawn()))
        {
            FinishDialogue(false); // actor/pawn destroyed, not a player cancellation
        }
        else
        {
            FVector Eye; FRotator View;
            GetPlayerViewPoint(Eye, View);
            const FVector Direction = DialogueShade->GetDialogueLookTarget()-Eye;
            if (!Direction.IsNearlyZero())
            {
                FRotator Target = Direction.Rotation();
                Target.Pitch = FMath::Clamp(Target.Pitch,-85.0,85.0);
                Target.Roll = 0.0;
                SetControlRotation(FMath::RInterpTo(GetControlRotation(),Target,DeltaTime,6.f));
            }
        }
    }
    UpdateFocus();
}

void ANativeFPSPlayerController::UpdateFocus()
{
    ANativeInteractable* NewFocus = nullptr;
    ANativeShade* NewShade = nullptr;
    const auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    if (!bTraversalLocked && IsValid(ControlledPawn) && GetWorld())
    {
        FVector Eye; FRotator View;
        GetPlayerViewPoint(Eye, View);
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSInteraction),false,ControlledPawn);
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+View.Vector()*InteractionRange,ECC_Visibility,Params))
        {
            NewShade = Cast<ANativeShade>(Hit.GetActor());
            if (NewShade)
            {
                const auto* State = GetWorld()->GetGameState<ANativeShardGameState>();
                if (!State || !State->IsShardSession()) NewShade = nullptr;
            }
            else for (TActorIterator<ANativeInteractable> It(GetWorld()); It; ++It)
            {
                if (It->MatchesHit(Hit.GetActor()) && !It->GetPrompt(ControlledPawn).IsEmpty())
                { NewFocus = *It; break; }
            }
        }
    }
    FocusedShade = NewShade;
    if (FocusedActor.Get() != NewFocus)
    {
        if (FocusedActor.IsValid()) FocusedActor->SetFocused(false);
        FocusedActor = NewFocus;
        if (NewFocus) NewFocus->SetFocused(true);
    }
}

void ANativeFPSPlayerController::ToggleFlashlight()
{
    // Also available during automatic ladder traversal, not during conversation.
    if (IsDialogueActive()) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn()))
        ControlledCharacter->ToggleFlashlight();
}

void ANativeFPSPlayerController::UseFocused()
{
    if (bTraversalLocked) return;
    UpdateFocus();
    if (FocusedShade.IsValid()) BeginShadeDialogue(FocusedShade.Get());
    else if (FocusedActor.IsValid()) FocusedActor->Interact(this);
}

void ANativeFPSPlayerController::SetTraversalLocked(bool bLocked)
{
    bTraversalLocked = bLocked;
    UpdateFocus();
}

void ANativeFPSPlayerController::ShowInteractionNotice(const FString& Notice)
{
    InteractionNotice = Notice;
    NoticeUntil = GetWorld()->GetTimeSeconds()+1.8;
}

FString ANativeFPSPlayerController::GetInteractionPrompt() const
{
    if (GetWorld() && GetWorld()->GetTimeSeconds()<NoticeUntil) return InteractionNotice;
    if (bTraversalLocked) return TEXT("");
    if (FocusedShade.IsValid()) return TEXT("[E] Talk to the Shade");
    return FocusedActor.IsValid() ? FocusedActor->GetPrompt(Cast<ANativeFPSCharacter>(GetPawn())) : FString();
}

const FNativeDialogueLine* ANativeFPSPlayerController::GetDialogueLine() const
{
    return NativeShadeDialogue::Get(bBriefingDialogue, DialogueStep);
}

void ANativeFPSPlayerController::BeginShadeDialogue(ANativeShade* Shade)
{
    if (bTraversalLocked || !IsValid(Shade) || !GetWorld()) return;
    auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    const auto* State = GetWorld()->GetGameState<ANativeShardGameState>();
    if (!IsValid(ControlledPawn) || !State || !State->IsShardSession() ||
        !ControlledPawn->GetCharacterMovement()->IsMovingOnGround()) return;
    DialogueShade = Shade;
    bBriefingDialogue = State->GetQuest().GetPhase() == EShardQuestPhase::FindHelp;
    DialogueStep = 0;
    ControlledPawn->SetSprinting(false);
    ControlledPawn->StopJumping();
    ControlledPawn->ConsumeMovementInputVector();
    ControlledPawn->GetCharacterMovement()->StopMovementImmediately();
    SetTraversalLocked(true);
}

void ANativeFPSPlayerController::AdvanceDialogue()
{
    if (!IsDialogueActive()) return;
    if (!DialogueShade.IsValid() || !IsValid(GetPawn())) { FinishDialogue(false); return; }
    if (++DialogueStep >= NativeShadeDialogue::Count(bBriefingDialogue)) FinishDialogue(true);
}

void ANativeFPSPlayerController::FinishDialogue(bool bCompleted)
{
    if (bCompleted && bBriefingDialogue && GetWorld())
    {
        if (auto* State = GetWorld()->GetGameState<ANativeShardGameState>())
            State->CompleteBriefing(); // door reads the same authoritative phase
    }
    DialogueStep = INDEX_NONE;
    DialogueShade.Reset();
    bBriefingDialogue = false;
    SetTraversalLocked(false);
}
