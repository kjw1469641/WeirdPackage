// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShopCatalogWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopCatalogTerminal.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"

#define LOCTEXT_NAMESPACE "ShopCatalog"

void UShopCatalogWidget::SetStatus(const FText& Message, bool bGood)
{
	StatusText = Message;
	bStatusGood = bGood;
}

void UShopCatalogWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	RowsBox.Reset();
}

int32 UShopCatalogWidget::GetTeamMoney() const
{
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	return GameState ? GameState->TeamMoney : 0;
}

FText UShopCatalogWidget::GetOwnedText(const UShopItemDefinition* Item) const
{
	const AWeirdPackageCharacter* Courier = Cast<AWeirdPackageCharacter>(GetOwningPlayerPawn());
	const UCourierStatsComponent* Stats = Courier ? Courier->StatsComponent.Get() : nullptr;
	if (!Item || !Stats)
	{
		return FText::GetEmpty();
	}
	switch (Item->Effect)
	{
	case EShopItemEffect::HealthUpgrade:
		return FText::Format(LOCTEXT("Level", "내 단계 {0}/{1}"), Stats->Upgrades.HealthLevel, Item->MaxCount);
	case EShopItemEffect::StaminaUpgrade:
		return FText::Format(LOCTEXT("Level", "내 단계 {0}/{1}"), Stats->Upgrades.StaminaLevel, Item->MaxCount);
	case EShopItemEffect::SpeedUpgrade:
		return FText::Format(LOCTEXT("Level", "내 단계 {0}/{1}"), Stats->Upgrades.SpeedLevel, Item->MaxCount);
	case EShopItemEffect::HealKit:
		return FText::Format(LOCTEXT("Kits", "보유 {0}/{1}"), Stats->Upgrades.HealKits, Item->MaxCount);
	case EShopItemEffect::Cushion:
		return FText::Format(LOCTEXT("Kits", "보유 {0}/{1}"), Stats->Upgrades.CushionCount, Item->MaxCount);
	case EShopItemEffect::Tape:
		return FText::Format(LOCTEXT("Kits", "보유 {0}/{1}"), Stats->Upgrades.TapeCount, Item->MaxCount);
	case EShopItemEffect::FlashlightUpgrade:
		return FText::Format(LOCTEXT("Level", "내 단계 {0}/{1}"), Stats->Upgrades.FlashlightLevel, Item->MaxCount);
	case EShopItemEffect::UniformColor:
		return Stats->Upgrades.bHasUniformColor ? LOCTEXT("Dyed", "염색함") : LOCTEXT("NotDyed", "기본 색");
	case EShopItemEffect::HandCart:
	{
		int32 Carts = 0;
		for (TActorIterator<ADeliveryHandCart> It(GetWorld()); It; ++It)
		{
			++Carts;
		}
		return FText::Format(LOCTEXT("TeamCarts", "팀 보유 {0}/{1}"), Carts, Item->MaxCount);
	}
	}
	return FText::GetEmpty();
}

TSharedRef<SWidget> UShopCatalogWidget::MakeItemRow(UShopItemDefinition* Item)
{
	TWeakObjectPtr<UShopItemDefinition> WeakItem(Item);
	const FName ItemId = Item->ItemId;
	// Cosmetics: a row of colour buttons under the description; the square at the left shows the pick.
	TSharedRef<SHorizontalBox> ColorRow = SNew(SHorizontalBox);
	if (Item->UsesColorChoice())
	{
		for (int32 Index = 0; Index < Item->ColorChoices.Num(); ++Index)
		{
			const FLinearColor Choice = Item->ColorChoices[Index];
			ColorRow->AddSlot().AutoWidth().Padding(0.0f, 6.0f, 8.0f, 0.0f)
			[
				SNew(SButton)
				.ButtonStyle(&PaperStyle::InkButton())
				.ContentPadding(FMargin(3.0f))
				.OnClicked_Lambda([this, ItemId, Index]() { PickedColors.Add(ItemId, Index); return FReply::Handled(); })
				[
					SNew(SBox).WidthOverride(26.0f).HeightOverride(18.0f)
					[
						SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FSlateColor(Choice))
					]
				]
			];
		}
	}
	const auto SwatchColor = [this, WeakItem, ItemId]()
	{
		const UShopItemDefinition* Def = WeakItem.Get();
		if (!Def)
		{
			return FSlateColor(PaperStyle::SoftInk);
		}
		const int32 Picked = PickedColors.FindRef(ItemId);
		return FSlateColor(Def->UsesColorChoice() && Def->ColorChoices.IsValidIndex(Picked) ? Def->ColorChoices[Picked] : Def->BoxColor);
	};
	// Roomy rows (진우 2026-12-09: the packed one-page list was hard to read). The stock / level text sits after the
	// name, so the description gets the width and stays on one line.
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 11.0f)
		[
			SNew(SHorizontalBox)
			// Box colour, so the player knows which box on the floor is which.
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 9.0f, 14.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(18.0f).HeightOverride(18.0f)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor_Lambda(SwatchColor)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
					[
						SNew(STextBlock).Text(Item->DisplayName).Font(PaperStyle::ScaledFont(28, true)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(12.0f, 0.0f, 0.0f, 3.0f)
					[
						SNew(STextBlock).Text(Item->CategoryName).Font(PaperStyle::ScaledFont(20)).ColorAndOpacity(FSlateColor(PaperStyle::SoftInk))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(16.0f, 0.0f, 0.0f, 2.0f)
					[
						SNew(STextBlock).Font(PaperStyle::ScaledFont(21)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
						.Text_Lambda([this, WeakItem]() { return GetOwnedText(WeakItem.Get()); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(WPKeyBindings::ReplaceKeyLabels(Item->Description)).Font(PaperStyle::ScaledFont(22)).ColorAndOpacity(FSlateColor(PaperStyle::SoftInk))
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()[ColorRow]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f)
			[
				SNew(SBox).MinDesiredWidth(90.0f)
				[
					SNew(STextBlock).Text(FText::AsNumber(Item->Price)).Font(PaperStyle::ScaledFont(46, false, true))
					.Justification(ETextJustify::Right)
					.ColorAndOpacity_Lambda([this, WeakItem]()
					{
						const bool bAffordable = WeakItem.IsValid() && GetTeamMoney() >= WeakItem->Price;
						return FSlateColor(bAffordable ? PaperStyle::DeepRed : PaperStyle::SoftInk);
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.ButtonStyle(&PaperStyle::InkButton())
				.ContentPadding(FMargin(18.0f, 6.0f))
				.IsEnabled_Lambda([this, WeakItem]() { return WeakItem.IsValid() && GetTeamMoney() >= WeakItem->Price; })
				.OnClicked_Lambda([this, WeakItem]()
				{
					if (WeakItem.IsValid() && OnOrder)
					{
						OnOrder(WeakItem.Get(), WeakItem->UsesColorChoice() ? PickedColors.FindRef(WeakItem->ItemId) : INDEX_NONE);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(LOCTEXT("Order", "주문")).Font(PaperStyle::ScaledFont(25, true)).ColorAndOpacity(FSlateColor(PaperStyle::Ink))
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(2.0f)[SNew(SBorder).BorderImage(&RuleBrush)]];
}

int32 UShopCatalogWidget::TabOf(const UShopItemDefinition* Item) const
{
	switch (Item ? Item->Effect : EShopItemEffect::HealKit)
	{
	case EShopItemEffect::HealthUpgrade:
	case EShopItemEffect::StaminaUpgrade:
	case EShopItemEffect::SpeedUpgrade:
	case EShopItemEffect::FlashlightUpgrade:
		return 0;
	case EShopItemEffect::UniformColor:
		return 2;
	default:
		return 1;
	}
}

void UShopCatalogWidget::FillRows()
{
	if (!RowsBox.IsValid())
	{
		return;
	}
	RowsBox->ClearChildren();
	if (const AShopCatalogTerminal* ShopTerminal = Terminal.Get())
	{
		for (UShopItemDefinition* Item : ShopTerminal->CatalogItems)
		{
			if (Item && TabOf(Item) == CurrentTab)
			{
				RowsBox->AddSlot().AutoHeight()[MakeItemRow(Item)];
			}
		}
	}
}

TSharedRef<SWidget> UShopCatalogWidget::RebuildWidget()
{
	RuleBrush = FSlateColorBrush(PaperStyle::SheetRule);
	FParse::Value(FCommandLine::Get(), TEXT("WPCatalogTab="), CurrentTab);
	RowsBox = SNew(SVerticalBox);
	FillRows();

	// Three tabs, each short enough to show without scrolling: upgrades, tools and supplies, cosmetics.
	const FText Names[] = { LOCTEXT("TabUpgrades", "업그레이드"), LOCTEXT("TabTools", "도구 · 소모품"), LOCTEXT("TabLooks", "꾸미기") };
	TSharedRef<SVerticalBox> Tabs = SNew(SVerticalBox);
	for (int32 Tab = 0; Tab < UE_ARRAY_COUNT(Names); ++Tab)
	{
		Tabs->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
		[
			PaperStyle::SlateMenuRow(Names[Tab], 32, [this, Tab](bool) { return CurrentTab == Tab; }, [this, Tab]()
			{
				CurrentTab = Tab;
				FillRows();
			})
		];
	}

	TSharedRef<SWidget> Page = SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[RowsBox.ToSharedRef()]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PaperStyle::ScaledFont(21)).ColorAndOpacity(FSlateColor(PaperStyle::SoftInk))
			.Text(LOCTEXT("Note", "돈은 팀이 같이 씁니다. 주문한 상자는 옆에 나오고, 연 사람이 가집니다. 게임 오버면 처음부터."))
			.AutoWrapText(true)
		];
	TSharedRef<SWidget> Footer = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			PaperStyle::SlateFaceButton(LOCTEXT("Close", "닫기 [Esc]"), 2, [this]()
			{
				if (OnClose)
				{
					OnClose();
				}
			})
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(26.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PaperStyle::ScaledFont(26, true)).AutoWrapText(true)
			.Text_Lambda([this]() { return StatusText; })
			.ColorAndOpacity_Lambda([this]() { return FSlateColor(bStatusGood ? FLinearColor::FromSRGBColor(FColor(168, 214, 140)) : FLinearColor::FromSRGBColor(FColor(255, 142, 126))); })
		];
	return PaperStyle::SlateScreen(LOCTEXT("Title", "주문 카탈로그"),
		TAttribute<FText>::CreateLambda([this]() { return FText::Format(LOCTEXT("Money", "팀 지갑  {0}"), FText::AsNumber(GetTeamMoney())); }),
		Tabs, Page, Footer, 640.0f);
}

#undef LOCTEXT_NAMESPACE
