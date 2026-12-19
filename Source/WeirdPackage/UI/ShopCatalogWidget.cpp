// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShopCatalogWidget.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SNullWidget.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Gameplay/Data/ShopItemDefinition.h"
#include "WeirdPackage/Gameplay/Shop/ShopCatalogTerminal.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryHandCart.h"
#include "WeirdPackage/Player/CourierStatsComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

#define LOCTEXT_NAMESPACE "ShopCatalog"

namespace ShopLook
{
	const FLinearColor Board = FLinearColor::FromSRGBColor(FColor(138, 106, 69));
	const FLinearColor Metal = FLinearColor::FromSRGBColor(FColor(176, 182, 187));
	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(243, 236, 216));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(43, 38, 32));
	const FLinearColor FadedInk = FLinearColor::FromSRGBColor(FColor(107, 97, 83));
	const FLinearColor Rule = FLinearColor::FromSRGBColor(FColor(216, 204, 176));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(200, 53, 44));
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(61, 122, 58));
}

FSlateFontInfo UShopCatalogWidget::MakeFont(UFont* FontObject, int32 Size, bool bBold) const
{
	if (FontObject)
	{
		return FSlateFontInfo(FontObject, Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

void UShopCatalogWidget::SetStatus(const FText& Message, bool bGood)
{
	StatusText = Message;
	bStatusGood = bGood;
}

void UShopCatalogWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	PanelRoot.Reset();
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
				.ButtonStyle(&OrderButton)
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
			return FSlateColor(ShopLook::FadedInk);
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
						SNew(STextBlock).Text(Item->DisplayName).Font(MakeFont(LoadedBodyFont, 22, true)).ColorAndOpacity(FSlateColor(ShopLook::Ink))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(12.0f, 0.0f, 0.0f, 3.0f)
					[
						SNew(STextBlock).Text(Item->CategoryName).Font(MakeFont(LoadedBodyFont, 15, false)).ColorAndOpacity(FSlateColor(ShopLook::FadedInk))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(16.0f, 0.0f, 0.0f, 2.0f)
					[
						SNew(STextBlock).Font(MakeFont(LoadedBodyFont, 17, false)).ColorAndOpacity(FSlateColor(ShopLook::Ink))
						.Text_Lambda([this, WeakItem]() { return GetOwnedText(WeakItem.Get()); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(WPKeyBindings::ReplaceKeyLabels(Item->Description)).Font(MakeFont(LoadedBodyFont, 16, false)).ColorAndOpacity(FSlateColor(ShopLook::FadedInk))
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight()[ColorRow]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(90.0f)
				[
					SNew(STextBlock).Text(FText::AsNumber(Item->Price)).Font(MakeFont(LoadedPenFont, 40, false))
					.Justification(ETextJustify::Right)
					.ColorAndOpacity_Lambda([this, WeakItem]()
					{
						const bool bAffordable = WeakItem.IsValid() && GetTeamMoney() >= WeakItem->Price;
						return FSlateColor(bAffordable ? ShopLook::Red : ShopLook::FadedInk);
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.ButtonStyle(&OrderButton)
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
					SNew(STextBlock).Text(LOCTEXT("Order", "주문")).Font(MakeFont(LoadedBodyFont, 20, true)).ColorAndOpacity(FSlateColor(ShopLook::Ink))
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
			if (Item && (!bUseTabs || TabOf(Item) == CurrentTab))
			{
				RowsBox->AddSlot().AutoHeight()[MakeItemRow(Item)];
			}
		}
	}
}

TSharedRef<SWidget> UShopCatalogWidget::MakeTabBar()
{
	// Three tabs, each short enough to show without scrolling: upgrades, tools and supplies, cosmetics.
	static const FText Names[] = { LOCTEXT("TabUpgrades", "업그레이드"), LOCTEXT("TabTools", "도구 · 소모품"), LOCTEXT("TabLooks", "꾸미기") };
	TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
	for (int32 Tab = 0; Tab < UE_ARRAY_COUNT(Names); ++Tab)
	{
		Bar->AddSlot().AutoWidth().Padding(0.0f, 4.0f, 18.0f, 0.0f)
		[
			SNew(SButton)
			.ButtonStyle(&TabButton)
			.ContentPadding(FMargin(14.0f, 4.0f, 14.0f, 0.0f))
			.OnClicked_Lambda([this, Tab]()
			{
				CurrentTab = Tab;
				FillRows();
				return FReply::Handled();
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(Names[Tab]).Font(MakeFont(LoadedBodyFont, 22, true))
					.ColorAndOpacity_Lambda([this, Tab]() { return FSlateColor(CurrentTab == Tab ? ShopLook::Red : ShopLook::FadedInk); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
				[
					SNew(SBox).HeightOverride(4.0f)
					[
						SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor_Lambda([this, Tab]() { return FSlateColor(CurrentTab == Tab ? ShopLook::Red : FLinearColor::Transparent); })
					]
				]
			]
		];
	}
	return Bar;
}

TSharedRef<SWidget> UShopCatalogWidget::RebuildWidget()
{
	LoadedBodyFont = BodyFont.LoadSynchronous();
	LoadedPenFont = PenFont.LoadSynchronous();
	DimBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.4f));
	PaperBrush = FSlateColorBrush(ShopLook::Paper);
	BoardBrush = FSlateRoundedBoxBrush(ShopLook::Board, 14.0f);
	ClipBrush = FSlateRoundedBoxBrush(ShopLook::Metal, 8.0f);
	ShadowBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.32f));
	RuleBrush = FSlateColorBrush(ShopLook::Rule);
	OrderButton = FButtonStyle()
		.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), 6.0f, ShopLook::Ink, 2.0f))
		.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.18f), 6.0f, ShopLook::Red, 2.0f))
		.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.32f), 6.0f, ShopLook::Red, 2.0f))
		.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.06f), 6.0f, ShopLook::Rule, 2.0f))
		.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
	CloseButton = FButtonStyle().SetNormal(FSlateNoResource())
		.SetHovered(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.14f)))
		.SetPressed(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.28f)))
		.SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));

	TabButton = FButtonStyle().SetNormal(FSlateNoResource())
		.SetHovered(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.10f)))
		.SetPressed(FSlateColorBrush(FLinearColor(0.78f, 0.21f, 0.17f, 0.20f)))
		.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
	// Tabs (진우 picked B on 2026-12-09); "-WPCatalogStyle=A" shows the one scrolling list it was compared with.
	FString Style;
	bUseTabs = !(FParse::Value(FCommandLine::Get(), TEXT("WPCatalogStyle="), Style) && Style.StartsWith(TEXT("A")));
	FParse::Value(FCommandLine::Get(), TEXT("WPCatalogTab="), CurrentTab);
	RowsBox = SNew(SVerticalBox);
	FillRows();

	TSharedRef<SVerticalBox> Sheet = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Bottom)
			[
				SNew(STextBlock).Text(LOCTEXT("Title", "주문 카탈로그")).Font(MakeFont(LoadedPenFont, 64, false)).ColorAndOpacity(FSlateColor(ShopLook::Red))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(STextBlock).Font(MakeFont(LoadedBodyFont, 26, true)).ColorAndOpacity(FSlateColor(ShopLook::Ink))
				.Text_Lambda([this]() { return FText::Format(LOCTEXT("Money", "팀 지갑  {0}"), FText::AsNumber(GetTeamMoney())); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Font(MakeFont(LoadedBodyFont, 16, false)).ColorAndOpacity(FSlateColor(ShopLook::FadedInk))
			.Text(LOCTEXT("Note", "돈은 팀이 같이 씁니다. 주문한 상자는 옆에 나오고, 연 사람이 가집니다. 게임 오버면 처음부터."))
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().AutoHeight()[bUseTabs ? MakeTabBar() : SNullWidget::NullWidget]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(3.0f)[SNew(SBorder).BorderImage(&ShadowBrush)]]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[RowsBox.ToSharedRef()]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(MakeFont(LoadedBodyFont, 18, true))
				.Text_Lambda([this]() { return StatusText; })
				.ColorAndOpacity_Lambda([this]() { return FSlateColor(bStatusGood ? ShopLook::Green : ShopLook::Red); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.ButtonStyle(&CloseButton)
				.ContentPadding(FMargin(14.0f, 6.0f))
				.OnClicked_Lambda([this]()
				{
					if (OnClose)
					{
						OnClose();
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(LOCTEXT("Close", "닫기 [Esc]")).Font(MakeFont(LoadedBodyFont, 20, true)).ColorAndOpacity(FSlateColor(ShopLook::Ink))
				]
			]
		];

	// Clipboard: brown board, metal clip at the top, paper sheet.
	PanelRoot = SNew(SBorder)
		.BorderImage(&DimBrush)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(1160.0f)
			.HeightOverride(1000.0f)
			.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(1.0f))))
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder).BorderImage(&BoardBrush).Padding(FMargin(28.0f, 56.0f, 28.0f, 28.0f))
					[
						SNew(SBorder).BorderImage(&ShadowBrush).Padding(FMargin(0.0f, 0.0f, 7.0f, 9.0f))
						[
							SNew(SBorder).BorderImage(&PaperBrush).Padding(FMargin(44.0f, 30.0f, 44.0f, 26.0f))[Sheet]
						]
					]
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 14.0f, 0.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(240.0f).HeightOverride(54.0f)[SNew(SBorder).BorderImage(&ClipBrush)]
				]
			]
		];
	return PanelRoot.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
