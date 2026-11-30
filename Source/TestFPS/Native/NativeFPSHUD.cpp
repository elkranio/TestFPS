#include "NativeFPSHUD.h"
#include "Engine/Canvas.h"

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
}
