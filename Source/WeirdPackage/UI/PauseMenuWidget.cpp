// Copyright Epic Games, Inc. All Rights Reserved.

#include "PauseMenuWidget.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "PauseMenu"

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

TSharedRef<SWidget> UPauseMenuWidget::RebuildWidget()
{
	const bool bHost = GetWorld() && GetWorld()->GetNetMode() == NM_ListenServer;
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	const auto AddRow = [this, &Rows](int32 Index, const FText& Label, const FText& Note, TFunction<void()> OnClick)
	{
		Rows->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			// The strip follows the mouse and stays on the last row.
			PaperStyle::SlateMenuRow(Label, 38, [this, Index](bool bHovered)
			{
				if (bHovered)
				{
					MarkedRow = Index;
				}
				return MarkedRow == Index;
			}, OnClick, Note)
		];
	};
	AddRow(0, LOCTEXT("Resume", "계속하기"), FText::GetEmpty(), [this]() { if (OnResume) { OnResume(); } });
	AddRow(1, LOCTEXT("Settings", "설정"), FText::GetEmpty(), [this]() { if (OnOpenSettings) { OnOpenSettings(); } });
	AddRow(2, LOCTEXT("Leave", "메뉴로 나가기"),
		bHost ? LOCTEXT("LeaveHost", "방장이 나가면 방이 닫히고 모두 메뉴로 돌아갑니다.") : FText::GetEmpty(),
		[this]() { LeaveToMainMenu(); });
	AddRow(3, LOCTEXT("Quit", "게임 종료"), FText::GetEmpty(), [this]() { QuitGame(); });

	return SNew(SBorder).BorderImage(PaperStyle::FadeBrush()).Padding(FMargin(130.0f, 144.0f, 0.0f, 0.0f)).HAlign(HAlign_Left).VAlign(VAlign_Top)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LOCTEXT("Title", "잠깐 멈춤")).Font(PaperStyle::RawFont(104, true)).ColorAndOpacity(FSlateColor(PaperStyle::Cream))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f, 0.0f, 62.0f)
			[
				SNew(STextBlock).Text(LOCTEXT("Note", "같이 하는 중이라 게임은 계속 흘러갑니다."))
				.Font_Lambda([]() { return PaperStyle::ScaledFont(25); }).ColorAndOpacity(FSlateColor(PaperStyle::Cream.CopyWithNewOpacity(0.82f)))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(460.0f)[Rows]
			]
		];
}

#undef LOCTEXT_NAMESPACE
