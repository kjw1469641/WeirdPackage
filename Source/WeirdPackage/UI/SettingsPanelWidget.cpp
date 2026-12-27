// Copyright Epic Games, Inc. All Rights Reserved.

#include "SettingsPanelWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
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
	const int32 FrameRates[] = {30, 60, 120, 144, 165, 240, 0};
	constexpr int32 CategoryCount = 6;

	static FText CategoryName(int32 Index)
	{
		switch (Index)
		{
		case 0: return LOCTEXT("Screen", "화면");
		case 1: return LOCTEXT("Graphics", "그래픽");
		case 2: return LOCTEXT("Sound", "소리");
		case 3: return LOCTEXT("Mouse", "마우스");
		case 4: return LOCTEXT("KeysCategory", "키");
		default: return LOCTEXT("TextAndName", "글씨 · 이름");
		}
	}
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
	Pending.TextSize = FMath::Clamp(Settings->TextSize, 0, 2);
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
	const bool bTextSizeChanged = Settings->TextSize != Pending.TextSize;
	Settings->TextSize = Pending.TextSize;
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
	// The panel itself changes size too (next tick: this runs inside one of its own buttons).
	bRebuildPending |= bTextSizeChanged;
	UE_LOG(LogTemp, Display, TEXT("[Settings] applied: mode %d res %dx%d quality %d fps %d vsync %d bright %.2f fov %.0f vol %.2f sens %.2f invert %d text %d name '%s'"),
		Pending.WindowMode, Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y, Pending.Quality,
		SettingsLook::FrameRates[Pending.FrameRateIndex], Pending.bVSync, Pending.Brightness, Pending.FieldOfView,
		Pending.MasterVolume, Pending.MouseSensitivity, Pending.bInvertY, Pending.TextSize, *Settings->PlayerName);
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
	PanelBox.Reset();
	PageBox.Reset();
}

void USettingsPanelWidget::ShowCategory(int32 Index)
{
	Category = FMath::Clamp(Index, 0, SettingsLook::CategoryCount - 1);
	CapturingKeyId = NAME_None;
	StatusText = FText::GetEmpty();
	if (PageBox.IsValid())
	{
		PageBox->SetContent(BuildPage());
	}
}

void USettingsPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bRebuildPending && PanelBox.IsValid())
	{
		bRebuildPending = false;
		PanelBox->SetContent(BuildPanel());
	}
}

TSharedRef<SWidget> USettingsPanelWidget::MakeRow(const FText& Label, TSharedRef<SWidget> Control) const
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MinDesiredHeight(80.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.34f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(Label).Font(PaperStyle::ScaledFont(28)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
				]
				+ SHorizontalBox::Slot().FillWidth(0.66f).VAlign(VAlign_Center)[Control]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(2.0f)[SNew(SBorder).BorderImage(&RuleBrush)]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeSelectorRow(const FText& Label, TFunction<FText()> ValueText, TFunction<void(int32)> Step)
{
	const auto Arrow = [this, Step](const FText& Glyph, int32 Direction) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.ButtonStyle(&StepButton)
			.ContentPadding(FMargin(24.0f, 4.0f))
			.OnClicked_Lambda([this, Step, Direction]() { Step(Direction); StatusText = FText::GetEmpty(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Glyph).Font(PaperStyle::ScaledFont(32, true)).ColorAndOpacity(FSlateColor(PaperStyle::DeepRed))
			];
	};
	return MakeRow(Label, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(FText::FromString(TEXT("<")), -1)]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).HAlign(HAlign_Center)
		[
			SNew(STextBlock).Text_Lambda([ValueText]() { return ValueText(); }).Font(PaperStyle::ScaledFont(28, true)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(FText::FromString(TEXT(">")), 1)]);
}

TSharedRef<SWidget> USettingsPanelWidget::MakeSliderRow(const FText& Label, float Min, float Max, float* Value, TFunction<FText()> ValueText)
{
	return MakeRow(Label, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(24.0f, 0.0f, 12.0f, 0.0f)
		[
			SNew(SSlider)
			.Style(&PaperStyle::InkSlider())
			.MinValue(Min)
			.MaxValue(Max)
			.Value_Lambda([Value]() { return *Value; })
			.OnValueChanged_Lambda([this, Value](float NewValue) { *Value = NewValue; StatusText = FText::GetEmpty(); })
			.SliderBarColor(FSlateColor(PaperStyle::SoftInk))
			.SliderHandleColor(FSlateColor(FLinearColor::White))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(110.0f * PaperStyle::TextScale()).HAlign(HAlign_Right)
			[
				SNew(STextBlock).Text_Lambda([ValueText]() { return ValueText(); }).Font(PaperStyle::ScaledFont(28, true)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
			]
		]);
}

TSharedRef<SWidget> USettingsPanelWidget::MakeTextRow(const FText& Label, FString* Value)
{
	return MakeRow(Label, SNew(SBox).Padding(FMargin(24.0f, 0.0f, 0.0f, 0.0f))
		[
			SNew(SEditableTextBox)
			.Style(&NameBox)
			.Text_Lambda([Value]() { return FText::FromString(*Value); })
			.HintText(LOCTEXT("NameHint", "비우면 컴퓨터 이름"))
			.OnTextChanged_Lambda([this, Value](const FText& NewText) { *Value = NewText.ToString().Left(16); StatusText = FText::GetEmpty(); })
		]);
}

TSharedRef<SWidget> USettingsPanelWidget::MakeKeyRow(FName BindingId, const FText& Label)
{
	return SNew(SBox).MinDesiredHeight(52.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Label).Font(PaperStyle::ScaledFont(22)).ColorAndOpacity(FSlateColor(PaperStyle::Ink)).AutoWrapText(true)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MinDesiredWidth(150.0f)
				[
					SNew(SButton)
					.ButtonStyle(&PaperStyle::InkButton())
					.ContentPadding(FMargin(14.0f, 2.0f, 14.0f, 4.0f))
					.HAlign(HAlign_Center)
					.OnClicked_Lambda([this, BindingId]()
					{
						CapturingKeyId = BindingId;
						StatusText = LOCTEXT("KeyPress", "새 키를 누르세요. Esc는 취소.");
						SetKeyboardFocus();
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(PaperStyle::ScaledFont(22, true))
						.Text_Lambda([this, BindingId]()
						{
							return CapturingKeyId == BindingId ? LOCTEXT("KeyWaiting", "키를 누르세요")
								: WPKeyBindings::KeyLabel(Pending.Keys.FindRef(BindingId));
						})
						.ColorAndOpacity_Lambda([this, BindingId]()
						{
							return FSlateColor(CapturingKeyId == BindingId ? PaperStyle::DeepRed : PaperStyle::Ink);
						})
					]
				]
			]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeKeyPage()
{
	// Two columns, so every key shows without scrolling.
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	const TArray<FWPKeyBinding>& Bindings = WPKeyBindings::All();
	for (int32 Index = 0; Index < Bindings.Num(); ++Index)
	{
		(Index < (Bindings.Num() + 1) / 2 ? Left : Right)->AddSlot().AutoHeight().Padding(0.0f, 2.0f)[MakeKeyRow(Bindings[Index].Id, Bindings[Index].Label)];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 8.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("Keys", "칸을 누른 뒤 새 키를 누르세요. 이미 쓰는 키면 서로 맞바꿉니다. 메뉴는 Esc."))
			.Font(PaperStyle::ScaledFont(20)).ColorAndOpacity(FSlateColor(PaperStyle::SoftInk)).AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 28.0f, 0.0f)[Left]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(28.0f, 0.0f, 0.0f, 0.0f)[Right]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::MakeTextSizePage()
{
	const FText Names[] = {LOCTEXT("TextNormal", "보통"), LOCTEXT("TextBig", "크게"), LOCTEXT("TextHuge", "아주 크게")};
	TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		Choices->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Index == 0 ? 24.0f : 0.0f, 0.0f, 10.0f, 0.0f)
		[
			SNew(SButton)
			.ButtonStyle(&PaperStyle::InkButton())
			.ContentPadding(FMargin(0.0f))
			.OnClicked_Lambda([this, Index]() { Pending.TextSize = Index; StatusText = FText::GetEmpty(); return FReply::Handled(); })
			[
				SNew(SBorder)
				.BorderImage_Lambda([this, Index]() -> const FSlateBrush* { return Pending.TextSize == Index ? &RedBrush : &ClearBrush; })
				.Padding(FMargin(26.0f, 8.0f, 26.0f, 10.0f))
				[
					// Each choice is written in its own size.
					SNew(STextBlock).Text(Names[Index]).Font(PaperStyle::RawFont(FMath::RoundToInt32(24 * PaperStyle::TextSizeScales[Index]), true))
					.ColorAndOpacity_Lambda([this, Index]() { return FSlateColor(Pending.TextSize == Index ? FLinearColor::White : PaperStyle::Ink); })
				]
			]
		];
	}
	const auto SampleFont = [this](int32 Size, bool bBold)
	{
		return PaperStyle::RawFont(FMath::RoundToInt32(Size * PaperStyle::TextSizeScales[FMath::Clamp(Pending.TextSize, 0, 2)]), bBold);
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[MakeRow(LOCTEXT("TextSize", "글씨 크기"), Choices)]
		+ SVerticalBox::Slot().AutoHeight()[MakeTextRow(LOCTEXT("Name", "이름"), &Pending.PlayerName)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 26.0f, 0.0f, 8.0f)
		[
			SNew(STextBlock).Text(LOCTEXT("Sample", "글씨 미리 보기")).Font(PaperStyle::ScaledFont(22)).ColorAndOpacity(FSlateColor(PaperStyle::SoftInk))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder).BorderImage(&SampleBrush).Padding(FMargin(28.0f, 16.0f, 28.0f, 20.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(LOCTEXT("SampleBig", "노하린 귀하 · 10번지 208호")).Font_Lambda([SampleFont]() { return SampleFont(30, true); })
					.ColorAndOpacity(FSlateColor(PaperStyle::Ink)).AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Text(LOCTEXT("SampleSmall", "상자를 든 채로 아래를 보면 주소가 보입니다.")).Font_Lambda([SampleFont]() { return SampleFont(24, false); })
					.ColorAndOpacity(FSlateColor(PaperStyle::SoftInk)).AutoWrapText(true)
				]
			]
		];
}

TSharedRef<SWidget> USettingsPanelWidget::BuildPage()
{
	const auto OnOff = [](bool bOn) { return bOn ? LOCTEXT("On", "켬") : LOCTEXT("Off", "끔"); };
	const auto Percent = [](float Value) { return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt(Value * 100.0f)); };

	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	const auto AddRow = [&Rows](TSharedRef<SWidget> Row) { Rows->AddSlot().AutoHeight()[Row]; };
	AddRow(SNew(STextBlock).Text(SettingsLook::CategoryName(Category)).Font(PaperStyle::ScaledFont(38, true)).ColorAndOpacity(FSlateColor(PaperStyle::DeepRed)));

	switch (Category)
	{
	case 0:
		AddRow(MakeSelectorRow(LOCTEXT("WindowMode", "화면 모드"),
			[this]() { const FText Names[] = {LOCTEXT("Fullscreen", "전체 화면"), LOCTEXT("Borderless", "테두리 없는 창"), LOCTEXT("Windowed", "창 모드")}; return Names[FMath::Clamp(Pending.WindowMode, 0, 2)]; },
			[this](int32 Direction) { Pending.WindowMode = (Pending.WindowMode + Direction + 3) % 3; }));
		AddRow(MakeSelectorRow(LOCTEXT("Resolution", "해상도"),
			[this]() { return Resolutions.IsValidIndex(Pending.ResolutionIndex) ? FText::FromString(FString::Printf(TEXT("%d x %d"), Resolutions[Pending.ResolutionIndex].X, Resolutions[Pending.ResolutionIndex].Y)) : LOCTEXT("Unknown", "-"); },
			[this](int32 Direction) { if (Resolutions.Num() > 0) { Pending.ResolutionIndex = (FMath::Max(Pending.ResolutionIndex, 0) + Direction + Resolutions.Num()) % Resolutions.Num(); } }));
		AddRow(MakeSelectorRow(LOCTEXT("FrameLimit", "최대 FPS"),
			[this]() { const int32 Rate = SettingsLook::FrameRates[Pending.FrameRateIndex]; return Rate > 0 ? FText::AsNumber(Rate) : LOCTEXT("Unlimited", "제한 없음"); },
			[this](int32 Direction) { const int32 Count = UE_ARRAY_COUNT(SettingsLook::FrameRates); Pending.FrameRateIndex = (Pending.FrameRateIndex + Direction + Count) % Count; }));
		AddRow(MakeSelectorRow(LOCTEXT("VSync", "수직 동기화"), [this, OnOff]() { return OnOff(Pending.bVSync); }, [this](int32) { Pending.bVSync = !Pending.bVSync; }));
		break;
	case 1:
		AddRow(MakeSelectorRow(LOCTEXT("Quality", "그래픽 품질"),
			[this]() { const FText Names[] = {LOCTEXT("Low", "낮음"), LOCTEXT("Medium", "중간"), LOCTEXT("High", "높음"), LOCTEXT("Epic", "최고")}; return Pending.Quality >= 0 && Pending.Quality <= 3 ? Names[Pending.Quality] : LOCTEXT("Custom", "사용자 지정"); },
			[this](int32 Direction) { Pending.Quality = Pending.Quality < 0 ? 2 : (Pending.Quality + Direction + 4) % 4; }));
		AddRow(MakeSliderRow(LOCTEXT("Brightness", "밝기"), 0.6f, 1.4f, &Pending.Brightness, [this, Percent]() { return Percent(Pending.Brightness); }));
		AddRow(MakeSliderRow(LOCTEXT("Fov", "시야각"), 70.0f, 110.0f, &Pending.FieldOfView, [this]() { return FText::AsNumber(FMath::RoundToInt(Pending.FieldOfView)); }));
		break;
	case 2:
		AddRow(MakeSliderRow(LOCTEXT("Volume", "전체 음량"), 0.0f, 1.0f, &Pending.MasterVolume, [this, Percent]() { return Percent(Pending.MasterVolume); }));
		break;
	case 3:
		AddRow(MakeSliderRow(LOCTEXT("Sensitivity", "마우스 감도"), 0.2f, 3.0f, &Pending.MouseSensitivity,
			[this]() { FNumberFormattingOptions One; One.SetMinimumFractionalDigits(1); One.SetMaximumFractionalDigits(1); return FText::AsNumber(Pending.MouseSensitivity, &One); }));
		AddRow(MakeSelectorRow(LOCTEXT("InvertY", "상하 반전"), [this, OnOff]() { return OnOff(Pending.bInvertY); }, [this](int32) { Pending.bInvertY = !Pending.bInvertY; }));
		break;
	case 4:
		AddRow(MakeKeyPage());
		break;
	default:
		AddRow(MakeTextSizePage());
		break;
	}
	// Scrolls only when the big text size does not fit.
	return SNew(SScrollBox) + SScrollBox::Slot()[Rows];
}

TSharedRef<SWidget> USettingsPanelWidget::BuildPanel()
{
	NameBox = PaperStyle::InkTextBox(26);
	TSharedRef<SVerticalBox> CategoryRows = SNew(SVerticalBox);
	for (int32 Index = 0; Index < SettingsLook::CategoryCount; ++Index)
	{
		CategoryRows->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
		[
			PaperStyle::SlateMenuRow(SettingsLook::CategoryName(Index), 32, [this, Index](bool) { return Category == Index; }, [this, Index]() { ShowCategory(Index); })
		];
	}
	SAssignNew(PageBox, SBox)[BuildPage()];
	TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 16.0f, 0.0f)
		[PaperStyle::SlateFaceButton(LOCTEXT("Apply", "적용"), 0, [this]() { ApplyPending(); })]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 16.0f, 0.0f)
		[PaperStyle::SlateFaceButton(LOCTEXT("Reset", "기본값"), 1, [this]() { ResetToDefaults(); })]
		+ SHorizontalBox::Slot().AutoWidth()
		[PaperStyle::SlateFaceButton(LOCTEXT("Close", "닫기"), 2, [this]() { ClosePanel(); })]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(26.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Text_Lambda([this]() { return StatusText; }).Font(PaperStyle::ScaledFont(22)).ColorAndOpacity(FSlateColor(PaperStyle::Cream)).AutoWrapText(true)
		];
	return PaperStyle::SlateScreen(LOCTEXT("Title", "설정"), LOCTEXT("Sub", "적용을 눌러야 저장됩니다"), CategoryRows, PageBox.ToSharedRef(), Footer, 630.0f);
}

TSharedRef<SWidget> USettingsPanelWidget::RebuildWidget()
{
	SetIsFocusable(true);
	RuleBrush = FSlateColorBrush(PaperStyle::SheetRule);
	RedBrush = FSlateRoundedBoxBrush(PaperStyle::DeepRed, 4.0f);
	ClearBrush = FSlateColorBrush(FLinearColor::Transparent);
	SampleBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.0f, PaperStyle::Dash, 2.5f);
	StepButton = FButtonStyle(PaperStyle::BareButton()).SetHovered(FSlateRoundedBoxBrush(PaperStyle::DeepRed.CopyWithNewOpacity(0.16f), 4.0f))
		.SetPressed(FSlateRoundedBoxBrush(PaperStyle::DeepRed.CopyWithNewOpacity(0.32f), 4.0f));
	LoadPending();
	return SAssignNew(PanelBox, SBox)[BuildPanel()];
}

#undef LOCTEXT_NAMESPACE
