#include "NativeFPSHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "NativeFPSPlayerController.h"

void ANativeFPSHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) { return; }

    const float X = Canvas->ClipX * 0.5f;
    const float Y = Canvas->ClipY * 0.5f;
    // A small central cross, outlined so it remains visible on light surfaces.
    DrawLine(X - 5.0f, Y, X + 5.0f, Y, FLinearColor::Black, 3.0f);
    DrawLine(X, Y - 5.0f, X, Y + 5.0f, FLinearColor::Black, 3.0f);
    DrawLine(X - 5.0f, Y, X + 5.0f, Y, FLinearColor::White, 1.0f);
    DrawLine(X, Y - 5.0f, X, Y + 5.0f, FLinearColor::White, 1.0f);
    if (const auto* PC = Cast<ANativeFPSPlayerController>(GetOwningPlayerController()))
    {
        const FString Prompt = PC->GetInteractionPrompt();
        if (!Prompt.IsEmpty() && GEngine)
        {
            DrawLine(X-5.f,Y,X+5.f,Y,FLinearColor(.42f,.82f,1.f),1.5f);
            DrawLine(X,Y-5.f,X,Y+5.f,FLinearColor(.42f,.82f,1.f),1.5f);
            float W=0.f,H=0.f;
            UFont* Font = GEngine->GetMediumFont();
            GetTextSize(Prompt,W,H,Font,1.f);
            DrawRect(FLinearColor(0.f,0.f,0.f,.65f),X-W*.5f-8.f,Y+22.f,W+16.f,H+8.f);
            DrawText(Prompt,FLinearColor::White,X-W*.5f,Y+26.f,Font,1.f);
        }
    }
}
