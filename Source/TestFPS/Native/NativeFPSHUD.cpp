#include "NativeFPSHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "NativeFPSPlayerController.h"
#include "NativeShadeDialogue.h"
#include "NativeFPSPlayerSettings.h"
#include "NativeHutInteraction.h"
#include "NativeShardGameState.h"
#include "NativeShade.h"
#include "NativePickup.h"
#include "NativeChoppableTree.h"
#include "NativeShardNight.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"

void ANativeFPSHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) { return; }
    if (const auto* Controller = Cast<ANativeFPSPlayerController>(GetOwningPlayerController()))
    {
        if (Controller->IsRitualActive()) return;
        if (Controller->IsCombatArena())
        {
            const float W = Canvas->ClipX, H = Canvas->ClipY;
            const float Scale = FMath::Clamp(H/1080.f,.55f,2.f);
            const float Flash = Controller->GetDamageFlash();
            if (Flash>0.f) DrawRect(FLinearColor(.7f,.025f,.015f,.22f*Flash),0,0,W,H);
            if (Controller->IsCombatDead())
            {
                DrawRect(FLinearColor(.06f,.008f,.008f,.8f),0,0,W,H);
                if (GEngine)
                {
                    auto Center = [this,W,Scale](const FString& Message,float Y,float Size,FLinearColor Color)
                    {
                        UFont* Font = GEngine->GetMediumFont();
                        float TW=0.f,TH=0.f;
                        GetTextSize(Message,TW,TH,Font,Size*Scale);
                        DrawText(Message,Color,(W-TW)*.5f,Y,Font,Size*Scale);
                    };
                    Center(TEXT("YOU DIED"),H*.43f,2.f,FLinearColor(1.f,.3f,.24f));
                    Center(TEXT("[R] Restart"),H*.54f,1.2f,FLinearColor::White);
                }
                return;
            }
            if (GEngine)
            {
                const float HP = Controller->GetHealth(), Max = Controller->GetMaxHealth();
                const float X0=28.f*Scale,Y0=H-78.f*Scale;
                DrawText(FString::Printf(TEXT("HP  %.0f / %.0f"),HP,Max),FLinearColor::White,X0,Y0-26.f*Scale,GEngine->GetMediumFont(),Scale);
                DrawRect(FLinearColor(0,0,0,.7f),X0,Y0,220.f*Scale,10.f*Scale);
                DrawRect(FLinearColor(.75f,.12f,.1f),X0,Y0,220.f*Scale*FMath::Clamp(HP/Max,0.f,1.f),10.f*Scale);
                DrawText(TEXT("[R] Restart"),FLinearColor(.8f,.8f,.8f),X0,Y0+16.f*Scale,GEngine->GetSmallFont(),Scale);
            }
        }
        if (Controller->IsSafeFocusActive())
        {
            const FString Hint = Controller->GetSafeFocusHint();
            if (!Hint.IsEmpty() && GEngine && Canvas->ClipX>0.f && Canvas->ClipY>0.f)
            {
                UFont* Font = GEngine->GetLargeFont();
                if (!Font) Font = GEngine->GetMediumFont();
                if (Font)
                {
                    const float S = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.5f,2.f),Canvas->ClipX/900.f);
                    float W=0.f,H=0.f;
                    GetTextSize(TEXT("Ag"),W,H,Font,1.f);
                    const float TextScale = 24.f*S/FMath::Max(1.f,H);
                    const float Padding=16.f*S, Gap=14.f*S, RowH=38.f*S;
                    const FLinearColor Gold(.95f,.77f,.40f,1.f);
                    const FLinearColor White(.96f,.97f,.99f,1.f);
                    const FLinearColor Background(.018f,.026f,.041f,.94f);
                    struct FSafeHintRow { FString Key; FString Body; float BodyW=0.f; };
                    TArray<FString> Lines;
                    Hint.ParseIntoArray(Lines,TEXT("    "),true);
                    TArray<FSafeHintRow> Rows;
                    float KeyWidth=0.f, BodyWidth=0.f;
                    for (const FString& Line : Lines)
                    {
                        FSafeHintRow Row;
                        Row.Body=Line.TrimStartAndEnd();
                        int32 Close=INDEX_NONE;
                        if (Row.Body.StartsWith(TEXT("[")) && Row.Body.FindChar(TCHAR(']'),Close) && Close>1)
                        {
                            Row.Key=Row.Body.Mid(1,Close-1);
                            Row.Body=Row.Body.Mid(Close+1).TrimStartAndEnd();
                            GetTextSize(Row.Key,W,H,Font,TextScale);
                            KeyWidth=FMath::Max(KeyWidth,W+18.f*S);
                        }
                        GetTextSize(Row.Body,Row.BodyW,H,Font,TextScale);
                        BodyWidth=FMath::Max(BodyWidth,Row.BodyW);
                        Rows.Add(MoveTemp(Row));
                    }
                    const float Reserved=KeyWidth>0.f ? KeyWidth+Gap : 0.f;
                    const float Available=FMath::Max(1.f,Canvas->ClipX*.88f-2.f*Padding-Reserved);
                    const float BodyScale=BodyWidth>Available ? TextScale*Available/BodyWidth : TextScale;
                    const float Width=2.f*Padding+Reserved+FMath::Min(BodyWidth,Available);
                    const float Height=Rows.Num()*RowH+16.f*S;
                    const float Left=(Canvas->ClipX-Width)*.5f;
                    const float Top=Canvas->ClipY-32.f*S-Height;
                    DrawRect(FLinearColor(0.f,0.f,0.f,.26f),Left+2.f*S,Top+3.f*S,Width,Height);
                    DrawRect(Background,Left,Top,Width,Height);
                    DrawRect(Gold,Left,Top,3.f*S,Height);
                    float RowY=Top+8.f*S;
                    for (const FSafeHintRow& Row : Rows)
                    {
                        const float X=Left+Padding;
                        if (!Row.Key.IsEmpty())
                        {
                            const float KeyH=30.f*S;
                            DrawRect(Gold,X,RowY+(RowH-KeyH)*.5f,KeyWidth,KeyH);
                            GetTextSize(Row.Key,W,H,Font,TextScale);
                            DrawText(Row.Key,Background,X+(KeyWidth-W)*.5f,RowY+(RowH-H)*.5f,Font,TextScale);
                        }
                        GetTextSize(Row.Body,W,H,Font,BodyScale);
                        DrawText(Row.Body,White,X+Reserved,RowY+(RowH-H)*.5f,Font,BodyScale);
                        RowY+=RowH;
                    }
                }
            }
            return;
        }
        if (const FNativeDialogueLine* Line = Controller->GetDialogueLine())
        {
            DrawDialogue(*Line);
            return; // no radar, crosshair, prompts or quest panel during dialogue
        }
    }

    const float X = Canvas->ClipX * 0.5f;
    const float Y = Canvas->ClipY * 0.5f;
    const auto* AimPC = Cast<ANativeFPSPlayerController>(GetOwningPlayerController());
    const float Spread = AimPC ? AimPC->GetFirearmSpreadDegrees() : -1.f;
    float ReticleRadius = 5.f;
    if (Spread>=0.f && AimPC->PlayerCameraManager)
    {
        const float HalfFov = FMath::DegreesToRadians(AimPC->PlayerCameraManager->GetFOVAngle()*.5f);
        const float Radius = FMath::Max(4.f, X*FMath::Tan(FMath::DegreesToRadians(Spread))/FMath::Max(.01f,FMath::Tan(HalfFov)));
        ReticleRadius = Radius;
        DrawRect(FLinearColor::Black,X-2,Y-2,4,4);
        DrawRect(FLinearColor::White,X-1,Y-1,2,2);
        for (int32 I=0; I<64; ++I)
        {
            const float A=2.f*PI*I/64.f, B=2.f*PI*(I+1)/64.f;
            const float AX=X+Radius*FMath::Cos(A), AY=Y+Radius*FMath::Sin(A);
            const float BX=X+Radius*FMath::Cos(B), BY=Y+Radius*FMath::Sin(B);
            DrawLine(AX,AY,BX,BY,FLinearColor(0,0,0,.65),2.4f);
            DrawLine(AX,AY,BX,BY,FLinearColor(.88,.95,1,.85),1.1f);
        }
    }
    else
    {
    // A small central cross, outlined so it remains visible on light surfaces.
    DrawLine(X - 5.0f, Y, X + 5.0f, Y, FLinearColor::Black, 3.0f);
    DrawLine(X, Y - 5.0f, X, Y + 5.0f, FLinearColor::Black, 3.0f);
    DrawLine(X - 5.0f, Y, X + 5.0f, Y, FLinearColor::White, 1.0f);
    DrawLine(X, Y - 5.0f, X, Y + 5.0f, FLinearColor::White, 1.0f);
    }
    if (const auto* PC = Cast<ANativeFPSPlayerController>(GetOwningPlayerController()))
    {
        const FString Prompt = PC->GetInteractionPrompt();
        if (!Prompt.IsEmpty() && GEngine && Canvas->ClipX>0.f && Canvas->ClipY>0.f)
        {
            UFont* Font = GEngine->GetLargeFont();
            if (!Font) Font = GEngine->GetMediumFont();
            if (Font)
            {
                const float S = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.5f,2.f),Canvas->ClipX/900.f);
                float MeasureW=0.f, MeasureH=0.f;
                GetTextSize(TEXT("Ag"),MeasureW,MeasureH,Font,1.f);
                const float TextScale = 24.f*S/FMath::Max(1.f,MeasureH);
                const float Padding = 14.f*S, Gap = 10.f*S, KeyPadding = 9.f*S;
                const float RowH = 38.f*S;
                const float MaxInner = FMath::Max(1.f,Canvas->ClipX*.84f-2.f*Padding);
                const FLinearColor Gold(.95f,.77f,.40f,1.f);
                const FLinearColor White(.96f,.97f,.99f,1.f);
                const FLinearColor Background(.018f,.026f,.041f,.94f);
                struct FPromptRow { FString Key; FString Body; float KeyW=0.f; float BodyW=0.f; float Scale=1.f; };
                TArray<FString> Lines;
                // The stove exposes two independent actions in a single prompt.
                // Keep their bindings legible instead of shrinking a long inline string.
                if (Prompt.StartsWith(TEXT("["))) Prompt.ParseIntoArray(Lines,TEXT("  /  "),true);
                else Lines.Add(Prompt);
                TArray<FPromptRow> Rows;
                float InnerWidth=0.f;
                bool bHasAction=false;
                for (const FString& Line : Lines)
                {
                    FPromptRow Row;
                    Row.Body=Line.TrimStartAndEnd();
                    int32 Close=INDEX_NONE;
                    if (Row.Body.StartsWith(TEXT("[")) && Row.Body.FindChar(TCHAR(']'),Close) && Close>1 && Close<=8)
                    {
                        Row.Key=Row.Body.Mid(1,Close-1);
                        Row.Body=Row.Body.Mid(Close+1).TrimStartAndEnd();
                        bHasAction=true;
                    }
                    Row.Scale=TextScale;
                    GetTextSize(Row.Body,Row.BodyW,MeasureH,Font,Row.Scale);
                    if (!Row.Key.IsEmpty())
                    {
                        GetTextSize(Row.Key,Row.KeyW,MeasureH,Font,Row.Scale);
                        Row.KeyW+=2.f*KeyPadding;
                    }
                    const float Reserved=Row.Key.IsEmpty()?0.f:Row.KeyW+Gap;
                    const float Available=FMath::Max(1.f,MaxInner-Reserved);
                    if (Row.BodyW>Available)
                    {
                        Row.Scale*=Available/Row.BodyW;
                        GetTextSize(Row.Body,Row.BodyW,MeasureH,Font,Row.Scale);
                    }
                    InnerWidth=FMath::Max(InnerWidth,Reserved+Row.BodyW);
                    Rows.Add(MoveTemp(Row));
                }
                const float Width=InnerWidth+2.f*Padding;
                const float Height=Rows.Num()*RowH+12.f*S;
                const float Left=X-Width*.5f;
                // Keep feedback outside the actual firearm spread ring as well.
                const float Top=FMath::Min(Y+FMath::Max(35.f*S,ReticleRadius+12.f*S),Canvas->ClipY-Height-12.f*S);
                DrawRect(FLinearColor(0.f,0.f,0.f,.26f),Left+2.f*S,Top+3.f*S,Width,Height);
                DrawRect(Background,Left,Top,Width,Height);
                DrawRect(Gold,Left,Top,3.f*S,Height);
                float RowY=Top+6.f*S;
                for (const FPromptRow& Row : Rows)
                {
                    const float Reserved=Row.Key.IsEmpty()?0.f:Row.KeyW+Gap;
                    float RowX=X-(Reserved+Row.BodyW)*.5f;
                    if (!Row.Key.IsEmpty())
                    {
                        const float KeyH=30.f*S;
                        const float KeyY=RowY+(RowH-KeyH)*.5f;
                        DrawRect(Gold,RowX,KeyY,Row.KeyW,KeyH);
                        float KW=0.f,KH=0.f;
                        GetTextSize(Row.Key,KW,KH,Font,TextScale);
                        DrawText(Row.Key,Background,RowX+(Row.KeyW-KW)*.5f,RowY+(RowH-KH)*.5f,Font,TextScale);
                        RowX+=Reserved;
                    }
                    float BW=0.f,BH=0.f;
                    GetTextSize(Row.Body,BW,BH,Font,Row.Scale);
                    DrawText(Row.Body,White,RowX,RowY+(RowH-BH)*.5f,Font,Row.Scale);
                    RowY+=RowH;
                }
                if (bHasAction && Spread<0.f)
                {
                    DrawLine(X-5.f,Y,X+5.f,Y,FLinearColor(.42f,.82f,1.f),1.5f);
                    DrawLine(X,Y-5.f,X,Y+5.f,FLinearColor(.42f,.82f,1.f),1.5f);
                }
            }
        }
    }
    DrawRadar();
    DrawQuest();
    DrawHotbar();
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
    // Scan at most once per second while either marker is absent.
    if ((!HutMarker.IsValid() || !ShadeMarker.IsValid() || !TreeMarker.IsValid() || !SafeSiteMarker.IsValid()) && World->GetTimeSeconds() >= NextRadarScan)
    {
        NextRadarScan = World->GetTimeSeconds() + 1.0;
        if (!HutMarker.IsValid()) for (TActorIterator<ANativeHutDoor> It(World); It; ++It)
        {
            HutMarker = *It;
            break;
        }
        if (!ShadeMarker.IsValid()) for (TActorIterator<ANativeShade> It(World); It; ++It)
        {
            ShadeMarker = *It;
            break;
        }
        if (!TreeMarker.IsValid()) for (TActorIterator<ANativeChoppableTree> It(World); It; ++It)
        {
            TreeMarker = *It;
            break;
        }
        if (!SafeSiteMarker.IsValid()) for (TActorIterator<ANativeShardNight> It(World); It; ++It)
        {
            SafeSiteMarker = *It;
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

    // Marker stays at the edge when outside the display range.
    const FVector Delta = Hut->GetActorLocation() - PlayerPawn->GetActorLocation();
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

    // Shade marker is a cyan diamond, at the actual NPC location. No labels/distances.
    if (const AActor* Shade = ShadeMarker.Get())
    {
        const FVector2D Raw = Project(Shade->GetActorLocation()-PlayerPawn->GetActorLocation())*(R/RadarRange);
        const FVector2D Pos = Raw.SizeSquared()>MarkerLimit*MarkerLimit ? Raw.GetSafeNormal()*MarkerLimit : Raw;
        const float SX = CX+static_cast<float>(Pos.X);
        const float SY = CY+static_cast<float>(Pos.Y);
        const float D = 5.f*Scale;
        const FLinearColor ShadeColor(.42f,.82f,1.f,1.f);
        DrawLine(SX,SY-D,SX+D,SY,ShadeColor,2.f*Scale);
        DrawLine(SX+D,SY,SX,SY+D,ShadeColor,2.f*Scale);
        DrawLine(SX,SY+D,SX-D,SY,ShadeColor,2.f*Scale);
        DrawLine(SX-D,SY,SX,SY-D,ShadeColor,2.f*Scale);
    }

    const auto* State = World->GetGameState<ANativeShardGameState>();
    if (State && State->IsShardSession() && State->GetQuest().GetPhase()==EShardQuestPhase::PrepareRitual &&
        !State->GetQuest().IsComplete(EShardObjective::Firewood))
    {
        if (const auto* Tree = Cast<ANativeChoppableTree>(TreeMarker.Get()))
        {
            const FVector2D Raw = Project(Tree->GetResourceLocation()-PlayerPawn->GetActorLocation())*(R/RadarRange);
            const FVector2D Pos = Raw.SizeSquared()>MarkerLimit*MarkerLimit ? Raw.GetSafeNormal()*MarkerLimit : Raw;
            const float TX = CX+static_cast<float>(Pos.X), TY = CY+static_cast<float>(Pos.Y);
            const float D = 6.f*Scale;
            const FLinearColor Green(.46f,.88f,.45f,1.f);
            DrawLine(TX,TY-D,TX-D,TY+D*.5f,Green,2.f*Scale);
            DrawLine(TX,TY-D,TX+D,TY+D*.5f,Green,2.f*Scale);
            DrawLine(TX-D,TY+D*.5f,TX+D,TY+D*.5f,Green,2.f*Scale);
            DrawLine(TX,TY+D*.5f,TX,TY+D,Green,2.f*Scale);
        }
    }

    // The plinth is a real world site; keep its marker until the crystal milestone.
    if (State && State->IsShardSession() && State->GetQuest().GetPhase()==EShardQuestPhase::PrepareRitual &&
        !State->GetQuest().IsComplete(EShardObjective::Crystal) && SafeSiteMarker.IsValid())
    {
        const FVector2D Raw = Project(SafeSiteMarker->GetActorLocation()-PlayerPawn->GetActorLocation())*(R/RadarRange);
        const FVector2D Pos = Raw.SizeSquared()>MarkerLimit*MarkerLimit ? Raw.GetSafeNormal()*MarkerLimit : Raw;
        const float SX = CX+static_cast<float>(Pos.X), SY = CY+static_cast<float>(Pos.Y);
        const float D = 5.f*Scale;
        const FLinearColor Violet(.76f,.62f,1.f,1.f);
        DrawLine(SX-D,SY-D,SX+D,SY-D,Violet,2.f*Scale);
        DrawLine(SX+D,SY-D,SX+D,SY+D,Violet,2.f*Scale);
        DrawLine(SX+D,SY+D,SX-D,SY+D,Violet,2.f*Scale);
        DrawLine(SX-D,SY+D,SX-D,SY-D,Violet,2.f*Scale);
    }

    // Player chevron, fixed at center, always facing up.
    const float P = 7.f*Scale;
    DrawLine(CX,CY-P,CX-P*.7f,CY+P*.7f,FLinearColor::Black,3.5f*Scale);
    DrawLine(CX,CY-P,CX+P*.7f,CY+P*.7f,FLinearColor::Black,3.5f*Scale);
    DrawLine(CX,CY-P,CX-P*.7f,CY+P*.7f,FLinearColor::White,1.8f*Scale);
    DrawLine(CX,CY-P,CX+P*.7f,CY+P*.7f,FLinearColor::White,1.8f*Scale);
}

void ANativeFPSHUD::DrawQuest()
{
    const UWorld* World = GetWorld();
    const auto* State = World ? World->GetGameState<ANativeShardGameState>() : nullptr;
    if (!Canvas || !GEngine || !IsValid(State) || !State->IsShardSession() || Canvas->ClipX<=0.f || Canvas->ClipY<=0.f) return;
    UFont* BodyFont = GEngine->GetMediumFont();
    UFont* TitleFont = GEngine->GetLargeFont();
    if (!BodyFont) return;
    if (!TitleFont) TitleFont = BodyFont;

    // Logical layout at 1080p. Unlike the previous SmallFont*Scale, size the
    // font from its measured line height, not from an assumed font asset size.
    // ClipX also constrains the card on narrow PIE or windowed viewports.
    const float S = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.5f,2.f),Canvas->ClipX/900.f);
    auto FontScale = [this,S](UFont* Font, float Pixels)
    {
        float W=0.f,H=0.f;
        GetTextSize(TEXT("Ag"),W,H,Font,1.f);
        return Pixels*S/FMath::Max(1.f,H);
    };
    auto Fit = [this](const FString& Text, UFont* Font, float Desired, float Available)
    {
        float W=0.f,H=0.f;
        GetTextSize(Text,W,H,Font,Desired);
        return W>Available && W>0.f ? Desired*Available/W : Desired;
    };
    const float LabelScale = FontScale(BodyFont,16.f);
    const float TitleScale = FontScale(TitleFont,30.f);
    const float BodyScale = FontScale(BodyFont,22.f);
    const float Left = 28.f*S, Top = 28.f*S;
    const float Width = 420.f*S, Padding = 20.f*S;
    const float X = Left+Padding, InnerWidth = Width-2.f*Padding;
    const FLinearColor Background(.018f,.026f,.041f,.92f);
    const FLinearColor Gold(.95f,.77f,.40f,1.f);
    const FLinearColor TitleColor(.96f,.97f,.99f,1.f);
    const FLinearColor Muted(.64f,.70f,.77f,1.f);
    const FLinearColor DoneColor(.54f,.82f,.70f,1.f);
    const FLinearColor Track(.13f,.18f,.23f,1.f);

    const FShardQuestProgress& Quest = State->GetQuest();
    const EShardQuestPhase Phase = Quest.GetPhase();
    struct FRow { FString Text; bool bChecked; bool bCheckbox; };
    TArray<FRow> Rows;
    if (Phase == EShardQuestPhase::FindHelp)
        Rows.Add({TEXT("Find someone who can help"),false,false});
    else if (Phase == EShardQuestPhase::Escaped)
        Rows.Add({TEXT("Quest completed"),true,false});
    else
    {
        Rows.Add({TEXT("Find matches"),Quest.IsComplete(EShardObjective::Matches),true});
        Rows.Add({TEXT("Collect firewood"),Quest.IsComplete(EShardObjective::Firewood),true});
        Rows.Add({TEXT("Obtain a crystal"),Quest.IsComplete(EShardObjective::Crystal),true});
        Rows.Add({TEXT("Perform the ritual"),Quest.IsComplete(EShardObjective::Ritual),true});
        if (Phase == EShardQuestPhase::PortalOpen)
            Rows.Add({TEXT("Enter the portal"),false,false});
    }
    int32 Complete = 0;
    int32 Total = 0;
    for (const FRow& Row : Rows)
        if (Row.bCheckbox) { ++Total; if (Row.bChecked) ++Complete; }

    const float RowH = 34.f*S;
    const float RowsTop = Top+Padding+72.f*S;
    const float Height = RowsTop-Top+Rows.Num()*RowH+Padding-4.f*S;
    // One card, no frames around individual objectives.
    DrawRect(FLinearColor(0.f,0.f,0.f,.25f),Left+3.f*S,Top+4.f*S,Width,Height);
    DrawRect(Background,Left,Top,Width,Height);
    DrawRect(Gold,Left,Top,3.f*S,Height);
    DrawText(TEXT("MAIN QUEST"),Gold,X,Top+Padding,BodyFont,LabelScale);
    if (Total>0)
    {
        const FString Counter = FString::Printf(TEXT("%d / %d"),Complete,Total);
        float W=0.f,H=0.f;
        GetTextSize(Counter,W,H,BodyFont,LabelScale);
        DrawText(Counter,Muted,X+InnerWidth-W,Top+Padding,BodyFont,LabelScale);
    }
    const FString Title = TEXT("Escape the Shard");
    DrawText(Title,TitleColor,X,Top+Padding+23.f*S,TitleFont,Fit(Title,TitleFont,TitleScale,InnerWidth));
    const float TrackY = RowsTop-12.f*S;
    if (Total>0)
    {
        const float Gap = 4.f*S;
        const float Segment = (InnerWidth-Gap*(Total-1))/Total;
        for (int32 I=0; I<Total; ++I)
            DrawRect(I<Complete ? DoneColor : Track,X+I*(Segment+Gap),TrackY,Segment,3.f*S);
    }
    else DrawRect(Track,X,TrackY,InnerWidth,2.f*S);

    float Y = RowsTop;
    for (const FRow& Row : Rows)
    {
        const float B=16.f*S;
        const float BY=Y+(RowH-B)*.5f;
        if (Row.bCheckbox)
        {
            const FLinearColor Outline = Row.bChecked ? DoneColor : Muted;
            if (Row.bChecked) DrawRect(FLinearColor(.14f,.28f,.23f,1.f),X,BY,B,B);
            DrawLine(X,BY,X+B,BY,Outline,1.2f*S);
            DrawLine(X+B,BY,X+B,BY+B,Outline,1.2f*S);
            DrawLine(X+B,BY+B,X,BY+B,Outline,1.2f*S);
            DrawLine(X,BY+B,X,BY,Outline,1.2f*S);
            if (Row.bChecked)
            {
                DrawLine(X+B*.20f,BY+B*.52f,X+B*.42f,BY+B*.75f,DoneColor,2.f*S);
                DrawLine(X+B*.42f,BY+B*.75f,X+B*.82f,BY+B*.24f,DoneColor,2.f*S);
            }
        }
        else
        {
            DrawRect(Row.bChecked ? DoneColor : Gold,X+5.f*S,Y+(RowH-6.f*S)*.5f,6.f*S,6.f*S);
        }
        const float TextX = X+28.f*S;
        const float TextScale = Fit(Row.Text,BodyFont,BodyScale,InnerWidth-28.f*S);
        float W=0.f,H=0.f;
        GetTextSize(Row.Text,W,H,BodyFont,TextScale);
        DrawText(Row.Text,Row.bChecked ? DoneColor : TitleColor,TextX,Y+(RowH-H)*.5f,BodyFont,TextScale);
        Y+=RowH;
    }
    if (State->IsQuestUpdateVisible())
    {
        const FString Notice = TEXT("QUEST UPDATED");
        const float NoticeScale = FontScale(BodyFont,18.f);
        float W=0.f,H=0.f;
        GetTextSize(Notice,W,H,BodyFont,NoticeScale);
        const float NoticeTop = Top+Height+8.f*S;
        DrawRect(Background,Left,NoticeTop,W+32.f*S,H+16.f*S);
        DrawRect(Gold,Left,NoticeTop,3.f*S,H+16.f*S);
        DrawText(Notice,Gold,Left+16.f*S,NoticeTop+8.f*S,BodyFont,NoticeScale);
    }
}

void ANativeFPSHUD::DrawDialogue(const FNativeDialogueLine& Line)
{
    if (!Canvas || !GEngine || Canvas->ClipX<=0.f || Canvas->ClipY<=0.f) return;
    UFont* Font = GEngine->GetMediumFont();
    if (!Font) return;
    // Match the quest/prompt palette and measure the actual engine font height.
    // Keep a safe horizontal margin even in a narrow PIE window.
    const float S = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.5f,2.f),Canvas->ClipX/1180.f);
    const float Width = 1040.f*S;
    const float Left = (Canvas->ClipX-Width)*.5f;
    const float Padding = 28.f*S;
    const float TextWidth = Width-2.f*Padding;
    const FLinearColor Gold(.95f,.77f,.40f,1.f);
    const FLinearColor White(.96f,.97f,.99f,1.f);
    const FLinearColor Background(.018f,.026f,.041f,.96f);
    const FLinearColor ReplyBackground(.055f,.075f,.105f,1.f);
    const FLinearColor Rule(.18f,.23f,.29f,1.f);
    float DummyW=0.f,FontH=0.f;
    GetTextSize(TEXT("Ag"),DummyW,FontH,Font,1.f);
    const float Unit = S/FMath::Max(1.f,FontH);
    const float SpeakerScale = 22.f*Unit;
    const float BodyScale = 28.f*Unit;
    const float ReplyScale = 24.f*Unit;
    const float KeyScale = 22.f*Unit;

    // Preserve the authored **keyword** emphasis while wrapping by measured width.
    struct FWord { FString Text; float X; int32 Row; bool bGold; float Scale; };
    TArray<FString> Tokens;
    FString(Line.Text).ParseIntoArrayWS(Tokens);
    TArray<FWord> Words;
    float SpaceW=0.f,UnusedH=0.f;
    GetTextSize(TEXT(" "),SpaceW,UnusedH,Font,BodyScale);
    SpaceW = FMath::Max(SpaceW,6.f*S);
    int32 Row = 0;
    float Cursor = 0.f;
    for (const FString& Token : Tokens)
    {
        const bool bGold = Token.Contains(TEXT("**"));
        const FString Word = Token.Replace(TEXT("**"),TEXT(""));
        if (Word.IsEmpty()) continue;
        float W=0.f,H=0.f;
        GetTextSize(Word,W,H,Font,BodyScale);
        const float WordScale = W>TextWidth ? BodyScale*TextWidth/W : BodyScale;
        W = FMath::Min(W,TextWidth);
        if (Cursor>0.f && Cursor+W>TextWidth) { ++Row; Cursor=0.f; }
        Words.Add({Word,Cursor,Row,bGold,WordScale});
        Cursor += W+SpaceW;
    }
    const float LineH = 39.f*S;
    const float BodyHeight = FMath::Max(2,Row+1)*LineH;
    const float ReplyHeight = 54.f*S;
    const float Height = Padding*2.f+22.f*S+14.f*S+BodyHeight+14.f*S+ReplyHeight;
    const float Top = Canvas->ClipY-36.f*S-Height;
    const float X = Left+Padding;
    const float BodyY = Top+Padding+36.f*S;
    const float ReplyY = BodyY+BodyHeight+14.f*S;

    DrawRect(FLinearColor(0.f,0.f,0.f,.32f),Left+4.f*S,Top+5.f*S,Width,Height);
    DrawRect(Background,Left,Top,Width,Height);
    DrawRect(Gold,Left,Top,3.f*S,Height);
    DrawText(TEXT("THE SHADE"),Gold,X,Top+Padding,Font,SpeakerScale);
    for (const FWord& Word : Words)
        DrawText(Word.Text,Word.bGold?Gold:White,X+Word.X,BodyY+Word.Row*LineH,Font,Word.Scale);

    // One clearly actionable answer, with a keycap matching interaction prompts.
    DrawRect(Rule,X,ReplyY-8.f*S,TextWidth,1.f*S);
    DrawRect(ReplyBackground,X,ReplyY,TextWidth,ReplyHeight);
    const float KeySize = 34.f*S;
    const float KeyX = X+10.f*S, KeyY = ReplyY+(ReplyHeight-KeySize)*.5f;
    DrawRect(Gold,KeyX,KeyY,KeySize,KeySize);
    float KW=0.f,KH=0.f;
    GetTextSize(TEXT("1"),KW,KH,Font,KeyScale);
    DrawText(TEXT("1"),Background,KeyX+(KeySize-KW)*.5f,KeyY+(KeySize-KH)*.5f,Font,KeyScale);
    const FString Reply(Line.Reply);
    const float ReplyX = KeyX+KeySize+14.f*S;
    const float Available = X+TextWidth-12.f*S-ReplyX;
    float RW=0.f,RH=0.f;
    GetTextSize(Reply,RW,RH,Font,ReplyScale);
    const float FittedScale = RW>Available ? ReplyScale*Available/RW : ReplyScale;
    GetTextSize(Reply,RW,RH,Font,FittedScale);
    DrawText(Reply,White,ReplyX,ReplyY+(ReplyHeight-RH)*.5f,Font,FittedScale);
}

void ANativeFPSHUD::DrawHotbar()
{
    const auto* PC = Cast<ANativeFPSPlayerController>(GetOwningPlayerController());
    const UWorld* World = GetWorld();
    const auto* State = World ? World->GetGameState<ANativeShardGameState>() : nullptr;
    if (!Canvas || !GEngine || !PC || !World ||
        ((!State || !State->IsShardSession()) && !World->GetMapName().EndsWith(TEXT("Lvl_Awakening")))) return;
    UFont* Font = GEngine->GetSmallFont();
    if (!Font) return;
    constexpr int32 Count = ANativeFPSPlayerController::InventoryCapacity;
    const float Scale = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.55f,2.f), Canvas->ClipX/550.f);
    const float Size = 72.f*Scale, Gap = 5.f*Scale;
    const float Left = (Canvas->ClipX-(Count*Size+(Count-1)*Gap))*.5f;
    const float Top = Canvas->ClipY-Size-24.f*Scale;
    const FLinearColor Gold(.95f,.77f,.40f,1.f), Muted(.48f,.62f,.55f,1.f);
    const FLinearColor White(.95f,.97f,.93f,1.f);
    for (int32 I=0; I<Count; ++I)
    {
        const float X = Left+I*(Size+Gap);
        const ANativePickup* Item = PC->GetInventoryItem(I);
        const bool bSelected = Item && PC->GetEquippedSlot()==I;
        DrawRect(bSelected?FLinearColor(.22f,.18f,.09f,.9f):FLinearColor(.025f,.047f,.044f,.85f),X,Top,Size,Size);
        const FLinearColor Border = bSelected?Gold:Muted;
        const float Thick = (bSelected?2.f:1.f)*Scale;
        DrawLine(X,Top,X+Size,Top,Border,Thick);
        DrawLine(X+Size,Top,X+Size,Top+Size,Border,Thick);
        DrawLine(X+Size,Top+Size,X,Top+Size,Border,Thick);
        DrawLine(X,Top+Size,X,Top,Border,Thick);
        DrawText(FString::FromInt(I+1),Border,X+5.f*Scale,Top+3.f*Scale,Font,Scale);
        if (!Item) continue;
        const float CX = X+Size*.5f, CY = Top+Size*.45f;
        if (Item->ItemKind == EShardItem::Axe)
        {
            DrawLine(CX+10.f*Scale,CY+18.f*Scale,CX-7.f*Scale,CY-13.f*Scale,FLinearColor(.57f,.34f,.16f),6.f*Scale);
            DrawLine(CX-18.f*Scale,CY-10.f*Scale,CX+4.f*Scale,CY-19.f*Scale,FLinearColor(.67f,.73f,.76f),12.f*Scale);
        }
        else if (Item->ItemKind == EShardItem::Matches)
        {
            DrawRect(FLinearColor(.72f,.59f,.37f),CX-12.f*Scale,CY-14.f*Scale,24.f*Scale,29.f*Scale);
            DrawRect(FLinearColor(.56f,.15f,.09f),CX-10.f*Scale,CY-10.f*Scale,20.f*Scale,21.f*Scale);
            DrawLine(CX-4.f*Scale,CY+6.f*Scale,CX+4.f*Scale,CY-6.f*Scale,Gold,2.f*Scale);
        }
        else if (Item->ItemKind == EShardItem::Firewood)
        {
            const FLinearColor Bark(.53f,.30f,.13f), End(.82f,.64f,.37f);
            for (int32 J=0; J<3; ++J)
            {
                const float DY=(J-1)*9.f*Scale;
                DrawLine(CX-13.f*Scale,CY+DY+5.f*Scale,CX+13.f*Scale,CY+DY-5.f*Scale,Bark,8.f*Scale);
                DrawRect(End,CX-16.f*Scale,CY+DY+2.f*Scale,6.f*Scale,6.f*Scale);
            }
        }
        else if (Item->ItemKind == EShardItem::Crystal)
        {
            const FLinearColor Cyan(.30f,.78f,1.f), Pale(.70f,.95f,1.f);
            DrawLine(CX,CY-19.f*Scale,CX-12.f*Scale,CY,Cyan,3.f*Scale);
            DrawLine(CX-12.f*Scale,CY,CX,CY+19.f*Scale,Cyan,3.f*Scale);
            DrawLine(CX,CY+19.f*Scale,CX+12.f*Scale,CY,Cyan,3.f*Scale);
            DrawLine(CX+12.f*Scale,CY,CX,CY-19.f*Scale,Cyan,3.f*Scale);
            DrawLine(CX,CY-19.f*Scale,CX,CY+19.f*Scale,Pale,3.f*Scale);
        }
        else if (Item->ItemKind == EShardItem::Pistol)
        {
            DrawRect(FLinearColor(.65,.72,.77),CX-18*Scale,CY-13*Scale,36*Scale,10*Scale);
            DrawLine(CX-10*Scale,CY-5*Scale,CX-15*Scale,CY+15*Scale,FLinearColor(.38,.43,.49),10*Scale);
            DrawLine(CX-4*Scale,CY-2*Scale,CX+6*Scale,CY+5*Scale,FLinearColor(.55,.60,.65),3*Scale);
        }
        else if (Item->ItemKind == EShardItem::Rifle)
        {
            const FLinearColor Steel(.65f,.72f,.77f), Dark(.38f,.43f,.49f);
            DrawRect(Steel,CX-12*Scale,CY-9*Scale,25*Scale,8*Scale);
            DrawLine(CX+10*Scale,CY-6*Scale,CX+23*Scale,CY-6*Scale,Steel,3*Scale);
            DrawLine(CX-12*Scale,CY-6*Scale,CX-22*Scale,CY-10*Scale,Dark,6*Scale);
            DrawLine(CX+2*Scale,CY-1*Scale,CX+5*Scale,CY+12*Scale,Dark,7*Scale);
        }
        FString Name=Item->GetItemName();
        float W=0.f,H=0.f;
        GetTextSize(Name,W,H,Font,Scale);
        const float TextScale = W>Size-6.f*Scale ? Scale*(Size-6.f*Scale)/W : Scale;
        GetTextSize(Name,W,H,Font,TextScale);
        DrawText(Name,bSelected?Gold:White,CX-W*.5f,Top+Size-H-3.f*Scale,Font,TextScale);
    }
}
