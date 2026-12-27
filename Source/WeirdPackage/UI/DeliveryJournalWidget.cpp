// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryJournalWidget.h"

#include "Components/VerticalBox.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/UI/DeliveryJournalEntryWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"
#include "WeirdPackage/Core/KeyBindings.h"

#define LOCTEXT_NAMESPACE "DeliveryJournal"

UDeliveryJournalWidget::UDeliveryJournalWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Code-built rows by default; a widget blueprint can still set its own entry class.
	JournalEntryWidgetClass = UDeliveryJournalEntryWidget::StaticClass();
}

TSharedRef<SWidget> UDeliveryJournalWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		BuildTree(Root);
	}
	return Super::RebuildWidget();
}

void UDeliveryJournalWidget::BuildTree(UOverlay* Root)
{
	using namespace PaperStyle;
	const FMargin Room = ShadowPadding();
	CodeRoot = Root;
	BuiltTextScale = TextScale();
	Root->ClearChildren();
	TabButtons.Reset();
	TabTexts.Reset();
	TabStrips.Reset();
	const auto Fill = [Root](UWidget* Widget, const FMargin& Spacing, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
	{
		if (UOverlaySlot* WidgetSlot = Root->AddChildToOverlay(Widget))
		{
			WidgetSlot->SetPadding(Spacing);
			WidgetSlot->SetHorizontalAlignment(Horizontal);
			WidgetSlot->SetVerticalAlignment(Vertical);
		}
	};
	Fill(BrushBox(WidgetTree, NightBrush()), FMargin(0.0f), HAlign_Fill, VAlign_Fill);

	// Big title (the open tab) and the day's order count, like the settings screen.
	UVerticalBox* Heading = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TitleText = ScaledText(WidgetTree, FText::GetEmpty(), 20, Cream, true);
	TitleText->SetFont(RawFont(84, true));
	Heading->AddChildToVerticalBox(TitleText);
	TXT_Summary = ScaledText(WidgetTree, FText::GetEmpty(), 24, Cream.CopyWithNewOpacity(0.82f));
	if (UVerticalBoxSlot* SummarySlot = Heading->AddChildToVerticalBox(TXT_Summary))
	{
		SummarySlot->SetPadding(FMargin(6.0f, 2.0f, 0.0f, 0.0f));
	}
	Fill(Heading, FMargin(130.0f, 62.0f, 0.0f, 0.0f), HAlign_Left, VAlign_Top);
	Fill(ScaledText(WidgetTree, WPKeyBindings::ReplaceKeyLabels(LOCTEXT("Hint", "[J] 닫기")), 24, Cream.CopyWithNewOpacity(0.88f)),
		FMargin(136.0f, 0.0f, 0.0f, 60.0f), HAlign_Left, VAlign_Bottom);

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Fill(Columns, FMargin(130.0f, 262.0f, 0.0f, 0.0f), HAlign_Fill, VAlign_Top);
	UVerticalBox* Tabs = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TObjectPtr<UTextBlock> TabText;
		TObjectPtr<UWidget> Strip;
		UButton* TabButton = MenuRow(WidgetTree, TabName(Index), 32, TabText, Strip);
		TabButtons.Add(TabButton);
		TabTexts.Add(TabText);
		TabStrips.Add(Strip);
		if (Index == 0) { TabButton->OnClicked.AddDynamic(this, &UDeliveryJournalWidget::HandleLedgerTab); }
		if (Index == 1) { TabButton->OnClicked.AddDynamic(this, &UDeliveryJournalWidget::HandleHandbookTab); }
		if (Index == 2) { TabButton->OnClicked.AddDynamic(this, &UDeliveryJournalWidget::HandleGuideTab); }
		if (UVerticalBoxSlot* TabSlot = Tabs->AddChildToVerticalBox(TabButton))
		{
			TabSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
	}
	USizeBox* TabsSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	TabsSize->SetWidthOverride(370.0f);
	TabsSize->SetContent(Tabs);
	Columns->AddChildToHorizontalBox(TabsSize);

	Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass());
	UVerticalBox* LedgerPage = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Pages->AddChild(LedgerPage);
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	const FText Headings[5] = {LOCTEXT("Type", "구분"), LOCTEXT("Recipient", "받는 분"), LOCTEXT("Address", "주소"),
		LOCTEXT("Label", "외부 표기"), LOCTEXT("Status", "상태")};
	for (int32 Index = 0; Index < 5; ++Index)
	{
		if (UHorizontalBoxSlot* HeadSlot = Header->AddChildToHorizontalBox(ScaledText(WidgetTree, Headings[Index], 23, SoftInk, true)))
		{
			FSlateChildSize Share(ESlateSizeRule::Fill);
			Share.Value = UDeliveryJournalEntryWidget::ColumnFill[Index];
			HeadSlot->SetSize(Share);
			HeadSlot->SetPadding(FMargin(8.0f, 0.0f));
		}
	}
	if (UVerticalBoxSlot* HeaderSlot = LedgerPage->AddChildToVerticalBox(Header))
	{
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}
	LedgerPage->AddChildToVerticalBox(HLine(WidgetTree, Ink, 4.0f));
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	BOX_Entries = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Scroll->AddChild(BOX_Entries);
	if (UVerticalBoxSlot* ScrollSlot = LedgerPage->AddChildToVerticalBox(Scroll))
	{
		ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// 업무 수첩 and 특산 택배 도감: scrolling pages filled in code.
	UScrollBox* HandbookScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	HandbookBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	HandbookScroll->AddChild(HandbookBox);
	Pages->AddChild(HandbookScroll);
	UScrollBox* GuideScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	GuideBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	GuideScroll->AddChild(GuideBox);
	Pages->AddChild(GuideScroll);
	BuildGuide();
	RefreshHandbook();

	USizeBox* SheetSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	SheetSize->SetHeightOverride(700.0f + Room.Top + Room.Bottom);
	SheetSize->SetContent(Sheet(WidgetTree, Pages, FMargin(46.0f, 28.0f, 46.0f, 24.0f)));
	SheetSize->SetRenderTransformAngle(-0.5f);
	if (UHorizontalBoxSlot* SheetSlot = Columns->AddChildToHorizontalBox(SheetSize))
	{
		SheetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SheetSlot->SetPadding(FMargin(60.0f - Room.Left, -Room.Top, 110.0f - Room.Right, 0.0f));
	}
	SelectTab(CurrentTab);
}

FText UDeliveryJournalWidget::TabName(int32 Index)
{
	return Index == 0 ? LOCTEXT("Title", "배송 장부") : Index == 1 ? LOCTEXT("HandbookTab", "업무 수첩") : LOCTEXT("GuideTab", "특산 택배 도감");
}

void UDeliveryJournalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		PaperStyle::MarkRow(TabButtons[Index], TabTexts[Index], TabStrips[Index], Index == CurrentTab, TabButtons[Index]->IsHovered());
	}
}

void UDeliveryJournalWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetJournalOpen(false);
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::NativeDestruct()
{
	UnbindFromGameState();
	Super::NativeDestruct();
}

void UDeliveryJournalWidget::SetDeliveryGameState(AWeirdPackageGameState* NewGameState)
{
	if (DeliveryGameState.Get() == NewGameState)
	{
		return;
	}

	UnbindFromGameState();
	DeliveryGameState = NewGameState;
	BindToGameState();
	RefreshManifest();
}

void UDeliveryJournalWidget::SetJournalOpen(bool bOpen)
{
	if (bOpen)
	{
		if (CodeRoot && !FMath::IsNearlyEqual(BuiltTextScale, PaperStyle::TextScale()))
		{
			// 글씨 크기 was changed in the settings.
			BuildTree(CodeRoot);
			RefreshManifest();
		}
		// Keys may have been changed in the settings since the last time, and weird packages seen since.
		RefreshHandbook();
		BuildGuide();
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UDeliveryJournalWidget::SelectTab(int32 TabIndex)
{
	CurrentTab = FMath::Clamp(TabIndex, 0, 2);
	if (Pages)
	{
		Pages->SetActiveWidgetIndex(CurrentTab);
	}
	if (TitleText)
	{
		TitleText->SetText(TabName(CurrentTab));
	}
	if (TXT_Summary && CodeRoot)
	{
		// The order count belongs to the ledger only; hidden (not collapsed), so nothing moves.
		TXT_Summary->SetVisibility(CurrentTab == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UDeliveryJournalWidget::RefreshHandbook()
{
	if (!HandbookBox || !WidgetTree)
	{
		return;
	}
	using namespace PaperStyle;
	HandbookBox->ClearChildren();
	const auto Section = [this](const FText& Heading, const FText& Body)
	{
		if (UVerticalBoxSlot* HeadingSlot = HandbookBox->AddChildToVerticalBox(ScaledText(WidgetTree, Heading, 30, DeepRed, true)))
		{
			HeadingSlot->SetPadding(FMargin(0.0f, 18.0f, 0.0f, 4.0f));
		}
		UTextBlock* BodyText = ScaledText(WidgetTree, WPKeyBindings::ReplaceKeyLabels(Body), 28, Ink);
		BodyText->SetAutoWrapText(true);
		HandbookBox->AddChildToVerticalBox(BodyText);
	};
	Section(LOCTEXT("FlowHeading", "하루 흐름"), LOCTEXT("FlowBody",
		"1. 컨베이어 앞 상자를 [E]로 든다. 빨간 띠는 꼭 갈 상자, 파란 띠는 가면 좋은 상자.\n"
		"2. 든 채로 아래를 보면 라벨에 주소가 있다. 주소는 매일 바뀐다.\n"
		"3. 트럭 선반을 보고 [E]로 꽂는다. 빨간 띠를 다 실어야 출발할 수 있다.\n"
		"4. 셔터 옆 빨간 버튼을 누르면 새벽동으로 출발.\n"
		"5. 라벨 주소에 상자를 둔다.\n"
		"6. 종료 지점에서 마감. 결과 화면에서 [Enter] = 창고 복귀."));
	Section(LOCTEXT("RatingHeading", "주민 만족도와 새벽 수당"), LOCTEXT("RatingBody",
		"만족도는 ★3.0에서 시작. ★1.0 이하가 되면 새벽동이 우리를 잊는다(처음부터 다시).\n"
		"꼭 갈 상자를 못 가져가면 개당 -2. 상자가 상하면 감점.\n"
		"수당: 꼭 갈 상자 100, 가면 좋은 상자 70, 상한 상자는 절반. 만족도가 높을수록 더(만족도 ÷ 3배)."));
	Section(LOCTEXT("ShopHeading", "사내 매점"), LOCTEXT("ShopBody",
		"입구 옆 노란 단말기 [E]. 지갑은 팀에 하나.\n"
		"주문한 상자는 단말기 앞에 나오고, [E]로 연 사람이 가진다.\n"
		"[H] 회복 키트 · [1] 완충재 · [2] 테이프 고르고 [G]로 들고 있는 상자에.\n"
		"게임 오버면 돈과 강화는 사라진다. 유니폼 색은 남는다."));

	// Keys: every rebindable key as the player set it, two to a line.
	FString Keys;
	int32 Count = 0;
	for (const FWPKeyBinding& Binding : WPKeyBindings::All())
	{
		Keys += FString::Printf(TEXT("[%s] %s"), *WPKeyBindings::KeyLabel(WPKeyBindings::GetKey(Binding.Id)).ToString(), *Binding.Label.ToString());
		Keys += (++Count % 2 == 0) ? TEXT("\n") : TEXT("      ");
	}
	Keys += LOCTEXT("MenuKey", "[Esc] 메뉴 (키는 설정에서 바꾼다)").ToString();
	if (UVerticalBoxSlot* KeysHeading = HandbookBox->AddChildToVerticalBox(ScaledText(WidgetTree, LOCTEXT("KeysHeading", "조작"), 30, DeepRed, true)))
	{
		KeysHeading->SetPadding(FMargin(0.0f, 18.0f, 0.0f, 4.0f));
	}
	HandbookBox->AddChildToVerticalBox(ScaledText(WidgetTree, FText::FromString(Keys), 28, Ink));
}

void UDeliveryJournalWidget::BuildGuide()
{
	if (!GuideBox || !WidgetTree)
	{
		return;
	}
	using namespace PaperStyle;
	// Rebuilt each time the journal opens. Only what this player has seen a kind do (this run) is written down:
	// before that it is "???", after it the plain name and what they saw, never how to handle it (2026-12-02).
	GuideBox->ClearChildren();
	const UWeirdPackageGameInstance* GameInstance = GetGameInstance<UWeirdPackageGameInstance>();
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	const int32 RunId = GameState ? GameState->RunId : 0;
	struct FGuideRow { EPackageHandlingRule Rule; FText Name; FText Warning; FText Outcome; FText Both; FLinearColor Chip; };
	const FGuideRow Rows[] = {
		{ EPackageHandlingRule::Carbonated, LOCTEXT("CarbonatedName", "탄산음료"), LOCTEXT("CarbonatedWarning", "안에서 뭔가 부글거렸다."),
		  LOCTEXT("CarbonatedOutcome", "펑 터졌다."), LOCTEXT("CarbonatedBoth", "부글거리다가 펑 터졌다."), FLinearColor::FromSRGBColor(FColor(214, 60, 120)) },
		{ EPackageHandlingRule::FragileGlass, LOCTEXT("GlassName", "유리 공예품"), LOCTEXT("GlassWarning", "덜덜 떨었다."),
		  LOCTEXT("GlassOutcome", "와장창 깨졌다."), LOCTEXT("GlassBoth", "덜덜 떨다가 와장창 깨졌다."), FLinearColor::FromSRGBColor(FColor(120, 190, 220)) },
		{ EPackageHandlingRule::VentilationSensitiveFlowers, LOCTEXT("FlowersName", "생화"), LOCTEXT("FlowersWarning", "상자 안에서 뭔가 꿈틀거렸다."),
		  LOCTEXT("FlowersOutcome", "덩굴이 마구 자라났다."), LOCTEXT("FlowersBoth", "꿈틀거리다가 덩굴이 마구 자라났다."), FLinearColor::FromSRGBColor(FColor(200, 80, 170)) },
		{ EPackageHandlingRule::VintageMirror, LOCTEXT("MirrorName", "골동품 거울"), FText::GetEmpty(),
		  LOCTEXT("MirrorOutcome", "똑같은 상자가 하나 더 생겼다."), FText::GetEmpty(), FLinearColor::FromSRGBColor(FColor(230, 190, 70)) },
		{ EPackageHandlingRule::RecipientNameToy, LOCTEXT("ToyName", "봉제 인형"), FText::GetEmpty(),
		  LOCTEXT("ToyOutcome", "깨어났다."), FText::GetEmpty(), FLinearColor::FromSRGBColor(FColor(190, 130, 80)) },
	};
	const bool bKnowAll = FParse::Param(FCommandLine::Get(), TEXT("WPTvKnownAll"));
	for (const FGuideRow& Row : Rows)
	{
		const uint8 Seen = static_cast<uint8>(bKnowAll ? (EPackageWitness::Warning | EPackageWitness::Outcome)
			: GameInstance ? GameInstance->GetWitnessedPackage(RunId, Row.Rule) : 0);
		const bool bWarning = (Seen & EPackageWitness::Warning) != 0 && !Row.Warning.IsEmpty();
		const bool bOutcome = (Seen & EPackageWitness::Outcome) != 0 || (Seen != 0 && Row.Warning.IsEmpty());
		const FText Name = Seen ? Row.Name : LOCTEXT("UnknownName", "???");
		const FText What = !Seen ? LOCTEXT("UnknownSeen", "아직 아무 일도 못 봤다.")
			: FText::Format(LOCTEXT("SeenFormat", "본 것: {0}"), bWarning && bOutcome ? Row.Both : bOutcome ? Row.Outcome : Row.Warning);
		const FLinearColor ChipColor = Seen ? Row.Chip : FLinearColor(0.55f, 0.55f, 0.55f);
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		USizeBox* Chip = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Chip->SetWidthOverride(22.0f);
		Chip->SetHeightOverride(22.0f);
		Chip->SetContent(Flat(WidgetTree, ChipColor));
		if (UHorizontalBoxSlot* ChipSlot = Line->AddChildToHorizontalBox(Chip))
		{
			ChipSlot->SetVerticalAlignment(VAlign_Top);
			ChipSlot->SetPadding(FMargin(0.0f, 10.0f, 18.0f, 0.0f));
		}
		UVerticalBox* Texts = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Texts->AddChildToVerticalBox(ScaledText(WidgetTree, Name, 30, Ink, true));
		UTextBlock* SeenText = ScaledText(WidgetTree, What, 28, Ink);
		SeenText->SetAutoWrapText(true);
		Texts->AddChildToVerticalBox(SeenText);
		if (UHorizontalBoxSlot* TextsSlot = Line->AddChildToHorizontalBox(Texts))
		{
			TextsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		if (UVerticalBoxSlot* LineSlot = GuideBox->AddChildToVerticalBox(Line))
		{
			LineSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 12.0f));
		}
		GuideBox->AddChildToVerticalBox(HLine(WidgetTree, SheetRule, 2.0f));
	}
}

void UDeliveryJournalWidget::ToggleJournal()
{
	SetJournalOpen(!IsJournalOpen());
}

bool UDeliveryJournalWidget::IsJournalOpen() const
{
	return GetVisibility() != ESlateVisibility::Collapsed && GetVisibility() != ESlateVisibility::Hidden;
}

void UDeliveryJournalWidget::RefreshManifest()
{
	if (!BOX_Entries)
	{
		return;
	}

	BOX_Entries->ClearChildren();
	if (!JournalEntryWidgetClass || !DeliveryGameState.IsValid())
	{
		return;
	}

	if (TXT_Summary)
	{
		int32 Required = 0;
		for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
		{
			Required += Entry.bRequired ? 1 : 0;
		}
		const int32 Total = DeliveryGameState->DeliveryManifest.Num();
		TXT_Summary->SetText(FText::Format(NSLOCTEXT("DeliveryJournal", "Summary", "오늘의 주문 {0}건 · 필수 {1} · 선택 {2}"),
			Total, Required, Total - Required));
	}
	for (const FDeliveryManifestEntry& Entry : DeliveryGameState->DeliveryManifest)
	{
		UDeliveryJournalEntryWidget* EntryWidget = CreateWidget<UDeliveryJournalEntryWidget>(this, JournalEntryWidgetClass);
		if (!EntryWidget)
		{
			continue;
		}

		EntryWidget->SetManifestEntry(Entry);
		BOX_Entries->AddChild(EntryWidget);
	}
}

void UDeliveryJournalWidget::BindToGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.AddUniqueDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}

void UDeliveryJournalWidget::UnbindFromGameState()
{
	if (DeliveryGameState.IsValid())
	{
		DeliveryGameState->OnDeliveryManifestChanged.RemoveDynamic(this, &UDeliveryJournalWidget::RefreshManifest);
	}
}

#undef LOCTEXT_NAMESPACE
