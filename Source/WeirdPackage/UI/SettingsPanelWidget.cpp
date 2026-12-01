// Copyright Epic Games, Inc. All Rights Reserved.

#include "SettingsPanelWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Styling/CoreStyle.h"
#include "Engine/Font.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SettingsPanel"

namespace SettingsLook
{
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	const FLinearColor Rule = FLinearColor::FromSRGBColor(FColor(216, 204, 176));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
	const int32 FrameRates[] = {30, 60, 120, 144, 165, 240, 0};
}

FSlateFontInfo USettingsPanelWidget::MakeFont(int32 Size, bool bBold) const
{
	if (LoadedBodyFont)
	{
		return FSlateFontInfo(LoadedBodyFont, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}
	FSlateFontInfo Fallback = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	return Fallback;
}

void USettingsPanelWidget::LoadPending()
{
	UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get();
	if (!Settings)
	{
		return;
	}
	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	const FIntPoint Current = Settings->GetScreenResolution();
	Resolutions.AddUnique(Current);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y || (A.X * A.Y == B.X * B.Y && A.X < B.X); });

	switch (Settings->GetFullscreenMode())
	{
	case EWindowMode::Fullscreen: Pending.WindowMode = 0; break;
	case EWindowMode::WindowedFullscreen: Pending.WindowMode = 1; break;
	default: Pending.WindowMode = 2; break;
	}
	Pending.ResolutionIndex = Resolutions.IndexOfByKey(Current);
	Pending.Quality = Settings->GetOverallScalabilityLevel();
	const int32 Limit = FMath::RoundToInt(Settings->GetFrameRateLimit());
	Pending.FrameRateIndex = UE_ARRAY_COUNT(SettingsLook::FrameRates) - 1;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SettingsLook::FrameRates); ++Index)
	{
		if (SettingsLook::FrameRates[Index] == Limit)
		{
			Pending.FrameRateIndex = Index;
		}
	}
	Pending.bVSync = Settings->IsVSyncEnabled();
	Pending.Brightness = Settings->Brightness;
	Pending.FieldOfView = Settings->FieldOfView;
	Pending.MasterVolume = Settings->MasterVolume;
	Pending.MouseSensitivity = Settings->MouseSensitivity;
	Pending.bInvertY = Settings->bInvertMouseY;
	Pending.PlayerName = Settings->PlayerName;
	Pending.Keys.Reset();
	for (const FWPKeyBinding& Binding : WPKeyBindings::All())
	{
		Pending.Keys.Add(Binding.Id, WPKeyBindings::GetKey(Binding.Id));
	}
}

void USettingsPanelWidget::FillDefaultKeys()
{
	Pending.Keys.Reset();
	for (const FWPKeyBinding& Binding : WPKeyBindings::All())
	{
		Pending.Keys.Add(Binding.Id, Binding.DefaultKey);
	}
}

void USettingsPanelWidget::SetPendingKey(FName BindingId, const FKey& Key)
{
	const FWPKeyBinding* Binding = WPKeyBindings::Find(BindingId);
	if (!Binding)
	{
		return;
	}
	if (WPKeyBindings::IsReserved(Key))
	{
		StatusText = FText::Format(LOCTEXT("KeyReserved", "{0} 키는 쓸 수 없습니다."), WPKeyBindings::KeyLabel(Key));
		return;
	}
	const FKey Old = Pending.Keys.FindRef(BindingId);
	for (TPair<FName, FKey>& Pair : Pending.Keys)
	{
		if (Pair.Key != BindingId && Pair.Value == Key)
		{
			// The key was in use: the two bindings trade keys.
			Pair.Value = Old;
			const FWPKeyBinding* Other = WPKeyBindings::Find(Pair.Key);
			StatusText = FText::Format(LOCTEXT("KeySwapped", "{0}와(과) {1} 키를 맞바꿨습니다."), Binding->Label, Other ? Other->Label : FText::GetEmpty());
			Pending.Keys.Add(BindingId, Key);
			return;
		}
	}
	Pending.Keys.Add(BindingId, Key);
	StatusText = FText::Format(LOCTEXT("KeySet", "{0}: {1}. 적용을 누르면 저장됩니다."), Binding->Label, WPKeyBindings::KeyLabel(Key));
}

FReply USettingsPanelWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (CapturingKeyId.IsNone())
	{
		return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
	}
	const FName Id = CapturingKeyId;
	CapturingKeyId = NAME_None;
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		StatusText = LOCTEXT("KeyCancel", "키 바꾸기를 취소했습니다.");
	}
	else
	{
		SetPendingKey(Id, InKeyEvent.GetKey());
	}
	return FReply::Handled();
}

FReply USettingsPanelWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (CapturingKeyId.IsNone())
	{
		return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
	}
	const FName Id = CapturingKeyId;
	CapturingKeyId = NAME_None;
	SetPendingKey(Id, InMouseEvent.GetEffectingButton());
	return FReply::Handled();
}

void USettingsPanelWidget::ApplyPending()
{
	UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get();
	if (!Settings)
	{
		return;
	}
	const EWindowMode::Type Modes[] = {EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed};
	Settings->SetFullscreenMode(Modes[FMath::Clamp(Pending.WindowMode, 0, 2)]);
	if (Resolutions.IsValidIndex(Pending.ResolutionIndex))
	{
		Settings->SetScreenResolution(Resolutions[Pending.ResolutionIndex]);
	}
	if (Pending.Quality >= 0)
	{
		Settings->SetOverallScalabilityLevel(Pending.Quality);
	}
	Settings->SetFrameRateLimit(static_cast<float>(SettingsLook::FrameRates[Pending.FrameRateIndex]));
	Settings->SetVSyncEnabled(Pending.bVSync);
	Settings->Brightness = Pending.Brightness;
	Settings->FieldOfView = Pending.FieldOfView;
	Settings->MasterVolume = Pending.MasterVolume;
	Settings->MouseSensitivity = Pending.MouseSensitivity;
	Settings->bInvertMouseY = Pending.bInvertY;
	Settings->PlayerName = Pending.PlayerName.TrimStartAndEnd().Left(16);
	Settings->KeyOverrides.Reset();
	for (const FWPKeyBinding& Binding : WPKeyBindings::All())
	{
		const FKey Key = Pending.Keys.FindRef(Binding.Id);
		if (Key.IsValid() && Key != Binding.DefaultKey)
		{
			Settings->KeyOverrides.Add(Binding.Id, Key);
		}
	}
	Settings->ApplySettings(false);
	Settings->ApplyCustomSettings(GetWorld());
	Settings->SaveSettings();
	StatusText = LOCTEXT("Applied", "적용하고 저장했습니다.");
	UE_LOG(LogTemp, Display, TEXT("[Settings] applied: mode %d res %dx%d quality %d fps %d vsync %d bright %.2f fov %.0f vol %.2f sens %.2f invert %d name '%s'"),
		Pending.WindowMode, Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y, Pending.Quality,
		SettingsLook::FrameRates[Pending.FrameRateIndex], Pending.bVSync, Pending.Brightness, Pending.FieldOfView,
		Pending.MasterVolume, Pending.MouseSensitivity, Pending.bInvertY, *Settings->PlayerName);
}

void USettingsPanelWidget::ResetToDefaults()
{
	const FIntPoint Keep = Resolutions.IsValidIndex(Pending.ResolutionIndex) ? Resolutions[Pending.ResolutionIndex] : FIntPoint(1920, 1080);
	const FString KeepName = Pending.PlayerName;
	Pending = FPending();
	Pending.ResolutionIndex = Resolutions.IndexOfByKey(Keep);
	Pending.PlayerName = KeepName;
	FillDefaultKeys();
	CapturingKeyId = NAME_None;
	StatusText = LOCTEXT("Defaults", "기본값으로 바꿨습니다. 적용을 누르면 저장됩니다.");
}

void USettingsPanelWidget::ClosePanel()
{
	RemoveFromParent();
	if (OnClosed)
	{
		OnClosed();
	}
}

void USettingsPanelWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	PanelRoot.Reset();
	ScrollBox.Reset();
}

void USettingsPanelWidget::ScrollToKeys()
{
	if (ScrollBox.IsValid())
	{
		ScrollBox->ScrollToEnd();
	}
}

TSharedRef<SWidget> USettingsPanelWidget::MakeHeading(const FText& Text) const
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Text(Text).Font(MakeFont(24, true)).ColorAndOpacity(FSlateColor(SettingsLook::Red))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(2.0f)[SNew(SBorder).BorderImage(&RuleBrush)]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeTextButton(const FText& Label, const FSlateBrush* Face, const FLinearColor& TextColor, TFunction<void()> OnClick)
{
	return SNew(SButton)
		.ButtonStyle(&PlainButton)
		.ContentPadding(FMargin(0.0f))
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(SBorder).BorderImage(Face).Padding(FMargin(26.0f, 8.0f))
			[
				SNew(STextBlock).Text(Label).Font(MakeFont(22, true)).ColorAndOpacity(FSlateColor(TextColor))
			]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeSelectorRow(const FText& Label, TFunction<FText()> ValueText, TFunction<void(int32)> Step)
{
	const auto Arrow = [this, Step](const FText& Glyph, int32 Direction) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&StepButton)
			.ContentPadding(FMargin(12.0f, 2.0f))
			.OnClicked_Lambda([this, Step, Direction]() { Step(Direction); StatusText = FText::GetEmpty(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Glyph).Font(MakeFont(22, true)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
			];
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(MakeFont(20)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(FText::FromString(TEXT("<")), -1)]
		+ SHorizontalBox::Slot().FillWidth(0.55f).VAlign(VAlign_Center).HAlign(HAlign_Center)
		[
			SNew(STextBlock).Text_Lambda([ValueText]() { return ValueText(); }).Font(MakeFont(20, true)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(FText::FromString(TEXT(">")), 1)];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeSliderRow(const FText& Label, float Min, float Max, float* Value, TFunction<FText()> ValueText)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(MakeFont(20)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		]
		+ SHorizontalBox::Slot().FillWidth(0.42f).VAlign(VAlign_Center).Padding(8.0f, 0.0f)
		[
			SNew(SSlider)
			.MinValue(Min)
			.MaxValue(Max)
			.Value_Lambda([Value]() { return *Value; })
			.OnValueChanged_Lambda([this, Value](float NewValue) { *Value = NewValue; StatusText = FText::GetEmpty(); })
			.SliderBarColor(FSlateColor(SettingsLook::Rule))
			.SliderHandleColor(FSlateColor(SettingsLook::Red))
		]
		+ SHorizontalBox::Slot().FillWidth(0.13f).VAlign(VAlign_Center).HAlign(HAlign_Right)
		[
			SNew(STextBlock).Text_Lambda([ValueText]() { return ValueText(); }).Font(MakeFont(20, true)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeTextRow(const FText& Label, FString* Value)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(MakeFont(20)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		]
		+ SHorizontalBox::Slot().FillWidth(0.55f).VAlign(VAlign_Center)
		[
			SNew(SEditableTextBox)
			.Text_Lambda([Value]() { return FText::FromString(*Value); })
			.HintText(LOCTEXT("NameHint", "비우면 컴퓨터 이름"))
			.Font(MakeFont(20))
			.OnTextChanged_Lambda([this, Value](const FText& NewText) { *Value = NewText.ToString().Left(16); StatusText = FText::GetEmpty(); })
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeKeyRow(FName BindingId, const FText& Label)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.55f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(MakeFont(19)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
		]
		+ SHorizontalBox::Slot().FillWidth(0.45f).VAlign(VAlign_Center)
		[
			SNew(SButton)
			.ButtonStyle(&StepButton)
			.ContentPadding(FMargin(12.0f, 3.0f))
			.HAlign(HAlign_Center)
			.OnClicked_Lambda([this, BindingId]()
			{
				CapturingKeyId = BindingId;
				StatusText = LOCTEXT("KeyPress", "새 키를 누르세요. Esc는 취소.");
				SetKeyboardFocus();
				return FReply::Handled();
			})
			[
				SNew(SBorder).BorderImage(&RuleBrush).Padding(FMargin(18.0f, 4.0f)).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(MakeFont(19, true))
					.Text_Lambda([this, BindingId]()
					{
						return CapturingKeyId == BindingId ? LOCTEXT("KeyWaiting", "키를 누르세요")
							: WPKeyBindings::KeyLabel(Pending.Keys.FindRef(BindingId));
					})
					.ColorAndOpacity_Lambda([this, BindingId]()
					{
						return FSlateColor(CapturingKeyId == BindingId ? SettingsLook::Red : SettingsLook::Ink);
					})
				]
			]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::RebuildWidget()
{
	SetIsFocusable(true);
	LoadedBodyFont = BodyFont.LoadSynchronous();
	DimBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f));
	PaperBrush = FSlateColorBrush(SettingsLook::Paper);
	ShadowBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.32f));
	RuleBrush = FSlateColorBrush(SettingsLook::Rule);
	RedBrush = FSlateColorBrush(SettingsLook::Red);
	InkBrush = FSlateColorBrush(SettingsLook::Ink);
	ClearBrush = FSlateNoResource();
	PlainButton = FButtonStyle().SetNormal(ClearBrush).SetHovered(ClearBrush).SetPressed(ClearBrush).SetDisabled(ClearBrush)
		.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
	StepButton = FButtonStyle().SetNormal(ClearBrush).SetHovered(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.18f)))
		.SetPressed(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.35f))).SetDisabled(ClearBrush)
		.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
	LoadPending();

	const auto OnOff = [](bool bOn) { return bOn ? LOCTEXT("On", "켬") : LOCTEXT("Off", "끔"); };
	const auto Percent = [](float Value) { return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt(Value * 100.0f)); };

	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	const auto AddRow = [&Rows](TSharedRef<SWidget> Row) { Rows->AddSlot().AutoHeight().Padding(0.0f, 7.0f)[Row]; };

	AddRow(MakeHeading(LOCTEXT("Screen", "화면")));
	AddRow(MakeSelectorRow(LOCTEXT("WindowMode", "화면 모드"),
		[this]() { const FText Names[] = {LOCTEXT("Fullscreen", "전체 화면"), LOCTEXT("Borderless", "테두리 없는 창"), LOCTEXT("Windowed", "창 모드")}; return Names[FMath::Clamp(Pending.WindowMode, 0, 2)]; },
		[this](int32 Direction) { Pending.WindowMode = (Pending.WindowMode + Direction + 3) % 3; }));
	AddRow(MakeSelectorRow(LOCTEXT("Resolution", "해상도"),
		[this]() { return Resolutions.IsValidIndex(Pending.ResolutionIndex) ? FText::FromString(FString::Printf(TEXT("%d x %d"), Resolutions[Pending.ResolutionIndex].X, Resolutions[Pending.ResolutionIndex].Y)) : LOCTEXT("Unknown", "-"); },
		[this](int32 Direction) { if (Resolutions.Num() > 0) { Pending.ResolutionIndex = (FMath::Max(Pending.ResolutionIndex, 0) + Direction + Resolutions.Num()) % Resolutions.Num(); } }));
	AddRow(MakeSelectorRow(LOCTEXT("Quality", "그래픽 품질"),
		[this]() { const FText Names[] = {LOCTEXT("Low", "낮음"), LOCTEXT("Medium", "중간"), LOCTEXT("High", "높음"), LOCTEXT("Epic", "최고")}; return Pending.Quality >= 0 && Pending.Quality <= 3 ? Names[Pending.Quality] : LOCTEXT("Custom", "사용자 지정"); },
		[this](int32 Direction) { Pending.Quality = Pending.Quality < 0 ? 2 : (Pending.Quality + Direction + 4) % 4; }));
	AddRow(MakeSelectorRow(LOCTEXT("FrameLimit", "최대 FPS"),
		[this]() { const int32 Rate = SettingsLook::FrameRates[Pending.FrameRateIndex]; return Rate > 0 ? FText::AsNumber(Rate) : LOCTEXT("Unlimited", "제한 없음"); },
		[this](int32 Direction) { const int32 Count = UE_ARRAY_COUNT(SettingsLook::FrameRates); Pending.FrameRateIndex = (Pending.FrameRateIndex + Direction + Count) % Count; }));
	AddRow(MakeSelectorRow(LOCTEXT("VSync", "수직 동기화"), [this, OnOff]() { return OnOff(Pending.bVSync); }, [this](int32) { Pending.bVSync = !Pending.bVSync; }));
	AddRow(MakeSliderRow(LOCTEXT("Brightness", "밝기"), 0.6f, 1.4f, &Pending.Brightness, [this, Percent]() { return Percent(Pending.Brightness); }));
	AddRow(MakeSliderRow(LOCTEXT("Fov", "시야각"), 70.0f, 110.0f, &Pending.FieldOfView, [this]() { return FText::AsNumber(FMath::RoundToInt(Pending.FieldOfView)); }));

	AddRow(MakeHeading(LOCTEXT("Sound", "소리")));
	AddRow(MakeSliderRow(LOCTEXT("Volume", "전체 음량"), 0.0f, 1.0f, &Pending.MasterVolume, [this, Percent]() { return Percent(Pending.MasterVolume); }));

	AddRow(MakeHeading(LOCTEXT("Controls", "조작")));
	AddRow(MakeSliderRow(LOCTEXT("Sensitivity", "마우스 감도"), 0.2f, 3.0f, &Pending.MouseSensitivity,
		[this]() { FNumberFormattingOptions Two; Two.SetMinimumFractionalDigits(1); Two.SetMaximumFractionalDigits(1); return FText::AsNumber(Pending.MouseSensitivity, &Two); }));
	AddRow(MakeSelectorRow(LOCTEXT("InvertY", "상하 반전"), [this, OnOff]() { return OnOff(Pending.bInvertY); }, [this](int32) { Pending.bInvertY = !Pending.bInvertY; }));
	AddRow(SNew(STextBlock)
		.Text(LOCTEXT("Keys", "키를 누른 뒤 새 키를 누르세요. 이미 쓰는 키면 서로 맞바꿉니다. 메뉴는 Esc (에디터에서는 P)."))
		.Font(MakeFont(17)).ColorAndOpacity(FSlateColor(SettingsLook::FadedInk)).AutoWrapText(true));
	for (const FWPKeyBinding& Binding : WPKeyBindings::All())
	{
		AddRow(MakeKeyRow(Binding.Id, Binding.Label));
	}

	AddRow(MakeHeading(LOCTEXT("Game", "게임")));
	AddRow(MakeTextRow(LOCTEXT("Name", "닉네임"), &Pending.PlayerName));

	TSharedRef<SWidget> Paper = SNew(SBorder)
		.BorderImage(&PaperBrush)
		.Padding(FMargin(44.0f, 34.0f, 44.0f, 30.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("Title", "설정")).Font(MakeFont(40, true)).ColorAndOpacity(FSlateColor(SettingsLook::Ink))
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SAssignNew(ScrollBox, SScrollBox) + SScrollBox::Slot()[Rows]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 20.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)
				[MakeTextButton(LOCTEXT("Apply", "적용"), &RedBrush, FLinearColor::White, [this]() { ApplyPending(); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)
				[MakeTextButton(LOCTEXT("Reset", "기본값"), &RuleBrush, SettingsLook::Ink, [this]() { ResetToDefaults(); })]
				+ SHorizontalBox::Slot().AutoWidth()
				[MakeTextButton(LOCTEXT("Close", "닫기"), &InkBrush, FLinearColor::White, [this]() { ClosePanel(); })]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).HAlign(HAlign_Right)
				[
					SNew(STextBlock).Text_Lambda([this]() { return StatusText; }).Font(MakeFont(17)).ColorAndOpacity(FSlateColor(SettingsLook::FadedInk))
				]
			]
		];

	PanelRoot = SNew(SBorder)
		.BorderImage(&DimBrush)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(920.0f)
			.HeightOverride(860.0f)
			.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(-0.8f))))
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			[
				SNew(SBorder).BorderImage(&ShadowBrush).Padding(FMargin(0.0f, 0.0f, 9.0f, 11.0f))[Paper]
			]
		];
	return PanelRoot.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
