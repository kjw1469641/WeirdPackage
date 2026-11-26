// Copyright Epic Games, Inc. All Rights Reserved.

#include "PauseMenuWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "PauseMenu"

namespace PauseLook
{
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	const FLinearColor Rule = FLinearColor::FromSRGBColor(FColor(216, 204, 176));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
}

FSlateFontInfo UPauseMenuWidget::MakeFont(UFont* FontObject, int32 Size, bool bBold) const
{
	if (FontObject)
	{
		return FSlateFontInfo(FontObject, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

void UPauseMenuWidget::LeaveToMainMenu()
{
	UE_LOG(LogTemp, Display, TEXT("[PauseMenu] leave to %s"), *MainMenuMap);
	UGameplayStatics::OpenLevel(this, FName(*MainMenuMap));
}

void UPauseMenuWidget::QuitGame()
{
	UE_LOG(LogTemp, Display, TEXT("[PauseMenu] quit"));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UPauseMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	PanelRoot.Reset();
}

TSharedRef<SWidget> UPauseMenuWidget::MakeRow(const FText& Label, const FText& Note, TFunction<void()> OnClick)
{
	// The hovered row gets a faint red wash (button style), like the main menu's red rows.
	TSharedRef<SWidget> Row = SNew(SButton)
		.ButtonStyle(&RowButton)
		.ContentPadding(FMargin(6.0f, 12.0f))
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(Label).Font(MakeFont(LoadedBodyFont, 30, true)).ColorAndOpacity(FSlateColor(PauseLook::Ink))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(Note).Font(MakeFont(LoadedBodyFont, 16, false)).ColorAndOpacity(FSlateColor(PauseLook::FadedInk))
				.Visibility(Note.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			]
		];
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Row]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(2.0f)[SNew(SBorder).BorderImage(&RuleBrush)]];
}

TSharedRef<SWidget> UPauseMenuWidget::RebuildWidget()
{
	LoadedBodyFont = BodyFont.LoadSynchronous();
	LoadedPenFont = PenFont.LoadSynchronous();
	DimBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.4f));
	PaperBrush = FSlateColorBrush(PauseLook::Paper);
	ShadowBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.32f));
	RuleBrush = FSlateColorBrush(PauseLook::Rule);
	RowButton = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.14f)))
		.SetPressed(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.28f)))
		.SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));

	const bool bHost = GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer;
	TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Title", "잠깐 멈춤")).Font(MakeFont(LoadedPenFont, 64, false)).ColorAndOpacity(FSlateColor(PauseLook::Red))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			SNew(STextBlock).Text(LOCTEXT("Note", "같이 하는 중이라 게임은 계속 흘러갑니다.")).Font(MakeFont(LoadedBodyFont, 17, false))
			.ColorAndOpacity(FSlateColor(PauseLook::FadedInk))
		];
	Lines->AddSlot().AutoHeight()[MakeRow(LOCTEXT("Resume", "계속하기"), FText::GetEmpty(), [this]() { if (OnResume) { OnResume(); } })];
	Lines->AddSlot().AutoHeight()[MakeRow(LOCTEXT("Settings", "설정"), FText::GetEmpty(), [this]() { if (OnOpenSettings) { OnOpenSettings(); } })];
	Lines->AddSlot().AutoHeight()[MakeRow(LOCTEXT("Leave", "메뉴로 나가기"),
		bHost ? LOCTEXT("LeaveHost", "방장이 나가면 방이 닫히고 모두 메뉴로 돌아갑니다.") : FText::GetEmpty(),
		[this]() { LeaveToMainMenu(); })];
	Lines->AddSlot().AutoHeight()[MakeRow(LOCTEXT("Quit", "게임 종료"), FText::GetEmpty(), [this]() { QuitGame(); })];

	PanelRoot = SNew(SBorder)
		.BorderImage(&DimBrush)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(560.0f)
			.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(-1.5f))))
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			[
				SNew(SBorder).BorderImage(&ShadowBrush).Padding(FMargin(0.0f, 0.0f, 9.0f, 11.0f))
				[
					SNew(SBorder).BorderImage(&PaperBrush).Padding(FMargin(44.0f, 30.0f, 44.0f, 36.0f))[Lines]
				]
			]
		];
	return PanelRoot.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
