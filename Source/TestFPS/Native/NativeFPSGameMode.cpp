#include "NativeFPSGameMode.h"
#include "NativeFPSCharacter.h"
#include "NativeFPSPlayerController.h"
#include "NativeFPSHUD.h"
#include "NativeShardGameState.h"

ANativeFPSGameMode::ANativeFPSGameMode()
{
    DefaultPawnClass = ANativeFPSCharacter::StaticClass();
    PlayerControllerClass = ANativeFPSPlayerController::StaticClass();
    HUDClass = ANativeFPSHUD::StaticClass();
    GameStateClass = ANativeShardGameState::StaticClass();
}
