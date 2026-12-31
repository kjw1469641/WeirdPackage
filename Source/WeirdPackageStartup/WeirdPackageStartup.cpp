// Copyright Epic Games, Inc. All Rights Reserved.

// The screen while the game starts (2026-12-30, 진우 picked "송장 바코드"): the game's name on a shipping label whose
// bar code fills up. It is on screen before any asset can be loaded, so it uses picture files (Content/Slate/Loading,
// made by SourceArt/loading_screen) and no fonts. The small window before it is Content/Splash/Splash.bmp.
#include "WeirdPackageStartup.h"

#include "Brushes/SlateDynamicImageBrush.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"

class SStartupScreen : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SStartupScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&)
	{
		SetCanTick(false);
		ForceVolatile(true);
		Back = Picture(TEXT("StartBack"), FVector2f(1920.0f, 1080.0f));
		Label = Picture(TEXT("StartLabel"), FVector2f(1180.0f, 690.0f));
		Barcode = Picture(TEXT("StartBarcode"), FVector2f(960.0f, 130.0f));
		Sticker = Picture(TEXT("StartSticker"), FVector2f(260.0f, 110.0f));
		Note = Picture(TEXT("StartNote"), FVector2f(400.0f, 60.0f));
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920.0, 1080.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const double Now = FPlatformTime::Seconds();
		if (FirstPaint == 0.0)
		{
			FirstPaint = Now;
		}
		// Nobody knows how long the start takes, so the bars come ever slower and never quite finish.
		// Once the game is ready (FillBarcode) they run to the end.
		float Progress = 0.94f * (1.0f - FMath::Exp(-static_cast<float>((FillStart > 0.0 ? FillStart : Now) - FirstPaint) / 4.0f));
		if (FillStart > 0.0)
		{
			Progress = FMath::InterpEaseInOut(Progress, 1.0f, FMath::Clamp(static_cast<float>(Now - FillStart) / WeirdPackageStartup::BarcodeFillTime, 0.0f, 1.0f), 2.0f);
		}

		// Laid out for a height of 1080; the width follows the window.
		const FVector2f Local = FVector2f(Geometry.GetLocalSize());
		const float Scale = Local.Y / 1080.0f;
		const float Width = Local.X / FMath::Max(Scale, UE_SMALL_NUMBER);
		const auto Draw = [&Out, &Layer](const FGeometry& On, const FSlateBrush& Brush, const FVector2f& Position, const FVector2f& Size, float With)
		{
			FSlateDrawElement::MakeBox(Out, ++Layer, On.ToPaintGeometry(Size * With, FSlateLayoutTransform(Position * With)), &Brush);
		};
		const float BackWidth = FMath::Max(Width, 1920.0f);
		Draw(Geometry, *Back, FVector2f((Width - BackWidth) * 0.5f, 0.0f), FVector2f(BackWidth, 1080.0f), Scale);

		const FVector2f LabelSize(1180.0f, 690.0f);
		const FGeometry OnLabel = Geometry.MakeChild(LabelSize, FSlateLayoutTransform(Scale, FVector2f(Width * 0.5f - 580.0f, 185.0f) * Scale),
			FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(-1.5f))), FVector2f(0.5f, 0.5f));
		Draw(OnLabel, *Label, FVector2f::ZeroVector, LabelSize, 1.0f);
		Barcode->SetUVRegion(FBox2f(FVector2f::ZeroVector, FVector2f(Progress, 1.0f)));
		Draw(OnLabel, *Barcode, FVector2f(97.0f, 451.0f), FVector2f(960.0f * Progress, 130.0f), 1.0f);
		Draw(Geometry, *Sticker, FVector2f(Width * 0.5f + 430.0f, 666.0f), FVector2f(260.0f, 110.0f), Scale);
		Draw(Geometry, *Note, FVector2f(Width * 0.5f - 200.0f, 922.0f), FVector2f(400.0f, 60.0f), Scale);
		return Layer;
	}

private:
	/** One brush per file for all copies: a brush that goes away takes the loaded picture with it, also from the other copy. */
	static TSharedPtr<FSlateDynamicImageBrush> Picture(const TCHAR* Name, const FVector2f& Size)
	{
		static TMap<FString, TWeakPtr<FSlateDynamicImageBrush>> Loaded;
		TWeakPtr<FSlateDynamicImageBrush>& Known = Loaded.FindOrAdd(Name);
		TSharedPtr<FSlateDynamicImageBrush> Brush = Known.Pin();
		if (!Brush)
		{
			Brush = MakeShared<FSlateDynamicImageBrush>(FName(*(FPaths::ProjectContentDir() / TEXT("Slate/Loading") / Name + TEXT(".png"))), FVector2D(Size));
			Known = Brush;
		}
		return Brush;
	}

	TSharedPtr<FSlateDynamicImageBrush> Back, Label, Barcode, Sticker, Note;
	/** Shared by the copies; they are never painted at the same time. */
	static double FirstPaint;

public:
	/** 0 until the game is ready. */
	static double FillStart;
};

double SStartupScreen::FirstPaint = 0.0;
double SStartupScreen::FillStart = 0.0;

void WeirdPackageStartup::FillBarcode()
{
	SStartupScreen::FillStart = FPlatformTime::Seconds();
}

TSharedRef<SWidget> WeirdPackageStartup::CreateScreen()
{
	return SNew(SStartupScreen);
}

class FWeirdPackageStartupModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Null in the editor, in commandlets and without a screen.
		if (IGameMoviePlayer* Player = GetMoviePlayer())
		{
			FLoadingScreenAttributes Screen;
			Screen.WidgetLoadingScreen = SNew(SStartupScreen);
			Screen.MinimumLoadingScreenDisplayTime = 2.5f;
			Screen.bAutoCompleteWhenLoadingCompletes = true;
			Player->SetupLoadingScreen(Screen);
		}
	}
};

IMPLEMENT_MODULE(FWeirdPackageStartupModule, WeirdPackageStartup);
