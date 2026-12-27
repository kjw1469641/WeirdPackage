// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SocketSubsystem.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
#include "WeirdPackage/UI/SettingsPanelWidget.h"

#define LOCTEXT_NAMESPACE "MainMenu"

TSharedRef<SWidget> UMainMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// Back from a failed join: say why on the join slip.
	if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		const FText Error = GameInstance->ConsumeConnectionError();
		if (!Error.IsEmpty())
		{
			ShowJoinPanel();
			JoinStatus->SetText(Error);
			JoinStatus->SetColorAndOpacity(FSlateColor(PaperStyle::DeepRed));
		}
	}
}

UWidget* UMainMenuWidget::BuildRows()
{
	using namespace PaperStyle;
	RowButtons.Reset();
	RowTexts.Reset();
	RowStrips.Reset();
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	const FText Labels[] = {LOCTEXT("Host", "방 만들기"), LOCTEXT("Join", "참가하기"), LOCTEXT("Settings", "설정"), LOCTEXT("Quit", "나가기")};
	for (const FText& Label : Labels)
	{
		TObjectPtr<UTextBlock> RowText;
		TObjectPtr<UWidget> Strip;
		UButton* Button = MenuRow(WidgetTree, Label, 38, RowText, Strip);
		RowButtons.Add(Button);
		RowTexts.Add(RowText);
		RowStrips.Add(Strip);
		if (UVerticalBoxSlot* RowSlot = Rows->AddChildToVerticalBox(Button))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
		}
	}
	RowButtons[0]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleHostClicked);
	RowButtons[1]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleJoinClicked);
	RowButtons[2]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
	RowButtons[3]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(440.0f);
	Width->SetContent(Rows);
	return Width;
}

UWidget* UMainMenuWidget::BuildJoinSlip()
{
	using namespace PaperStyle;
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* TitleSlot = Lines->AddChildToVerticalBox(ScaledText(WidgetTree, LOCTEXT("JoinTitle", "방장 주소"), 32, DeepRed, true)))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	}
	AddressBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	AddressBox->SetWidgetStyle(InkTextBox(28));
	AddressBox->SetHintText(LOCTEXT("AddressHint", "예: 192.168.0.10"));
	AddressBox->OnTextCommitted.AddDynamic(this, &UMainMenuWidget::HandleAddressCommitted);
	Lines->AddChildToVerticalBox(AddressBox);
	JoinStatus = ScaledText(WidgetTree, LOCTEXT("JoinHint", "방장에게 IP를 받으세요 (포트를 안 쓰면 7777)"), 21, SoftInk);
	JoinStatus->SetAutoWrapText(true);
	if (UVerticalBoxSlot* HintSlot = Lines->AddChildToVerticalBox(JoinStatus))
	{
		HintSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
	}
	UBorder* ConnectFace = Flat(WidgetTree, DeepRed, FMargin(36.0f, 8.0f, 36.0f, 11.0f));
	ConnectFace->SetContent(ScaledText(WidgetTree, LOCTEXT("Connect", "참가"), 28, FLinearColor::White, true));
	UButton* Connect = PlainButton(WidgetTree, ConnectFace);
	Connect->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleConnectClicked);
	if (UVerticalBoxSlot* ConnectSlot = Lines->AddChildToVerticalBox(Connect))
	{
		ConnectSlot->SetPadding(FMargin(0.0f, 20.0f, 0.0f, 0.0f));
		ConnectSlot->SetHorizontalAlignment(HAlign_Left);
	}
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(600.0f);
	Width->SetContent(Lines);
	UWidget* Slip = Sheet(WidgetTree, Width, FMargin(42.0f, 28.0f, 42.0f, 36.0f));
	Slip->SetRenderTransformAngle(0.8f);
	Slip->SetVisibility(ESlateVisibility::Collapsed);
	return Slip;
}

void UMainMenuWidget::BuildTree()
{
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
	}
	Root->ClearChildren();
	using namespace PaperStyle;
	BuiltTextScale = TextScale();
	const auto Place = [Root](UWidget* Widget, float X, float Y, float Bottom)
	{
		// Bottom > 0: measured from the bottom edge instead of Y from the top.
		if (UCanvasPanelSlot* WidgetSlot = Root->AddChildToCanvas(Widget))
		{
			WidgetSlot->SetAutoSize(true);
			WidgetSlot->SetAnchors(FAnchors(0.0f, Bottom > 0.0f ? 1.0f : 0.0f));
			WidgetSlot->SetAlignment(FVector2D(0.0, Bottom > 0.0f ? 1.0 : 0.0));
			WidgetSlot->SetPosition(FVector2D(X, Bottom > 0.0f ? -Bottom : Y));
		}
	};

	// One smooth picture darkens the left side (it used to be eight overlapping bands, which showed as stripes).
	UBorder* Fade = BrushBox(WidgetTree, FadeBrush());
	Fade->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* FadeSlot = Root->AddChildToCanvas(Fade))
	{
		FadeSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		FadeSlot->SetOffsets(FMargin(0.0f));
	}
	UTextBlock* Title = ScaledText(WidgetTree, LOCTEXT("Title", "이상한 택배"), 20, Cream, true);
	Title->SetFont(RawFont(120, true));
	Place(Title, 126.0f, 130.0f, 0.0f);
	Place(ScaledText(WidgetTree, LOCTEXT("Sub", "꿈결물류 새벽 배송"), 25, Cream.CopyWithNewOpacity(0.82f)), 136.0f, 312.0f, 0.0f);
	Place(BuildRows(), 130.0f, 430.0f, 0.0f);
	Place(ScaledText(WidgetTree, GetLocalAddressText(), 24, Cream.CopyWithNewOpacity(0.88f)), 136.0f, 0.0f, 60.0f);
	JoinSlip = BuildJoinSlip();
	Place(JoinSlip, 640.0f, 440.0f, 0.0f);
}

void UMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!FMath::IsNearlyEqual(BuiltTextScale, PaperStyle::TextScale()))
	{
		// 글씨 크기 was changed in the settings.
		BuildTree();
	}
	// The strip follows the mouse and stays on the last row; an open join slip keeps its own row.
	for (int32 Index = 0; Index < RowButtons.Num(); ++Index)
	{
		if (RowButtons[Index]->IsHovered())
		{
			LastHoveredRow = Index;
		}
	}
	const int32 Marked = SelectedRow != INDEX_NONE ? SelectedRow : LastHoveredRow;
	for (int32 Index = 0; Index < RowButtons.Num(); ++Index)
	{
		PaperStyle::MarkRow(RowButtons[Index], RowTexts[Index], RowStrips[Index], Index == Marked, RowButtons[Index]->IsHovered());
	}
}

FText UMainMenuWidget::GetLocalAddressText() const
{
	if (ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
	{
		bool bCanBindAll = false;
		const TSharedRef<FInternetAddr> Address = Sockets->GetLocalHostAddr(*GLog, bCanBindAll);
		if (Address->IsValid())
		{
			return FText::Format(LOCTEXT("LocalIp", "방을 만들면 친구가 넣을 주소(같은 공유기)  {0}"), FText::FromString(Address->ToString(false)));
		}
	}
	return FText::GetEmpty();
}

void UMainMenuWidget::ShowSlip(UWidget* SlipToShow)
{
	JoinSlip->SetVisibility(SlipToShow == JoinSlip ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

/** "?Name=..." from the settings (empty when no name is set: the engine then uses the computer name). */
static FString NameOption()
{
	const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get();
	const FString Name = Settings ? Settings->GetUrlSafePlayerName() : FString();
	return Name.IsEmpty() ? FString() : FString::Printf(TEXT("?Name=%s"), *Name);
}

void UMainMenuWidget::HostGame()
{
	// A new game every time (진우 2026-12-24): leaving to the menu used to keep the round, the money and the rating,
	// which also let the host walk out of a game over.
	if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		GameInstance->StartNewRun();
	}
	const FString Options = TEXT("listen") + NameOption();
	UE_LOG(LogTemp, Display, TEXT("[MainMenu] host %s?%s"), *HostMap, *Options);
	UGameplayStatics::OpenLevel(this, FName(*HostMap), true, Options);
}

void UMainMenuWidget::OpenSettings()
{
	if (SettingsPanel)
	{
		return;
	}
	SelectedRow = 2;
	ShowSlip(nullptr);
	SettingsPanel = CreateWidget<USettingsPanelWidget>(GetOwningPlayer(), USettingsPanelWidget::StaticClass());
	if (SettingsPanel)
	{
		// The settings have their own title in the same place, so the menu steps back while they are open.
		SetVisibility(ESlateVisibility::Hidden);
		SettingsPanel->OnClosed = [this]()
		{
			SettingsPanel = nullptr;
			SelectedRow = INDEX_NONE;
			SetVisibility(ESlateVisibility::Visible);
		};
		SettingsPanel->AddToViewport(10);
	}
}

void UMainMenuWidget::ShowJoinPanel()
{
	SelectedRow = 1;
	ShowSlip(JoinSlip);
	if (AddressBox)
	{
		AddressBox->SetKeyboardFocus();
	}
}

void UMainMenuWidget::JoinGame(const FString& Address)
{
	const FString Trimmed = Address.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		JoinStatus->SetText(LOCTEXT("NoAddress", "주소를 넣어 주세요."));
		JoinStatus->SetColorAndOpacity(FSlateColor(PaperStyle::DeepRed));
		return;
	}
	JoinStatus->SetText(FText::Format(LOCTEXT("Joining", "{0}에 접속하는 중..."), FText::FromString(Trimmed)));
	JoinStatus->SetColorAndOpacity(FSlateColor(PaperStyle::SoftInk));
	UE_LOG(LogTemp, Display, TEXT("[MainMenu] join %s"), *Trimmed);
	if (UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>())
	{
		GameInstance->ClearConnectionError();
	}
	if (APlayerController* Controller = GetOwningPlayer())
	{
		Controller->ClientTravel(Trimmed + NameOption(), TRAVEL_Absolute);
	}
}

FText UMainMenuWidget::GetJoinStatusText() const
{
	return JoinStatus && JoinSlip && JoinSlip->IsVisible() ? JoinStatus->GetText() : FText::GetEmpty();
}

void UMainMenuWidget::HandleHostClicked()
{
	SelectedRow = 0;
	HostGame();
}

void UMainMenuWidget::HandleJoinClicked()
{
	ShowJoinPanel();
}

void UMainMenuWidget::HandleSettingsClicked()
{
	OpenSettings();
}

void UMainMenuWidget::QuitGame()
{
	UE_LOG(LogTemp, Display, TEXT("[MainMenu] quit"));
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UMainMenuWidget::HandleQuitClicked()
{
	QuitGame();
}

void UMainMenuWidget::HandleConnectClicked()
{
	JoinGame(AddressBox ? AddressBox->GetText().ToString() : FString());
}

void UMainMenuWidget::HandleAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter)
	{
		JoinGame(Text.ToString());
	}
}

#undef LOCTEXT_NAMESPACE
