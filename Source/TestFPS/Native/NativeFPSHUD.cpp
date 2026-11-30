#include "NativeFPSHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "NativeFPSPlayerController.h"
#include "NativeFPSPlayerSettings.h"
#include "NativeHutInteraction.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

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
    DrawRadar();
}

void ANativeFPSHUD::BeginPlay()
{
    Super::BeginPlay();
    if (const auto* Settings = ANativeFPSPlayerSettings::FindInWorld(GetWorld()))
    {
        RadarRange = FMath::Clamp(Settings->RadarRange, 500.f, 15000.f);
        RadarDiameter = FMath::Clamp(Settings->RadarDiameter, 120.f, 400.f);
    }
}

void ANativeFPSHUD::DrawRadar()
{
    const auto* PC = GetOwningPlayerController();
    const APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
    UWorld* World = GetWorld();
    if (!Canvas || !World || !IsValid(PlayerPawn)) return;

    // Use the actual native door as the hut entrance marker. No editor labels,
    // hard-coded map coordinates, or dependency on the future quest state.
    // Scan only while the marker is absent (e.g. in the Sandbox).
    if (!HutMarker.IsValid() && World->GetTimeSeconds() >= NextRadarScan)
    {
        NextRadarScan = World->GetTimeSeconds() + 1.0;
        for (TActorIterator<ANativeHutDoor> It(World); It; ++It)
        {
            HutMarker = *It;
            break;
        }
    }
    const AActor* Hut = HutMarker.Get();
    if (!IsValid(Hut)) return;

    const float Scale = FMath::Clamp(Canvas->ClipY / 1080.f, .55f, 2.f);
    const float R = RadarDiameter * .5f * Scale;
    const float Margin = 24.f * Scale;
    const float CX = Canvas->ClipX - Margin - R;
    const float CY = Margin + R;
    const FLinearColor Background(.025f, .047f, .044f, .85f);
    const FLinearColor Grid(.26f, .40f, .36f, .75f);
    const FLinearColor Rim(.48f, .67f, .59f, 1.f);
    const FLinearColor HutColor(.95f, .77f, .40f, 1.f);

    // A filled disc using non-overlapping strips, and segmented range rings.
    // Native Canvas only; no render target or content dependencies.
    constexpr int32 Strips = 48;
    const float StripHeight = 2.f * R / Strips;
    for (int32 I = 0; I < Strips; ++I)
    {
        const float Y = -R + (I + .5f) * StripHeight;
        const float HalfWidth = FMath::Sqrt(FMath::Max(0.f, R*R - Y*Y));
        DrawRect(Background, CX-HalfWidth, CY+Y-StripHeight*.5f, HalfWidth*2.f, StripHeight);
    }
    auto Circle = [this,CX,CY,Scale](float Radius, const FLinearColor& Color, float Width)
    {
        constexpr int32 Segments = 64;
        for (int32 I = 0; I < Segments; ++I)
        {
            const float A = 2.f*PI*I/Segments;
            const float B = 2.f*PI*(I+1)/Segments;
            DrawLine(CX+Radius*FMath::Cos(A),CY+Radius*FMath::Sin(A),
                     CX+Radius*FMath::Cos(B),CY+Radius*FMath::Sin(B),Color,Width*Scale);
        }
    };
    Circle(R*.4f, Grid, 1.f);
    Circle(R*.8f, Grid, 1.f);
    Circle(R, Rim, 1.5f);
    DrawLine(CX-R,CY,CX+R,CY,Grid,Scale);
    DrawLine(CX,CY-R,CX,CY+R,Grid,Scale);

    // Heading-up: Unreal +X is the map's north; +Y is east.
    const FVector Forward = FRotator(0.0, PC->GetControlRotation().Yaw, 0.0).Vector();
    const FVector Right(-Forward.Y, Forward.X, 0.0);
    auto Project = [&Forward,&Right](const FVector& Delta)
    {
        return FVector2D(FVector::DotProduct(Delta,Right),-FVector::DotProduct(Delta,Forward));
    };
    auto CenteredText = [this,Scale](const FString& Text, const FLinearColor& Color, float X, float Y)
    {
        if (!GEngine) return;
        UFont* Font = GEngine->GetSmallFont();
        if (!Font) return;
        float W = 0.f, H = 0.f;
        GetTextSize(Text,W,H,Font,Scale);
        DrawText(Text,Color,X-W*.5f,Y-H*.5f,Font,Scale);
    };
    const FVector2D North = Project(FVector::ForwardVector).GetSafeNormal() * (R-12.f*Scale);
    CenteredText(TEXT("N"),Rim,CX+static_cast<float>(North.X),CY+static_cast<float>(North.Y));

    // Marker stays at the edge when outside the display range; distance is real.
    const FVector Delta = Hut->GetActorLocation() - PlayerPawn->GetActorLocation();
    const float Distance = static_cast<float>(Delta.Size2D());
    const FVector2D Offset = Project(Delta) * (R/RadarRange);
    const float MarkerLimit = R-15.f*Scale;
    const FVector2D Mark = Offset.SizeSquared() > MarkerLimit*MarkerLimit
        ? Offset.GetSafeNormal()*MarkerLimit : Offset;
    const float MX = CX+static_cast<float>(Mark.X);
    const float MY = CY+static_cast<float>(Mark.Y);
    const float S = 7.f*Scale;
    DrawLine(MX-S,MY,MX,MY-S,HutColor,2.f*Scale);
    DrawLine(MX,MY-S,MX+S,MY,HutColor,2.f*Scale);
    DrawLine(MX-S*.72f,MY,MX-S*.72f,MY+S,HutColor,2.f*Scale);
    DrawLine(MX+S*.72f,MY,MX+S*.72f,MY+S,HutColor,2.f*Scale);
    DrawLine(MX-S*.72f,MY+S,MX+S*.72f,MY+S,HutColor,2.f*Scale);

    // Player chevron, fixed at center, always facing up.
    const float P = 7.f*Scale;
    DrawLine(CX,CY-P,CX-P*.7f,CY+P*.7f,FLinearColor::Black,3.5f*Scale);
    DrawLine(CX,CY-P,CX+P*.7f,CY+P*.7f,FLinearColor::Black,3.5f*Scale);
    DrawLine(CX,CY-P,CX-P*.7f,CY+P*.7f,FLinearColor::White,1.8f*Scale);
    DrawLine(CX,CY-P,CX+P*.7f,CY+P*.7f,FLinearColor::White,1.8f*Scale);
    DrawRect(Background,CX-R*.68f,CY+R+5.f*Scale,R*1.36f,22.f*Scale);
    CenteredText(FString::Printf(TEXT("HUT  %d m"),FMath::RoundToInt(Distance/100.f)),HutColor,CX,CY+R+16.f*Scale);
}
