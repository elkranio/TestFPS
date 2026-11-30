#include "NativeFPSPlayerController.h"
#include "NativeFPSCharacter.h"
#include "NativeHutInteraction.h"
#include "NativeShade.h"
#include "NativePickup.h"
#include "NativeChoppableTree.h"
#include "NativeStove.h"
#include "NativeSafe.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "NativeShadeDialogue.h"
#include "NativeShardGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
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
    Inventory.SetNum(InventoryCapacity);
    CombatHealth = GetMaxHealth();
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
    auto BindMoveAndSafe = [&](const FKey& Key, void (ANativeFPSPlayerController::*MoveFn)(), void (ANativeFPSPlayerController::*SafeFn)())
    {
        UInputAction* Action = MakeAction(Key,EInputActionValueType::Boolean);
        Input->BindAction(Action,ETriggerEvent::Triggered,this,MoveFn);
        Input->BindAction(Action,ETriggerEvent::Started,this,SafeFn);
    };
    BindMoveAndSafe(EKeys::W,&ANativeFPSPlayerController::MoveForward,&ANativeFPSPlayerController::SafeUp);
    BindMoveAndSafe(EKeys::S,&ANativeFPSPlayerController::MoveBackward,&ANativeFPSPlayerController::SafeDown);
    BindMoveAndSafe(EKeys::D,&ANativeFPSPlayerController::MoveRight,&ANativeFPSPlayerController::SafeRight);
    BindMoveAndSafe(EKeys::A,&ANativeFPSPlayerController::MoveLeft,&ANativeFPSPlayerController::SafeLeft);
    Input->BindAction(MakeAction(EKeys::Mouse2D, EInputActionValueType::Axis2D), ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::Look);

    UInputAction* Sprint = MakeAction(EKeys::LeftShift, EInputActionValueType::Boolean);
    Input->BindAction(Sprint, ETriggerEvent::Triggered, this, &ANativeFPSPlayerController::StartSprint);
    Input->BindAction(Sprint, ETriggerEvent::Completed, this, &ANativeFPSPlayerController::StopSprint);
    Input->BindAction(Sprint, ETriggerEvent::Canceled, this, &ANativeFPSPlayerController::StopSprint);

    UInputAction* CrouchAction = MakeAction(EKeys::LeftControl,EInputActionValueType::Boolean);
    Input->BindAction(CrouchAction,ETriggerEvent::Started,this,&ANativeFPSPlayerController::StartCrouch);
    Input->BindAction(CrouchAction,ETriggerEvent::Completed,this,&ANativeFPSPlayerController::StopCrouch);
    Input->BindAction(CrouchAction,ETriggerEvent::Canceled,this,&ANativeFPSPlayerController::StopCrouch);

    UInputAction* AimAction = MakeAction(EKeys::RightMouseButton,EInputActionValueType::Boolean);
    Input->BindAction(AimAction,ETriggerEvent::Started,this,&ANativeFPSPlayerController::StartAim);
    Input->BindAction(AimAction,ETriggerEvent::Completed,this,&ANativeFPSPlayerController::StopAim);
    Input->BindAction(AimAction,ETriggerEvent::Canceled,this,&ANativeFPSPlayerController::StopAim);

    UInputAction* Jump = MakeAction(EKeys::SpaceBar, EInputActionValueType::Boolean);
    Input->BindAction(Jump, ETriggerEvent::Started, this, &ANativeFPSPlayerController::StartJump);
    Input->BindAction(Jump, ETriggerEvent::Completed, this, &ANativeFPSPlayerController::StopJump);
    Input->BindAction(Jump, ETriggerEvent::Canceled, this, &ANativeFPSPlayerController::StopJump);

    Input->BindAction(MakeAction(EKeys::E, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::UseFocused);
    Input->BindAction(MakeAction(EKeys::F, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::ToggleFlashlight);
    Input->BindAction(MakeAction(EKeys::One, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot1);
    Input->BindAction(MakeAction(EKeys::Two, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot2);
    Input->BindAction(MakeAction(EKeys::Three, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot3);
    Input->BindAction(MakeAction(EKeys::Four, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot4);
    Input->BindAction(MakeAction(EKeys::Five, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot5);
    Input->BindAction(MakeAction(EKeys::Six, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::Slot6);
    Input->BindAction(MakeAction(EKeys::G, EInputActionValueType::Boolean), ETriggerEvent::Started, this, &ANativeFPSPlayerController::DropEquipped);
    UInputAction* FireAction = MakeAction(EKeys::LeftMouseButton,EInputActionValueType::Boolean);
    Input->BindAction(FireAction,ETriggerEvent::Started,this,&ANativeFPSPlayerController::UseEquipped);
    Input->BindAction(FireAction,ETriggerEvent::Completed,this,&ANativeFPSPlayerController::StopFire);
    Input->BindAction(FireAction,ETriggerEvent::Canceled,this,&ANativeFPSPlayerController::StopFire);
    Input->BindAction(MakeAction(EKeys::R,EInputActionValueType::Boolean),ETriggerEvent::Started,this,&ANativeFPSPlayerController::RestartArena);
#if !UE_BUILD_SHIPPING
    Input->BindAction(MakeAction(EKeys::P,EInputActionValueType::Boolean),ETriggerEvent::Started,this,&ANativeFPSPlayerController::StartRitualPreview);
#endif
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
    if (IsValid(SafeCamera)) SafeCamera->Destroy();
    SafeCamera = nullptr;
    FocusedSafe.Reset();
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
    const auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    const float Sensitivity = MouseSensitivity*(ControlledPawn ? ControlledPawn->GetAimSensitivityScale() : 1.f);
    FRotator Rotation = GetControlRotation();
    Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + Delta.X * Sensitivity);
    const float PitchSign = bInvertMouseY ? -1.0f : 1.0f;
    Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + Delta.Y * Sensitivity * PitchSign, -85.0, 85.0);
    Rotation.Roll = 0.0f;
    SetControlRotation(Rotation);
}

void ANativeFPSPlayerController::StartCrouch()
{
    if (bTraversalLocked) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) ControlledCharacter->SetCombatCrouch(true);
}

void ANativeFPSPlayerController::StopCrouch()
{
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) ControlledCharacter->SetCombatCrouch(false);
}

bool ANativeFPSPlayerController::IsAimRequested() const
{
    const ANativePickup* Item = GetEquippedItem();
    return bAimHeld && !bTraversalLocked && IsValid(GetPawn()) && GetWorld() &&
        GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")) && Item && Item->IsFirearm();
}

void ANativeFPSPlayerController::StartAim()
{
    if (bTraversalLocked || !GetWorld() || !GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"))) return;
    bAimHeld = true;
    if (IsAimRequested()) StopSprint();
}

void ANativeFPSPlayerController::StopAim()
{
    bAimHeld = false;
}

void ANativeFPSPlayerController::StartSprint()
{
    if (bTraversalLocked) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn()))
        ControlledCharacter->SetSprinting(!IsAimRequested());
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
    DamageFlash = FMath::Max(0.f,DamageFlash-DeltaTime*2.8f);
    if (bCombatDead || bRestartRequested) return;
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
    if (GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening")) && !bAwakeningFadeStarted && PlayerCameraManager)
    {
        bAwakeningFadeStarted = true;
        PlayerCameraManager->StartCameraFade(1.f,0.f,1.6f,FLinearColor::White,false,false);
    }
    if (bRitualActive) { TickRitual(DeltaTime); return; }
    TickSafeFocus(DeltaTime);
    InitializeFirearmLoadout();
    UpdateFocus();
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn()))
    {
        ControlledCharacter->UpdateCrouchCamera(DeltaTime);
        const bool bAimRequested = IsAimRequested();
        if (bAimRequested) ControlledCharacter->SetSprinting(false);
        ControlledCharacter->UpdateCombatAim(bAimRequested && ControlledCharacter->IsHeldItemReady(GetEquippedItem()),DeltaTime);
        if (bTraversalLocked) ControlledCharacter->ClearHeldItemView();
        else if (ControlledCharacter->UpdateHeldItemView(GetEquippedItem(),DeltaTime)) TraceAxeImpact();
    }
    TickAutomaticFire();
}

void ANativeFPSPlayerController::UpdateFocus()
{
    ANativeInteractable* NewFocus = nullptr;
    ANativeShade* NewShade = nullptr;
    FocusedFirebox.Reset();
    const auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    if (!bTraversalLocked && IsValid(ControlledPawn) && GetWorld())
    {
        FVector Eye; FRotator View;
        GetPlayerViewPoint(Eye, View);
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSInteraction),false,ControlledPawn);
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+View.Vector()*InteractionRange,ECC_Visibility,Params))
        {
            if (auto* Stove = Cast<ANativeStove>(Hit.GetActor()))
                if (Stove->IsItemUseTarget(Hit.GetComponent())) FocusedFirebox = Stove;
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
    if (bCombatDead || IsDialogueActive() || IsSafeFocusActive() || IsRitualActive()) return;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn()))
        ControlledCharacter->ToggleFlashlight();
}

void ANativeFPSPlayerController::UseFocused()
{
    if (bSafeFocusActive)
    {
        if (!bSafeReturning && SafeTransitionLeft<=0.f && FocusedSafe.IsValid() && !FocusedSafe->IsUnlocked()) LeaveSafeFocus();
        return;
    }
    if (bTraversalLocked) return;
    UpdateFocus();
    if (FocusedShade.IsValid()) BeginShadeDialogue(FocusedShade.Get());
    else if (FocusedActor.IsValid()) FocusedActor->Interact(this);
}

void ANativeFPSPlayerController::SetTraversalLocked(bool bLocked)
{
    bTraversalLocked = bLocked;
    if (bLocked) { bAimHeld = false; StopFire(); }
    if (bLocked)
        if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) ControlledCharacter->ClearHeldItemView();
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
    if (const ANativePickup* Item = GetEquippedItem())
        if (FocusedFirebox.IsValid() && FocusedFirebox->IsFireboxOpen())
        {
            if (Item->ItemKind == EShardItem::Matches)
                return TEXT("[LMB] Use matches  /  [E] Close stove");
            if (Item->ItemKind == EShardItem::Firewood)
                return TEXT("[LMB] Add firewood  /  [E] Close stove");
            if (Item->ItemKind == EShardItem::Crystal)
                return TEXT("[LMB] Cast crystal into the fire  /  [E] Close stove");
        }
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

const ANativePickup* ANativeFPSPlayerController::GetInventoryItem(int32 Slot) const
{
    return Inventory.IsValidIndex(Slot) ? Inventory[Slot].Get() : nullptr;
}

void ANativeFPSPlayerController::TryPickup(ANativePickup* Item)
{
    if (bTraversalLocked || !IsValid(Item) || Item->IsStored() || !GetWorld()) return;
    const int32 Free = Inventory.IndexOfByPredicate([](const TWeakObjectPtr<ANativePickup>& Entry) { return !Entry.IsValid(); });
    if (Free == INDEX_NONE) { ShowInteractionNotice(TEXT("Inventory full")); return; }
    if (EquippedSlot == Free) EquippedSlot = INDEX_NONE;
    Inventory[Free] = Item;
    Item->Store();
    if (auto* State = GetWorld()->GetGameState<ANativeShardGameState>())
    {
        if (Item->ItemKind == EShardItem::Matches) State->MarkObjectiveComplete(EShardObjective::Matches);
        if (Item->ItemKind == EShardItem::Firewood) State->MarkObjectiveComplete(EShardObjective::Firewood);
        if (Item->ItemKind == EShardItem::Crystal) State->MarkObjectiveComplete(EShardObjective::Crystal);
    }
    ShowInteractionNotice(FString::Printf(TEXT("Picked up %s"),*Item->GetItemName()));
    UpdateFocus();
}

void ANativeFPSPlayerController::SelectSlot(int32 Slot)
{
    if (bTraversalLocked) return;
    if (!GetInventoryItem(Slot)) return;
    StopFire();
    EquippedSlot = EquippedSlot == Slot ? INDEX_NONE : Slot;
}

void ANativeFPSPlayerController::Slot1() { if (IsDialogueActive()) AdvanceDialogue(); else SelectSlot(0); }
void ANativeFPSPlayerController::Slot2() { SelectSlot(1); }
void ANativeFPSPlayerController::Slot3() { SelectSlot(2); }
void ANativeFPSPlayerController::Slot4() { SelectSlot(3); }
void ANativeFPSPlayerController::Slot5() { SelectSlot(4); }
void ANativeFPSPlayerController::Slot6() { SelectSlot(5); }

void ANativeFPSPlayerController::DropEquipped()
{
    if (bTraversalLocked || !Inventory.IsValidIndex(EquippedSlot)) return;
    ANativePickup* Item = Inventory[EquippedSlot].Get();
    if (!IsValid(Item)) { EquippedSlot = INDEX_NONE; return; }
    if (!Item->TryPlace(GetPawn(),GetControlRotation().Yaw))
    {
        ShowInteractionNotice(TEXT("No room to drop item"));
        return;
    }
    StopFire();
    Inventory[EquippedSlot].Reset();
    EquippedSlot = INDEX_NONE;
    if (auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn())) ControlledCharacter->ClearHeldItemView();
    ShowInteractionNotice(FString::Printf(TEXT("Dropped %s"),*Item->GetItemName()));
    UpdateFocus();
}

ANativePickup* ANativeFPSPlayerController::GetEquippedItem() const
{
    ANativePickup* Item = Inventory.IsValidIndex(EquippedSlot) ? Inventory[EquippedSlot].Get() : nullptr;
    return IsValid(Item) && Item->IsStored() ? Item : nullptr;
}

void ANativeFPSPlayerController::UseEquipped()
{
    if (bTraversalLocked || !GetWorld()) return;
    ANativePickup* Item = GetEquippedItem();
    auto* ControlledCharacter = Cast<ANativeFPSCharacter>(GetPawn());
    if (!IsValid(Item) || !IsValid(ControlledCharacter)) return;
    // An automatic weapon may finish drawing while the trigger is held.
    if (Item->IsFirearm() && Item->bAutomaticFire) AutomaticFireItem = Item;
    if (!ControlledCharacter->IsHeldItemReady(Item)) return;
    if (Item->IsFirearm())
    {
        FireWeapon(Item,ControlledCharacter);
    }
    else if (Item->ItemKind == EShardItem::Axe)
    {
        ControlledCharacter->StartAxeSwing(Item);
    }
    else if (Item->ItemKind == EShardItem::Matches || Item->ItemKind == EShardItem::Firewood || Item->ItemKind == EShardItem::Crystal)
    {
        UpdateFocus(); // current camera trace, not last frame's target
        if (ANativeStove* Stove = FocusedFirebox.Get())
        {
            const bool bUsed = Item->ItemKind == EShardItem::Matches
                ? Stove->TryUseMatches(this) : (Item->ItemKind == EShardItem::Firewood
                    ? Stove->TryLoadFirewood(Item,this) : BeginRitual(Stove));
            if (bUsed)
            {
                // Consume only after the stove accepted the actual stored item.
                Inventory[EquippedSlot].Reset();
                EquippedSlot = INDEX_NONE;
                ControlledCharacter->ClearHeldItemView();
                Item->Destroy();
                UpdateFocus();
            }
        }
    }
}

void ANativeFPSPlayerController::TraceAxeImpact()
{
    const ANativePickup* Item = GetEquippedItem();
    if (bTraversalLocked || !Item || Item->ItemKind != EShardItem::Axe || !GetWorld() || !GetPawn()) return;
    FVector Eye; FRotator View;
    GetPlayerViewPoint(Eye,View);
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(AxeImpact),false,GetPawn());
    const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+View.Vector()*180.f,ECC_Visibility,Params);
    if (bHit)
        if (auto* Tree = Cast<ANativeChoppableTree>(Hit.GetActor())) Tree->ReceiveAxeHit(this);
    UE_LOG(LogTemp, Display, TEXT("[Axe] Impact: %s"), bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("miss"));
}


void ANativeFPSPlayerController::BeginSafeFocus(ANativeSafe* Safe)
{
    auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn());
    if (bTraversalLocked || !IsValid(Safe) || !IsValid(ControlledPawn) || !GetWorld() ||
        !Safe->CanEnter(ControlledPawn) || !ControlledPawn->GetCharacterMovement()->IsMovingOnGround()) return;
    const FTransform Target = Safe->GetFocusCameraTransform();
    FVector Eye; FRotator View;
    GetPlayerViewPoint(Eye,View);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SafeCamera),false,ControlledPawn);
    Params.AddIgnoredActor(Safe);
    FHitResult Hit;
    if (GetWorld()->SweepSingleByChannel(Hit,Eye,Target.GetLocation(),FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(8.f),Params))
    {
        ShowInteractionNotice(TEXT("Move in front of the safe."));
        return;
    }
    SafeCamera = GetWorld()->SpawnActor<ACameraActor>(Target.GetLocation(),Target.Rotator());
    if (!IsValid(SafeCamera)) return;
    SafeCamera->GetCameraComponent()->SetFieldOfView(50.f);
    SafeCamera->GetCameraComponent()->bConstrainAspectRatio = false;
    FocusedSafe = Safe;
    SafeWheelIndex = 0;
    Safe->SetSelectedWheel(SafeWheelIndex);
    ControlledPawn->SetSprinting(false);
    ControlledPawn->StopJumping();
    ControlledPawn->ConsumeMovementInputVector();
    ControlledPawn->GetCharacterMovement()->StopMovementImmediately();
    bSafeFocusActive = true;
    bSafeReturning = false;
    SafeTransitionLeft = .50f;
    SetTraversalLocked(true);
    SetViewTargetWithBlend(SafeCamera,.45f,VTBlend_Cubic);
}

void ANativeFPSPlayerController::LeaveSafeFocus()
{
    if (!bSafeFocusActive || bSafeReturning) return;
    if (FocusedSafe.IsValid()) FocusedSafe->SetSelectedWheel(INDEX_NONE);
    bSafeReturning = true;
    SafeTransitionLeft = .45f;
    if (IsValid(GetPawn())) SetViewTargetWithBlend(GetPawn(),.40f,VTBlend_Cubic);
    else SafeTransitionLeft = 0.f;
}

void ANativeFPSPlayerController::TickSafeFocus(float DeltaTime)
{
    if (!bSafeFocusActive) return;
    SafeTransitionLeft = FMath::Max(0.f,SafeTransitionLeft-DeltaTime);
    if (!bSafeReturning && (!FocusedSafe.IsValid() || !IsValid(GetPawn()) || FocusedSafe->IsOpen())) LeaveSafeFocus();
    if (bSafeReturning && SafeTransitionLeft<=0.f)
    {
        if (IsValid(SafeCamera)) SafeCamera->Destroy();
        SafeCamera = nullptr;
        FocusedSafe.Reset();
        bSafeFocusActive = bSafeReturning = false;
        SetTraversalLocked(false);
    }
}

void ANativeFPSPlayerController::SafeInput(int32 SelectDelta, int32 DigitDelta)
{
    if (!bSafeFocusActive || bSafeReturning || SafeTransitionLeft>0.f || !FocusedSafe.IsValid() || FocusedSafe->IsUnlocked()) return;
    if (SelectDelta)
    {
        SafeWheelIndex = (SafeWheelIndex+SelectDelta+3)%3;
        FocusedSafe->SetSelectedWheel(SafeWheelIndex);
    }
    if (DigitDelta) FocusedSafe->StepWheel(SafeWheelIndex,DigitDelta);
}

void ANativeFPSPlayerController::SafeUp() { SafeInput(0,1); }
void ANativeFPSPlayerController::SafeDown() { SafeInput(0,-1); }
void ANativeFPSPlayerController::SafeLeft() { SafeInput(-1,0); }
void ANativeFPSPlayerController::SafeRight() { SafeInput(1,0); }

FString ANativeFPSPlayerController::GetSafeFocusHint() const
{
    if (!bSafeFocusActive || bSafeReturning || SafeTransitionLeft>0.f || !FocusedSafe.IsValid()) return FString();
    return FocusedSafe->IsUnlocked() ? TEXT("Unlocked") : TEXT("[A / D] Select wheel    [W / S] Change digit    [E] Back");
}


bool ANativeFPSPlayerController::IsCombatArena() const
{
    return GetWorld() && GetWorld()->GetMapName().EndsWith(TEXT("Lvl_Awakening"));
}

void ANativeFPSPlayerController::ReceiveEnemyDamage(float Damage)
{
    if (!IsCombatArena() || bCombatDead || bRestartRequested || !IsValid(GetPawn()) || Damage<=0.f) return;
    CombatHealth = FMath::Max(0.f,CombatHealth-Damage);
    DamageFlash = 1.f;
    if (CombatHealth>0.f) return;
    bCombatDead = true;
    SetTraversalLocked(true);
    if (auto* ControlledPawn = Cast<ANativeFPSCharacter>(GetPawn()))
    {
        ControlledPawn->StopJumping();
        ControlledPawn->ConsumeMovementInputVector();
        ControlledPawn->SetSprinting(false);
        ControlledPawn->GetCharacterMovement()->StopMovementImmediately();
        ControlledPawn->GetCharacterMovement()->DisableMovement();
    }
}

void ANativeFPSPlayerController::RestartArena()
{
    if (!IsCombatArena() || bRestartRequested) return;
    bRestartRequested = true;
    SetTraversalLocked(true);
    UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Awakening/Lvl_Awakening")));
}
