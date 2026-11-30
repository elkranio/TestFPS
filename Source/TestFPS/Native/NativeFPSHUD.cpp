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
            if (!Hint.IsEmpty() && GEngine)
            {
                UFont* Font = GEngine->GetMediumFont();
                float W=0.f,H=0.f;
                const float Scale = FMath::Min(FMath::Clamp(Canvas->ClipY/1080.f,.55f,1.6f),Canvas->ClipX/800.f);
                GetTextSize(Hint,W,H,Font,Scale);
                const float X = (Canvas->ClipX-W)*.5f, Y = Canvas->ClipY-80.f*Scale;
                DrawRect(FLinearColor(0.f,0.f,0.f,.75f),X-12.f*Scale,Y-6.f*Scale,W+24.f*Scale,H+12.f*Scale);
                DrawText(Hint,FLinearColor::White,X,Y,Font,Scale);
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
    if (Spread>=0.f && AimPC->PlayerCameraManager)
    {
        const float HalfFov = FMath::DegreesToRadians(AimPC->PlayerCameraManager->GetFOVAngle()*.5f);
        const float Radius = FMath::Max(4.f, X*FMath::Tan(FMath::DegreesToRadians(Spread))/FMath::Max(.01f,FMath::Tan(HalfFov)));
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
    if (!Canvas || !GEngine || !IsValid(State) || !State->IsShardSession()) return;
    UFont* SmallFont = GEngine->GetSmallFont();
    UFont* MediumFont = GEngine->GetMediumFont();
    if (!SmallFont || !MediumFont) return;

    const FShardQuestProgress& Quest = State->GetQuest();
    const EShardQuestPhase Phase = Quest.GetPhase();
    const float Scale = FMath::Clamp(Canvas->ClipY / 1080.f, .55f, 2.f);
    const float Left = 24.f*Scale;
    const float Top = 24.f*Scale;
    const float Padding = 14.f*Scale;
    const FLinearColor Muted(.64f,.74f,.69f,1.f);
    const FLinearColor TitleColor(.95f,.97f,.93f,1.f);
    const FLinearColor DoneColor(.48f,.86f,.59f,1.f);
    const FLinearColor Background(.025f,.047f,.044f,.85f);

    struct FRow
    {
        FString Text;
        bool bChecked;
        bool bCheckbox;
    };
    TArray<FRow> Rows;
    if (Phase == EShardQuestPhase::FindHelp)
    {
        Rows.Add({TEXT("Find someone who can help"),false,false});
    }
    else if (Phase == EShardQuestPhase::Escaped)
    {
        Rows.Add({TEXT("Quest completed"),true,false});
    }
    else
    {
        Rows.Add({TEXT("Find matches"),Quest.IsComplete(EShardObjective::Matches),true});
        Rows.Add({TEXT("Collect firewood"),Quest.IsComplete(EShardObjective::Firewood),true});
        Rows.Add({TEXT("Obtain a crystal"),Quest.IsComplete(EShardObjective::Crystal),true});
        Rows.Add({TEXT("Perform the ritual"),Quest.IsComplete(EShardObjective::Ritual),true});
        if (Phase == EShardQuestPhase::PortalOpen)
            Rows.Add({TEXT("Enter the portal"),false,false});
    }

    const FString Header = TEXT("CURRENT QUEST");
    const FString Title = TEXT("Escape the Shard");
    float Width = 0.f, HeaderH = 0.f, TitleH = 0.f, TextW = 0.f, TextH = 0.f;
    GetTextSize(Header,Width,HeaderH,SmallFont,Scale);
    GetTextSize(Title,TextW,TitleH,MediumFont,Scale);
    Width = FMath::Max(Width,TextW);
    float RowH = 0.f;
    for (const FRow& Row : Rows)
    {
        GetTextSize(Row.Text,TextW,TextH,SmallFont,Scale);
        Width = FMath::Max(Width,TextW+(Row.bCheckbox?19.f*Scale:0.f));
        RowH = FMath::Max(RowH,TextH);
    }
    RowH += 6.f*Scale;
    const float Height = Padding*2.f+HeaderH+TitleH+10.f*Scale+Rows.Num()*RowH;
    DrawRect(Background,Left,Top,Width+Padding*2.f,Height);
    const float X = Left+Padding;
    float Y = Top+Padding;
    DrawText(Header,Muted,X,Y,SmallFont,Scale);
    Y += HeaderH+3.f*Scale;
    DrawText(Title,TitleColor,X,Y,MediumFont,Scale);
    Y += TitleH+7.f*Scale;
    for (const FRow& Row : Rows)
    {
        const FLinearColor Color = Row.bChecked ? DoneColor : TitleColor;
        if (Row.bCheckbox)
        {
            const float B = 10.f*Scale;
            const float BY = Y+(RowH-6.f*Scale-B)*.5f;
            DrawLine(X,BY,X+B,BY,Muted,Scale);
            DrawLine(X+B,BY,X+B,BY+B,Muted,Scale);
            DrawLine(X+B,BY+B,X,BY+B,Muted,Scale);
            DrawLine(X,BY+B,X,BY,Muted,Scale);
            if (Row.bChecked)
            {
                DrawLine(X+2.f*Scale,BY+B*.55f,X+B*.45f,BY+B*.8f,DoneColor,1.5f*Scale);
                DrawLine(X+B*.45f,BY+B*.8f,X+B*.85f,BY+B*.2f,DoneColor,1.5f*Scale);
            }
        }
        DrawText(Row.Text,Color,X+(Row.bCheckbox?19.f*Scale:0.f),Y,SmallFont,Scale);
        Y += RowH;
    }
    if (State->IsQuestUpdateVisible())
    {
        const FString Notice = TEXT("QUEST UPDATED");
        float NoticeW=0.f, NoticeH=0.f;
        GetTextSize(Notice,NoticeW,NoticeH,SmallFont,Scale);
        DrawRect(Background,Left,Top+Height+8.f*Scale,NoticeW+Padding*2.f,NoticeH+12.f*Scale);
        DrawText(Notice,FLinearColor(.95f,.77f,.40f),Left+Padding,Top+Height+14.f*Scale,SmallFont,Scale);
    }
}

void ANativeFPSHUD::DrawDialogue(const FNativeDialogueLine& Line)
{
    if (!Canvas || !GEngine) return;
    UFont* Font = GEngine->GetMediumFont();
    UFont* Small = GEngine->GetSmallFont();
    if (!Font || !Small) return;
    const float Scale = FMath::Clamp(Canvas->ClipY/1080.f,.55f,2.f);
    const float Width = FMath::Min(900.f*Scale,Canvas->ClipX*.88f);
    const float Padding = 24.f*Scale;
    const float TextWidth = Width-2.f*Padding;
    const float Left = (Canvas->ClipX-Width)*.5f;
    const FLinearColor Gold(.95f,.77f,.40f,1.f);
    const FLinearColor White(.95f,.97f,.93f,1.f);
    const FLinearColor Muted(.66f,.75f,.70f,1.f);
    const FLinearColor Background(.025f,.047f,.044f,.94f);
    struct FWord { FString Text; float X; int32 Row; bool bGold; };
    TArray<FString> Tokens;
    FString(Line.Text).ParseIntoArrayWS(Tokens);
    TArray<FWord> Words;
    float SpaceW=0.f, FontH=0.f;
    GetTextSize(TEXT(" "),SpaceW,FontH,Font,Scale);
    float DummyW=0.f;
    GetTextSize(TEXT("Ag"),DummyW,FontH,Font,Scale);
    const float LineH = FontH+5.f*Scale;
    int32 Row = 0;
    float Cursor = 0.f;
    for (const FString& Token : Tokens)
    {
        const bool bGold = Token.Contains(TEXT("**"));
        const FString Word = Token.Replace(TEXT("**"),TEXT(""));
        float W=0.f,H=0.f;
        GetTextSize(Word,W,H,Font,Scale);
        if (Cursor>0.f && Cursor+W>TextWidth) { ++Row; Cursor=0.f; }
        Words.Add({Word,Cursor,Row,bGold});
        Cursor += W+SpaceW;
    }
    float HeaderW=0.f, HeaderH=0.f, ReplyW=0.f, ReplyH=0.f;
    GetTextSize(TEXT("THE SHADE"),HeaderW,HeaderH,Small,Scale);
    const FString Reply = FString::Printf(TEXT("[1] %s"),Line.Reply);
    // Fit the short reply at narrow viewport sizes as well.
    GetTextSize(Reply,ReplyW,ReplyH,Font,Scale);
    const float ReplyScale = ReplyW>TextWidth ? Scale*TextWidth/ReplyW : Scale;
    const float Height = Padding*2.f+HeaderH+14.f*Scale+(Row+1)*LineH+18.f*Scale+ReplyH+16.f*Scale;
    const float Top = Canvas->ClipY-40.f*Scale-Height;
    DrawRect(Background,Left,Top,Width,Height);
    DrawRect(Gold,Left,Top,3.f*Scale,Height);
    DrawText(TEXT("THE SHADE"),Gold,Left+Padding,Top+Padding,Small,Scale);
    const float BodyY = Top+Padding+HeaderH+14.f*Scale;
    for (const FWord& Word : Words)
        DrawText(Word.Text,Word.bGold?Gold:White,Left+Padding+Word.X,BodyY+Word.Row*LineH,Font,Scale);
    const float ReplyY = BodyY+(Row+1)*LineH+18.f*Scale;
    DrawLine(Left+Padding,ReplyY-8.f*Scale,Left+Width-Padding,ReplyY-8.f*Scale,Muted,Scale);
    DrawText(Reply,Gold,Left+Padding,ReplyY,Font,ReplyScale);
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
