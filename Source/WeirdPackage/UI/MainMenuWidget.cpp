// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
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
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SocketSubsystem.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "WeirdPackage/UI/SettingsPanelWidget.h"

#define LOCTEXT_NAMESPACE "MainMenu"

namespace MenuLook
{
	// Colours of the A mock-up (Saved/CarryShots/menu_look/A_클립보드지시서.png). Sizes in 1080p UI units.
	const FLinearColor Board = FLinearColor::FromSRGBColor(FColor(138, 106, 69));
	const FLinearColor Metal = FLinearColor::FromSRGBColor(FColor(176, 182, 187));
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	const FLinearColor Rule = FLinearColor::FromSRGBColor(FColor(216, 204, 176));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
	const FLinearColor Shadow = FLinearColor(0.0f, 0.0f, 0.0f, 0.32f);
}

static UBorder* MakeRounded(UWidgetTree* Tree, const FLinearColor& Fill, float Radius, const FLinearColor& Outline = FLinearColor(0, 0, 0, 0), float OutlineWidth = 0.0f)
{
	UBorder* Box = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), OutlineWidth);
	Box->SetBrush(Brush);
	return Box;
}

static UBorder* MakeFlat(UWidgetTree* Tree, const FLinearColor& Fill, const FMargin& Inner)
{
	UBorder* Box = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrushColor(Fill);
	Box->SetPadding(Inner);
	return Box;
}

static UWidget* WithShadow(UWidgetTree* Tree, UWidget* Content, float Offset)
{
	UBorder* ShadowBox = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ShadowBox->SetBrushColor(MenuLook::Shadow);
	ShadowBox->SetPadding(FMargin(0.0f, 0.0f, Offset, Offset * 1.2f));
	ShadowBox->SetContent(Content);
	return ShadowBox;
}

static UWidget* MakeHLine(UWidgetTree* Tree, const FLinearColor& Color, float Thickness)
{
	USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetHeightOverride(Thickness);
	Size->SetContent(MakeFlat(Tree, Color, FMargin(0.0f)));
	return Size;
}

static UWidget* MakeDashes(UWidgetTree* Tree, const FLinearColor& Color, int32 Count)
{
	UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		USizeBox* Size = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Size->SetWidthOverride(10.0f);
		Size->SetHeightOverride(3.0f);
		Size->SetContent(MakeFlat(Tree, Color, FMargin(0.0f)));
		if (UHorizontalBoxSlot* DashSlot = Row->AddChildToHorizontalBox(Size))
		{
			DashSlot->SetPadding(FMargin(0.0f, 0.0f, 7.0f, 0.0f));
		}
	}
	return Row;
}

TSharedRef<SWidget> UMainMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		LoadedBodyFont = BodyFont.LoadSynchronous();
		LoadedPenFont = PenFont.LoadSynchronous();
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
			JoinStatus->SetColorAndOpacity(FSlateColor(MenuLook::Red));
		}
	}
}

UTextBlock* UMainMenuWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bPen)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = Block->GetFont();
	if (bPen && LoadedPenFont)
	{
		Font = FSlateFontInfo(LoadedPenFont, Size, TEXT("Regular"));
	}
	else if (LoadedBodyFont)
	{
		Font = FSlateFontInfo(LoadedBodyFont, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}
	else
	{
		Font.Size = Size;
	}
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetText(Text);
	return Block;
}

UButton* UMainMenuWidget::MakePlainButton(UWidget* Content)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	FSlateBrush NoDraw;
	NoDraw.DrawAs = ESlateBrushDrawType::NoDrawType;
	Style.SetNormal(NoDraw);
	Style.SetHovered(NoDraw);
	Style.SetPressed(NoDraw);
	Style.SetDisabled(NoDraw);
	Style.SetNormalPadding(FMargin(0.0f));
	Style.SetPressedPadding(FMargin(0.0f));
	Button->SetStyle(Style);
	// Fill the button so row labels sit on the left like a list, not centred.
	if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Button->SetContent(Content)))
	{
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);
		ContentSlot->SetPadding(FMargin(0.0f));
	}
	return Button;
}

UButton* UMainMenuWidget::MakeRow(const FText& Label)
{
	using namespace MenuLook;
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* LabelText = MakeText(Label, 31, Ink, true);
	if (UHorizontalBoxSlot* LabelSlot = Line->AddChildToHorizontalBox(LabelText))
	{
		LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
	UTextBlock* Check = MakeText(LOCTEXT("Check", "V"), 64, Red, false, true);
	Check->SetRenderOpacity(0.0f);
	if (UHorizontalBoxSlot* CheckSlot = Line->AddChildToHorizontalBox(Check))
	{
		CheckSlot->SetVerticalAlignment(VAlign_Center);
		CheckSlot->SetPadding(FMargin(0.0f, -20.0f, 12.0f, -20.0f));
	}
	UBorder* RowPad = MakeFlat(WidgetTree, FLinearColor(0, 0, 0, 0), FMargin(4.0f, 14.0f, 0.0f, 14.0f));
	RowPad->SetContent(Line);
	UButton* Button = MakePlainButton(RowPad);
	RowButtons.Add(Button);
	RowTexts.Add(LabelText);
	RowChecks.Add(Check);
	return Button;
}

UWidget* UMainMenuWidget::BuildClipboard()
{
	using namespace MenuLook;
	UVerticalBox* SheetLines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	SheetLines->AddChildToVerticalBox(MakeText(LOCTEXT("Title", "이상한 택배"), 66, Ink, true));
	UTextBlock* Sub = MakeText(LOCTEXT("Sub", "새벽 배송 지시서 · No. 0001"), 17, FadedInk);
	if (UVerticalBoxSlot* SubSlot = SheetLines->AddChildToVerticalBox(Sub))
	{
		SubSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 12.0f));
	}
	if (UVerticalBoxSlot* DashSlot = SheetLines->AddChildToVerticalBox(MakeDashes(WidgetTree, FLinearColor::FromSRGBColor(FColor(138, 127, 108)), 27)))
	{
		DashSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
	}

	const FText Labels[] = {LOCTEXT("Host", "방 만들기"), LOCTEXT("Join", "참가하기"), LOCTEXT("Settings", "설정"), LOCTEXT("Quit", "나가기")};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		SheetLines->AddChildToVerticalBox(MakeRow(Labels[Index]));
		SheetLines->AddChildToVerticalBox(MakeHLine(WidgetTree, Rule, 2.0f));
	}
	RowButtons[0]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleHostClicked);
	RowButtons[1]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleJoinClicked);
	RowButtons[2]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
	RowButtons[3]->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);

	UTextBlock* LocalIp = MakeText(GetLocalAddressText(), 16, FadedInk);
	LocalIp->SetAutoWrapText(true);
	if (UVerticalBoxSlot* IpSlot = SheetLines->AddChildToVerticalBox(LocalIp))
	{
		IpSlot->SetPadding(FMargin(0.0f, 18.0f, 150.0f, 0.0f));
	}

	UBorder* Sheet = MakeFlat(WidgetTree, Paper, FMargin(40.0f, 40.0f, 40.0f, 30.0f));
	Sheet->SetContent(SheetLines);

	// Stamp in the sheet's bottom right corner.
	UOverlay* SheetOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UOverlaySlot* SheetSlot = SheetOverlay->AddChildToOverlay(Sheet))
	{
		SheetSlot->SetHorizontalAlignment(HAlign_Fill);
		SheetSlot->SetVerticalAlignment(VAlign_Fill);
	}
	USizeBox* StampSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	StampSize->SetWidthOverride(170.0f);
	StampSize->SetHeightOverride(170.0f);
	UBorder* Stamp = MakeRounded(WidgetTree, FLinearColor(0, 0, 0, 0), 85.0f, Red, 5.0f);
	Stamp->SetHorizontalAlignment(HAlign_Center);
	Stamp->SetVerticalAlignment(VAlign_Center);
	UTextBlock* StampText = MakeText(LOCTEXT("Stamp", "오늘도\n무사히"), 44, Red, false, true);
	StampText->SetJustification(ETextJustify::Center);
	StampText->SetLineHeightPercentage(0.85f);
	Stamp->SetContent(StampText);
	StampSize->SetContent(Stamp);
	StampSize->SetRenderTransformAngle(-12.0f);
	StampSize->SetRenderOpacity(0.85f);
	if (UOverlaySlot* StampSlot = SheetOverlay->AddChildToOverlay(StampSize))
	{
		StampSlot->SetHorizontalAlignment(HAlign_Right);
		StampSlot->SetVerticalAlignment(VAlign_Bottom);
		StampSlot->SetPadding(FMargin(0.0f, 0.0f, 30.0f, 36.0f));
	}

	// Board round the sheet, metal clip over its top edge.
	UBorder* BoardBox = MakeRounded(WidgetTree, Board, 21.0f);
	BoardBox->SetPadding(FMargin(33.0f, 60.0f, 33.0f, 33.0f));
	BoardBox->SetContent(SheetOverlay);
	USizeBox* BoardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BoardSize->SetWidthOverride(630.0f);
	BoardSize->SetHeightOverride(930.0f);
	BoardSize->SetContent(BoardBox);

	UOverlay* Clipboard = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Clipboard->AddChildToOverlay(WithShadow(WidgetTree, BoardSize, 12.0f));
	USizeBox* ClipSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ClipSize->SetWidthOverride(240.0f);
	ClipSize->SetHeightOverride(66.0f);
	ClipSize->SetContent(MakeRounded(WidgetTree, Metal, 12.0f));
	ClipSize->SetRenderTranslation(FVector2D(0.0f, -22.0f));
	if (UOverlaySlot* ClipSlot = Clipboard->AddChildToOverlay(ClipSize))
	{
		ClipSlot->SetHorizontalAlignment(HAlign_Center);
		ClipSlot->SetVerticalAlignment(VAlign_Top);
	}
	Clipboard->SetRenderTransformAngle(-2.0f);
	return Clipboard;
}

UWidget* UMainMenuWidget::BuildJoinSlip()
{
	using namespace MenuLook;
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UVerticalBoxSlot* TitleSlot = Lines->AddChildToVerticalBox(MakeText(LOCTEXT("JoinTitle", "참가하기 — 방장 주소"), 26, Ink, true)))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
	}
	AddressBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	AddressBox->SetHintText(LOCTEXT("AddressHint", "예: 192.168.0.10"));
	AddressBox->OnTextCommitted.AddDynamic(this, &UMainMenuWidget::HandleAddressCommitted);
	USizeBox* AddressSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	AddressSize->SetHeightOverride(52.0f);
	AddressSize->SetContent(AddressBox);
	Lines->AddChildToVerticalBox(AddressSize);
	JoinStatus = MakeText(LOCTEXT("JoinHint", "방장에게 IP를 받으세요 (포트를 안 쓰면 7777)"), 16, FadedInk);
	JoinStatus->SetAutoWrapText(true);
	if (UVerticalBoxSlot* HintSlot = Lines->AddChildToVerticalBox(JoinStatus))
	{
		HintSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}
	UBorder* ConnectFace = MakeFlat(WidgetTree, Red, FMargin(30.0f, 10.0f));
	ConnectFace->SetContent(MakeText(LOCTEXT("Connect", "참가"), 25, FLinearColor::White, true));
	UButton* Connect = MakePlainButton(ConnectFace);
	Connect->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleConnectClicked);
	Connect->SetRenderTransformAngle(-2.0f);
	if (UVerticalBoxSlot* ConnectSlot = Lines->AddChildToVerticalBox(Connect))
	{
		ConnectSlot->SetPadding(FMargin(0.0f, 22.0f, 0.0f, 0.0f));
		ConnectSlot->SetHorizontalAlignment(HAlign_Left);
	}
	UBorder* Slip = MakeFlat(WidgetTree, Paper, FMargin(36.0f, 30.0f, 36.0f, 34.0f));
	Slip->SetContent(Lines);
	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(570.0f);
	Width->SetContent(Slip);
	UWidget* Shadowed = WithShadow(WidgetTree, Width, 8.0f);
	Shadowed->SetRenderTransformAngle(1.5f);
	Shadowed->SetVisibility(ESlateVisibility::Collapsed);
	return Shadowed;
}

void UMainMenuWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// Darken the left side a little so the paper stands out from the bright warehouse: overlapping bands that end
	// further right and further apart, so the shade fades out instead of stopping at a hard edge.
	for (int32 Band = 0; Band < 8; ++Band)
	{
		UBorder* Dim = MakeFlat(WidgetTree, FLinearColor(0.0f, 0.0f, 0.0f, 0.05f), FMargin(0.0f));
		Dim->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dim))
		{
			DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.25f + Band * 0.05f, 1.0f));
			DimSlot->SetOffsets(FMargin(0.0f));
		}
	}
	if (UCanvasPanelSlot* BoardSlot = Root->AddChildToCanvas(BuildClipboard()))
	{
		BoardSlot->SetAutoSize(true);
		BoardSlot->SetPosition(FVector2D(135.0f, 90.0f));
	}
	JoinSlip = BuildJoinSlip();
	if (UCanvasPanelSlot* JoinSlot = Root->AddChildToCanvas(JoinSlip))
	{
		JoinSlot->SetAutoSize(true);
		JoinSlot->SetPosition(FVector2D(705.0f, 330.0f));
	}
}

void UMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 Index = 0; Index < RowButtons.Num(); ++Index)
	{
		const bool bMarked = Index == SelectedRow || RowButtons[Index]->IsHovered();
		RowTexts[Index]->SetColorAndOpacity(FSlateColor(bMarked ? MenuLook::Red : MenuLook::Ink));
		RowChecks[Index]->SetRenderOpacity(bMarked ? 1.0f : 0.0f);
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
			return FText::Format(LOCTEXT("LocalIp", "방을 만들면 친구가 넣을 주소(같은 공유기): {0}"), FText::FromString(Address->ToString(false)));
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
		SettingsPanel->OnClosed = [this]() { SettingsPanel = nullptr; SelectedRow = INDEX_NONE; };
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
		JoinStatus->SetColorAndOpacity(FSlateColor(MenuLook::Red));
		return;
	}
	JoinStatus->SetText(FText::Format(LOCTEXT("Joining", "{0}에 접속하는 중..."), FText::FromString(Trimmed)));
	JoinStatus->SetColorAndOpacity(FSlateColor(MenuLook::FadedInk));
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
