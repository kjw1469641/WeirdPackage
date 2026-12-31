// Copyright Epic Games, Inc. All Rights Reserved.

#include "TravelLoadingScreen.h"

#include "AssetCompilingManager.h"
#include "Brushes/SlateColorBrush.h"
#include "ContentStreaming.h"
#include "Engine/Engine.h"
#include "Engine/GameEngine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "PaperWidgetStyle.h"
#include "PipelineStateCache.h"
#include "Rendering/DrawElements.h"
#include "UObject/UObjectGlobals.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Neighborhood/NeighborhoodGenerator.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "WeirdPackageStartup.h"

#define LOCTEXT_NAMESPACE "TravelLoadingScreen"

namespace TravelScreen
{
	/** Seconds: the game goes dark, the scene comes out of the dark (and the same at the end). */
	constexpr float DarkTime = 0.25f;
	constexpr float LightTime = 0.35f;
	/** Shown at least this long, so a quick load does not flash. */
	constexpr float ShortestShow = 2.0f;
	/** After this long in the new map the game is shown whatever is still missing. */
	constexpr float LongestWait = 25.0f;

	enum EPicture { SkyNight, SkyDawn, FarNight, FarDawn, NearNight, NearDawn, Lamp, Glow, Beam, Moon, Shadow, Truck, Wheel, PictureCount };
	const TCHAR* const PictureNames[PictureCount] = {
		TEXT("T_LoadSkyNight"), TEXT("T_LoadSkyDawn"), TEXT("T_LoadFarNight"), TEXT("T_LoadFarDawn"), TEXT("T_LoadNearNight"),
		TEXT("T_LoadNearDawn"), TEXT("T_LoadLamp"), TEXT("T_LoadGlow"), TEXT("T_LoadBeam"), TEXT("T_LoadMoon"), TEXT("T_LoadShadow"),
		TEXT("T_LoadTruck"), TEXT("T_LoadWheel")};

	/** Only things that are true in the game. */
	TArray<FText> Tips()
	{
		return {
			LOCTEXT("Tip1", "유리, 거울, 탄산은 던지면 깨집니다. 문 앞에 살살 놓으세요."),
			LOCTEXT("Tip2", "완충재를 감은 상자는 던져도 덜 깨집니다."),
			LOCTEXT("Tip3", "유리 상자는 바닥에 오래 두면 금이 갑니다."),
			LOCTEXT("Tip4", "꽃은 어둡고 막힌 곳에 오래 두면 너무 자랍니다."),
			LOCTEXT("Tip5", "인형 앞에서는 받는 사람 이름을 부르지 마세요."),
			LOCTEXT("Tip6", "거울 상자는 비치는 곳에서 가짜 상자를 만들어 냅니다."),
			LOCTEXT("Tip7", "필수 택배를 빠뜨리면 평점이 크게 깎입니다."),
			LOCTEXT("Tip8", "손수레는 트럭 짐칸에 실어야 동네까지 따라옵니다."),
			LOCTEXT("Tip9", "서류와 인형은 비를 맞으면 망가집니다.")};
	}
}

/** What to draw. Written on the game thread before the widgets that read it are on screen. */
struct FTravelLoadingScene
{
	/** Only the darkening is drawn; the start screen lies underneath. */
	bool bStart = false;
	bool bDawn = false;
	/** The truck drives to the left (back to the warehouse). */
	bool bLeft = false;
	FText Title, Sub, TipHead, Tip;
	FSlateFontInfo TitleFont, SubFont, TipHeadFont, TipFont;
	float TipHeadWidth = 0.0f, TipWidth = 0.0f, TipHeight = 0.0f;
	double StartTime = 0.0;
	/** 0 while it stays. */
	double EndTime = 0.0;
	FSlateBrush Pictures[TravelScreen::PictureCount];
	FSlateBrush Paper, PaperShadow;
};

class STravelLoadingScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STravelLoadingScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, TSharedRef<FTravelLoadingScene, ESPMode::ThreadSafe> InScene)
	{
		Scene = InScene;
		SetCanTick(false);
		ForceVolatile(true);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		using namespace TravelScreen;
		const FTravelLoadingScene& S = *Scene;
		const double Now = FPlatformTime::Seconds();
		const float Time = static_cast<float>(Now - S.StartTime);
		const float Leaving = S.EndTime > 0.0 ? static_cast<float>(Now - S.EndTime) : -1.0f;
		const bool bScene = !S.bStart && Time >= DarkTime && Leaving < DarkTime;
		float Dark = Time < DarkTime ? Time / DarkTime : 1.0f - (Time - DarkTime) / LightTime;
		if (Leaving >= 0.0f)
		{
			Dark = Leaving < DarkTime ? Leaving / DarkTime : 1.0f - (Leaving - DarkTime) / LightTime;
		}
		Dark = FMath::Clamp(Dark, 0.0f, 1.0f);

		// Laid out for a height of 1080; the width follows the window.
		const FVector2f Local = FVector2f(Geometry.GetLocalSize());
		FPen Pen{Geometry, Out, Layer, Local.Y / 1080.0f};
		const float Width = Local.X / FMath::Max(Pen.Scale, UE_SMALL_NUMBER);
		if (bScene)
		{
			PaintRoad(Pen, S, Time, Width);
			PaintTruck(Pen, S, Time, Width);
			PaintText(Pen, S);
		}
		if (Dark > 0.0f)
		{
			Pen.Box(White, 0.0f, 0.0f, Width, 1080.0f, FLinearColor(0.004f, 0.006f, 0.009f, Dark));
		}
		return Pen.Layer;
	}

private:
	struct FPen
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Out;
		int32 Layer;
		float Scale;

		void Box(const FSlateBrush& Brush, float X, float Y, float W, float H, const FLinearColor& Tint = FLinearColor::White, float Angle = 0.0f)
		{
			const FVector2f Size(W * Scale, H * Scale);
			const FPaintGeometry Place = Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(X * Scale, Y * Scale)));
			if (Angle == 0.0f)
			{
				FSlateDrawElement::MakeBox(Out, ++Layer, Place, &Brush, ESlateDrawEffect::None, Tint);
			}
			else
			{
				FSlateDrawElement::MakeRotatedBox(Out, ++Layer, Place, &Brush, ESlateDrawEffect::None, Angle, FVector2f(Size * 0.5f), FSlateDrawElement::RelativeToElement, Tint);
			}
		}

		void Text(const FText& Value, const FSlateFontInfo& Font, float X, float Y, const FLinearColor& Color)
		{
			const FPaintGeometry Place = Geometry.ToPaintGeometry(FVector2f(1700.0f, 200.0f), FSlateLayoutTransform(Scale, FVector2f(X * Scale, Y * Scale)));
			FSlateDrawElement::MakeText(Out, ++Layer, Place, Value, Font, ESlateDrawEffect::None, Color);
		}
	};

	void PaintRoad(FPen& Pen, const FTravelLoadingScene& S, float Time, float Width) const
	{
		using namespace TravelScreen;
		// The truck stays in the middle and everything else goes by, the farther the slower.
		const float Direction = S.bLeft ? 1.0f : -1.0f;
		const auto Offset = [Time, Direction](float Speed, float Period)
		{
			const float Moved = FMath::Fmod(Time * Speed, Period);
			return Direction > 0.0f ? Moved - Period : -Moved;
		};
		Pen.Box(S.Pictures[S.bDawn ? SkyDawn : SkyNight], 0.0f, 0.0f, Width, 1080.0f);
		if (!S.bDawn)
		{
			Pen.Box(S.Pictures[Moon], Width - 450.0f, 112.0f, 180.0f, 180.0f);
		}
		constexpr float Strip = 2048.0f;
		for (float X = Offset(55.0f, Strip); X < Width; X += Strip)
		{
			Pen.Box(S.Pictures[S.bDawn ? FarDawn : FarNight], X, 264.0f, Strip, 512.0f);
		}
		// Half a strip further on, so the two rows do not start with the same gap.
		for (float X = Offset(170.0f, Strip) - Strip * 0.5f; X < Width; X += Strip)
		{
			Pen.Box(S.Pictures[S.bDawn ? NearDawn : NearNight], X, 290.0f, Strip, 512.0f);
		}
		Pen.Box(White, 0.0f, 800.0f, Width, 280.0f, FLinearColor::FromSRGBColor(S.bDawn ? FColor(75, 74, 85) : FColor(32, 37, 46)));
		// The row between the far houses and the road.
		Pen.Box(White, 0.0f, 774.0f, Width, 27.0f, FLinearColor::FromSRGBColor(S.bDawn ? FColor(84, 73, 92) : FColor(18, 26, 38)));
		constexpr float LampGap = 700.0f;
		for (float X = Offset(560.0f, LampGap); X < Width + 100.0f; X += LampGap)
		{
			Pen.Box(S.Pictures[Lamp], X, 418.0f, 96.0f, 400.0f);
			if (!S.bDawn)
			{
				Pen.Box(S.Pictures[Glow], X - 91.0f, 274.0f, 320.0f, 320.0f);
			}
		}
		const FLinearColor Mark = FLinearColor::FromSRGBColor(FColor(233, 223, 196)).CopyWithNewOpacity(0.5f);
		constexpr float MarkGap = 190.0f;
		for (float X = Offset(700.0f, MarkGap); X < Width; X += MarkGap)
		{
			Pen.Box(White, X, 968.0f, 100.0f, 10.0f, Mark);
		}
	}

	void PaintTruck(FPen& Pen, const FTravelLoadingScene& S, float Time, float Width) const
	{
		using namespace TravelScreen;
		// The picture is 1360 x 680 for 8 m; the wheel picture is 1 m wide.
		constexpr float K = 663.0f / 1360.0f;
		constexpr float WheelSize = 663.0f / 8.0f;
		const FVector2f Size(663.0f, 340.0f);
		const FVector2f At(Width * 0.5f - 331.0f, 624.0f);
		const FLinearColor Light = S.bDawn ? FLinearColor::White : FLinearColor(0.48f, 0.5f, 0.56f);
		Pen.Box(S.Pictures[Shadow], At.X + 10.0f, At.Y + 268.0f, 640.0f, 64.0f);
		if (!S.bDawn)
		{
			Pen.Box(S.Pictures[Beam], At.X + 640.0f, At.Y + 148.0f, 720.0f, 224.0f);
		}
		// Mirrored as a whole to drive to the left.
		const FGeometry Mirrored = Pen.Geometry.MakeChild(Size, FSlateLayoutTransform(Pen.Scale, At * Pen.Scale),
			S.bLeft ? FSlateRenderTransform(FScale2f(-1.0f, 1.0f)) : FSlateRenderTransform(), FVector2f(0.5f, 0.5f));
		FPen Own{Mirrored, Pen.Out, Pen.Layer, 1.0f};
		const float Bob = 1.6f * FMath::Sin(Time * 9.0f) + 1.1f * FMath::Sin(Time * 14.3f);
		Own.Box(S.Pictures[Truck], 0.0f, Bob, 663.0f, 331.5f, Light);
		const float Turn = FMath::Fmod(Time * 700.0f / (0.447f * WheelSize), UE_TWO_PI);
		for (const float X : {411.2f, 1091.6f})
		{
			Own.Box(S.Pictures[Wheel], X * K - WheelSize * 0.5f, 535.6f * K - WheelSize * 0.5f, WheelSize, WheelSize, Light, Turn + 0.001f);
		}
		Pen.Layer = Own.Layer;
	}

	void PaintText(FPen& Pen, const FTravelLoadingScene& S) const
	{
		Pen.Text(S.Title, S.TitleFont, 130.0f, 70.0f, PaperStyle::Cream);
		Pen.Text(S.Sub, S.SubFont, 136.0f, 232.0f, PaperStyle::Cream.CopyWithNewOpacity(0.88f));

		const FVector2f Size(S.TipHeadWidth + S.TipWidth + 88.0f, S.TipHeight + 26.0f);
		const FGeometry Strip = Pen.Geometry.MakeChild(Size, FSlateLayoutTransform(Pen.Scale, FVector2f(130.0f, 1046.0f - Size.Y) * Pen.Scale),
			FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(-1.0f))), FVector2f(0.0f, 0.5f));
		FPen Own{Strip, Pen.Out, Pen.Layer, 1.0f};
		const FMargin Around = PaperStyle::ShadowPadding();
		Own.Box(S.PaperShadow, -Around.Left, -Around.Top, Size.X + Around.Left + Around.Right, Size.Y + Around.Top + Around.Bottom, S.PaperShadow.TintColor.GetSpecifiedColor());
		Own.Box(S.Paper, 0.0f, 0.0f, Size.X, Size.Y, S.Paper.TintColor.GetSpecifiedColor());
		Own.Text(S.TipHead, S.TipHeadFont, 34.0f, 13.0f, PaperStyle::DeepRed);
		Own.Text(S.Tip, S.TipFont, 34.0f + S.TipHeadWidth + 20.0f, 13.0f, PaperStyle::Ink);
		Pen.Layer = Own.Layer;
	}

	TSharedPtr<FTravelLoadingScene, ESPMode::ThreadSafe> Scene;
	FSlateColorBrush White = FSlateColorBrush(FLinearColor::White);
};

static FAutoConsoleCommandWithWorldAndArgs GLoadingScreenCommand(TEXT("wp.LoadingScreen"),
	TEXT("Shows the travel loading screen without travelling: neighborhood | return | warehouse | menu | off"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		if (UTravelLoadingScreenSubsystem* Screen = GameInstance ? GameInstance->GetSubsystem<UTravelLoadingScreenSubsystem>() : nullptr)
		{
			Screen->Preview(Args.Num() > 0 ? Args[0] : TEXT("neighborhood"));
		}
	}));

void UTravelLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!FApp::CanEverRender())
	{
		return;
	}
	for (const TCHAR* Name : TravelScreen::PictureNames)
	{
		Textures.Add(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/UI/Loading/%s.%s"), Name, Name)));
	}
	PreLoadHandle = FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &UTravelLoadingScreenSubsystem::HandlePreLoadMap);
	PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UTravelLoadingScreenSubsystem::HandlePostLoadMap);
	if (GEngine)
	{
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UTravelLoadingScreenSubsystem::HandleTravelFailure);
	}
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UTravelLoadingScreenSubsystem::Tick));
}

void UTravelLoadingScreenSubsystem::Deinitialize()
{
	Remove();
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreLoadHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
	if (GEngine)
	{
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	Super::Deinitialize();
}

UTravelLoadingScreenSubsystem::EDestination UTravelLoadingScreenSubsystem::FindDestination(const FString& URL) const
{
	const auto ShortName = [](FString Name)
	{
		int32 Options = INDEX_NONE;
		if (Name.FindChar(TEXT('?'), Options))
		{
			Name.LeftInline(Options);
		}
		return FPackageName::GetShortName(UWorld::RemovePIEPrefix(Name));
	};
	const auto IsDelivery = [](const FString& Name) { return Name == TEXT("L_Neighborhood") || Name == TEXT("L_Villa"); };

	const FString To = ShortName(URL);
	const UWeirdPackageGameInstance* GameInstance = Cast<UWeirdPackageGameInstance>(GetGameInstance());
	// After losing the host the engine opens its default map on the way to the menu.
	if (GameInstance && (To == ShortName(GameInstance->MainMenuMap) || GameInstance->HasConnectionError()))
	{
		return EDestination::Menu;
	}
	if (IsDelivery(To))
	{
		return EDestination::Neighborhood;
	}
	if (To == TEXT("DeliveryTestMap"))
	{
		const UWorld* World = GetWorld();
		return World && IsDelivery(ShortName(World->GetOutermost()->GetName())) ? EDestination::Return : EDestination::Warehouse;
	}
	return EDestination::Other;
}

void UTravelLoadingScreenSubsystem::BeginTravel(const FString& URL)
{
	Show(FindDestination(URL), true);
}

void UTravelLoadingScreenSubsystem::Preview(const FString& Which)
{
	if (Which == TEXT("off"))
	{
		Finish();
		return;
	}
	Show(Which == TEXT("return") ? EDestination::Return : Which == TEXT("warehouse") ? EDestination::Warehouse
		: Which == TEXT("menu") ? EDestination::Menu : EDestination::Neighborhood, true);
	bPreview = Scene.IsValid();
}

void UTravelLoadingScreenSubsystem::Show(EDestination Destination, bool bFadeIn)
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (!Viewport || Textures.Num() == 0 || !FSlateApplication::IsInitialized())
	{
		return;
	}
	bPreview = false;
	LoadedAt = ArrivedAt = FilledAt = 0.0;
	SmoothFrames = 0;
	LastMissing = nullptr;
	const AGameStateBase* OldGameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	ExpectedPlayers = FMath::Max(ExpectedPlayers, OldGameState ? OldGameState->PlayerArray.Num() : 0);
	if (Scene && Scene->EndTime == 0.0 && ShownDestination == Destination)
	{
		// Announced before, now the map loads: the truck just drives on.
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const bool bAlreadyShown = Scene.IsValid();
	Remove();
	ShownDestination = Destination;

	Scene = MakeShared<FTravelLoadingScene, ESPMode::ThreadSafe>();
	FTravelLoadingScene& S = *Scene;
	S.StartTime = bAlreadyShown ? Now - TravelScreen::DarkTime - TravelScreen::LightTime : bFadeIn ? Now : Now - TravelScreen::DarkTime;
	S.bDawn = Destination == EDestination::Return || Destination == EDestination::Menu;
	S.bLeft = S.bDawn;
	S.Sub = LOCTEXT("Company", "꿈결물류 새벽 배송");
	switch (Destination)
	{
	case EDestination::Neighborhood:
	{
		S.Title = LOCTEXT("ToNeighborhood", "동네로 가는 중");
		const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
		if (GameState && GameState->DeliveryDay > 0)
		{
			S.Sub = FText::Format(LOCTEXT("CompanyRound", "꿈결물류 새벽 배송 · {0}라운드"), FText::AsNumber(GameState->DeliveryDay));
		}
		break;
	}
	case EDestination::Return:
		S.Title = LOCTEXT("ToWarehouseBack", "창고로 돌아가는 중");
		S.Sub = LOCTEXT("CompanyThanks", "꿈결물류 새벽 배송 · 수고했습니다");
		break;
	case EDestination::Warehouse:
		S.Title = LOCTEXT("ToWarehouse", "창고로 출근하는 중");
		break;
	case EDestination::Menu:
		S.Title = LOCTEXT("ToMenu", "퇴근하는 중");
		break;
	default:
		S.Title = LOCTEXT("Elsewhere", "이동하는 중");
		break;
	}
	const TArray<FText> Tips = TravelScreen::Tips();
	int32 Tip = FMath::RandHelper(Tips.Num());
	Tip = Tip == LastTip ? (Tip + 1) % Tips.Num() : Tip;
	LastTip = Tip;
	S.TipHead = LOCTEXT("TipHead", "알아 두기");
	S.Tip = Tips[Tip];
	S.TitleFont = PaperStyle::RawFont(116, true);
	S.TitleFont.LetterSpacing = -25;
	S.SubFont = PaperStyle::ScaledFont(30);
	S.TipHeadFont = PaperStyle::ScaledFont(30, true);
	S.TipFont = PaperStyle::ScaledFont(30);
	// Measured here: the widgets may be painted on another thread.
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	S.TipHeadWidth = Measure->Measure(S.TipHead, S.TipHeadFont).X;
	const FVector2f TipSize = FVector2f(Measure->Measure(S.Tip, S.TipFont));
	S.TipWidth = TipSize.X;
	S.TipHeight = TipSize.Y;
	for (int32 Index = 0; Index < TravelScreen::PictureCount; ++Index)
	{
		FSlateBrush& Brush = S.Pictures[Index];
		Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		if (Textures.IsValidIndex(Index) && Textures[Index])
		{
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.SetResourceObject(Textures[Index]);
			Brush.SetImageSize(FVector2f(Textures[Index]->GetSizeX(), Textures[Index]->GetSizeY()));
		}
	}
	S.Paper = *PaperStyle::PaperBrush();
	S.PaperShadow = *PaperStyle::ShadowBrush();

	Widget = SNew(STravelLoadingScreen, Scene.ToSharedRef());
	Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 100000);
	UE_LOG(LogTemp, Display, TEXT("[Loading] shown: %s"), *S.Title.ToString());
}

void UTravelLoadingScreenSubsystem::ShowStart()
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (GIsEditor || !Viewport || !GetMoviePlayer() || Scene || !FSlateApplication::IsInitialized())
	{
		return;
	}
	ShownDestination = EDestination::Start;
	Scene = MakeShared<FTravelLoadingScene, ESPMode::ThreadSafe>();
	Scene->bStart = true;
	Scene->StartTime = FPlatformTime::Seconds() - TravelScreen::DarkTime - TravelScreen::LightTime;
	const TSharedRef<FTravelLoadingScene, ESPMode::ThreadSafe> Shown = Scene.ToSharedRef();
	Widget = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SOverlay)
			.Visibility_Lambda([Shown]()
			{
				const bool bGone = Shown->EndTime > 0.0 && FPlatformTime::Seconds() - Shown->EndTime > TravelScreen::DarkTime;
				return bGone ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
			})
			+ SOverlay::Slot()
			[
				WeirdPackageStartup::CreateScreen()
			]
		]
		+ SOverlay::Slot()
		[
			SNew(STravelLoadingScreen, Shown)
		];
	Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 100000);
	InitCompleteHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddUObject(this, &UTravelLoadingScreenSubsystem::PaintStart);
	BeginFrameHandle = FCoreDelegates::OnBeginFrame.AddUObject(this, &UTravelLoadingScreenSubsystem::PaintStart);
	UE_LOG(LogTemp, Display, TEXT("[Loading] shown: start screen"));
}

void UTravelLoadingScreenSubsystem::PaintStart()
{
	UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
	if (!GameEngine || !Scene || !Scene->bStart || Scene->EndTime > 0.0 || ++StartPaints > 4 || GetMoviePlayer()->IsMovieCurrentlyPlaying())
	{
		return;
	}
	GameEngine->SwitchGameWindowToUseGameViewport();
	FSlateApplication::Get().Tick(ESlateTickType::TimeAndWidgets);
	FSlateApplication::Get().GetRenderer()->Sync();
	UE_LOG(LogTemp, Display, TEXT("[Loading] start screen painted ahead of the engine (%d)"), StartPaints);
}

void UTravelLoadingScreenSubsystem::Finish()
{
	HoldInput(false);
	ExpectedPlayers = 0;
	if (Scene && Scene->EndTime == 0.0)
	{
		Scene->EndTime = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("[Loading] done after %.1f s (%.1f s after the map loaded)"), Scene->EndTime - Scene->StartTime,
			LoadedAt > 0.0 ? Scene->EndTime - LoadedAt : 0.0);
	}
}

void UTravelLoadingScreenSubsystem::Remove()
{
	FCoreDelegates::OnFEngineLoopInitComplete.Remove(InitCompleteHandle);
	FCoreDelegates::OnBeginFrame.Remove(BeginFrameHandle);
	if (Widget)
	{
		if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	HoldInput(false);
	Widget.Reset();
	Scene.Reset();
	bPreview = false;
}

bool UTravelLoadingScreenSubsystem::IsCovering() const
{
	return Scene && Scene->EndTime == 0.0;
}

bool UTravelLoadingScreenSubsystem::HasArrived() const
{
	const UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay())
	{
		return false;
	}
	if (ShownDestination == EDestination::Menu || ShownDestination == EDestination::Other || ShownDestination == EDestination::Start)
	{
		return true;
	}
	const APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
	return Controller && Controller->GetPawn() && World->GetGameState();
}

const TCHAR* UTravelLoadingScreenSubsystem::GetMissing(double SinceArrival) const
{
	UWorld* World = GetWorld();
	const bool bTeamMap = ShownDestination == EDestination::Neighborhood || ShownDestination == EDestination::Return;
	// Someone may have quit on the way.
	if (bTeamMap && SinceArrival < 10.0)
	{
		int32 Here = 0;
		for (const APlayerState* Player : World->GetGameState()->PlayerArray)
		{
			Here += Player && Player->GetPawn() ? 1 : 0;
		}
		if (Here < ExpectedPlayers)
		{
			return TEXT("teammates");
		}
	}
	for (TActorIterator<ANeighborhoodGenerator> It(World); It; ++It)
	{
		if (!It->IsFullyPlanted())
		{
			return TEXT("grass");
		}
	}
#if WITH_EDITOR
	if (FAssetCompilingManager::Get().GetNumRemainingAssets() > 0)
	{
		return TEXT("shaders and assets");
	}
#endif
	if (PipelineStateCache::GetNumActivePipelinePrecompileTasks() > 0)
	{
		return TEXT("pipeline states");
	}
	// With a full texture pool some are wanted for ever.
	if (SinceArrival < 5.0 && IStreamingManager::Get().GetRenderAssetStreamingManager().GetNumWantingResources() > 0)
	{
		return TEXT("textures");
	}
	return SinceArrival < 1.0 || SmoothFrames < 20 ? TEXT("even frames") : nullptr;
}

void UTravelLoadingScreenSubsystem::HoldInput(bool bHold)
{
	APlayerController* Controller = bHold ? GetGameInstance()->GetFirstLocalPlayerController() : HeldController.Get();
	if (Controller && bHold != HeldController.IsValid())
	{
		Controller->SetIgnoreMoveInput(bHold);
		Controller->SetIgnoreLookInput(bHold);
		HeldController = bHold ? Controller : nullptr;
	}
}

bool UTravelLoadingScreenSubsystem::Tick(float DeltaTime)
{
	if (!Scene)
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	if (Scene->EndTime > 0.0)
	{
		if (Now - Scene->EndTime > TravelScreen::DarkTime + TravelScreen::LightTime)
		{
			Remove();
		}
		return true;
	}
	if (bPreview)
	{
		return true;
	}
	if (LoadedAt == 0.0)
	{
		// The host never came back and nothing failed either: do not hide the game for ever.
		if (Now - Scene->StartTime > 120.0)
		{
			Finish();
		}
		return true;
	}
	if (ArrivedAt == 0.0 && HasArrived())
	{
		ArrivedAt = Now;
		HoldInput(true);
	}
	SmoothFrames = ArrivedAt > 0.0 && DeltaTime < 0.06f ? SmoothFrames + 1 : 0;
	const TCHAR* Missing = ArrivedAt > 0.0 ? GetMissing(Now - ArrivedAt) : TEXT("own character");
	if (Missing && Missing != LastMissing)
	{
		UE_LOG(LogTemp, Display, TEXT("[Loading] %.1f s after the map loaded, waiting for: %s"), Now - LoadedAt, Missing);
	}
	LastMissing = Missing;
	if (FilledAt == 0.0 && ((Missing || Now - Scene->StartTime < TravelScreen::ShortestShow) && Now - LoadedAt < TravelScreen::LongestWait))
	{
		return true;
	}
	if (Scene->bStart)
	{
		// The bar code runs to its end first.
		if (FilledAt == 0.0)
		{
			FilledAt = Now;
			WeirdPackageStartup::FillBarcode();
		}
		if (Now - FilledAt < WeirdPackageStartup::BarcodeFillTime + 0.2f)
		{
			return true;
		}
	}
	Finish();
	return true;
}

void UTravelLoadingScreenSubsystem::HandlePreLoadMap(const FWorldContext& Context, const FString& MapName)
{
	if (Context.OwningGameInstance != GetGameInstance())
	{
		return;
	}
	if (!Context.World() || !Context.World()->HasBegunPlay())
	{
		ShowStart();
		return;
	}
	Show(FindDestination(MapName), false);
	IGameMoviePlayer* Player = GetMoviePlayer();
	if (Scene && Player && !Player->IsMovieCurrentlyPlaying())
	{
		FLoadingScreenAttributes Screen;
		Screen.WidgetLoadingScreen = SNew(STravelLoadingScreen, Scene.ToSharedRef());
		Screen.bAutoCompleteWhenLoadingCompletes = true;
		Player->SetupLoadingScreen(Screen);
	}
}

void UTravelLoadingScreenSubsystem::HandlePostLoadMap(UWorld* World)
{
	if (Scene && (!World || World->GetGameInstance() == GetGameInstance()))
	{
		LoadedAt = FPlatformTime::Seconds();
	}
}

void UTravelLoadingScreenSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
	if (!World || World->GetGameInstance() == GetGameInstance())
	{
		Finish();
	}
}

#undef LOCTEXT_NAMESPACE
