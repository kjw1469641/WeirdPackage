// Copyright Epic Games, Inc. All Rights Reserved.

#include "WarehouseInfoBoardWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UWarehouseInfoBoardWidget::SetContent(const FText& InTitle, const TArray<FWarehouseBoardSection>& InSections,
	int32 InLeftColumnCount, const FWarehouseBoardLook& InLook)
{
	Title = InTitle;
	Sections = InSections;
	LeftColumnCount = InLeftColumnCount;
	Look = InLook;
	Refresh();
}

TSharedRef<SWidget> UWarehouseInfoBoardWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
		Refresh();
	}
	return Super::RebuildWidget();
}

void UWarehouseInfoBoardWidget::BuildTree()
{
	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetPadding(FMargin(56.0f, 40.0f));
	WidgetTree->RootWidget = Background;

	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Page"));
	Background->SetContent(Page);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	TitleText->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* TitleSlot = Page->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 28.0f));
		TitleSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Columns"));
	if (UVerticalBoxSlot* ColumnsSlot = Page->AddChildToVerticalBox(Columns))
	{
		ColumnsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	LeftColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Left"));
	RightColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Right"));
	if (UHorizontalBoxSlot* LeftSlot = Columns->AddChildToHorizontalBox(LeftColumn))
	{
		LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LeftSlot->SetPadding(FMargin(0.0f, 0.0f, 40.0f, 0.0f));
	}
	if (UHorizontalBoxSlot* RightSlot = Columns->AddChildToHorizontalBox(RightColumn))
	{
		RightSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

UTextBlock* UWarehouseInfoBoardWidget::MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	Block->SetText(Text);
	return Block;
}

void UWarehouseInfoBoardWidget::Refresh()
{
	if (!WidgetTree || !Background || !TitleText || !LeftColumn || !RightColumn)
	{
		return;
	}
	Background->SetBrushColor(Look.Background);

	FSlateFontInfo TitleFont = TitleText->GetFont();
	TitleFont.Size = Look.TitleSize;
	TitleFont.TypefaceFontName = FName(TEXT("Bold"));
	TitleText->SetFont(TitleFont);
	TitleText->SetColorAndOpacity(FSlateColor(Look.TitleColor));
	TitleText->SetText(Title);

	LeftColumn->ClearChildren();
	RightColumn->ClearChildren();
	for (int32 Index = 0; Index < Sections.Num(); ++Index)
	{
		UVerticalBox* Column = Index < LeftColumnCount ? LeftColumn.Get() : RightColumn.Get();
		const FWarehouseBoardSection& Section = Sections[Index];
		if (UVerticalBoxSlot* HeadingSlot = Column->AddChildToVerticalBox(MakeText(Section.Heading, Look.HeadingSize, Look.HeadingColor, true)))
		{
			HeadingSlot->SetPadding(FMargin(0.0f, Column->GetChildrenCount() > 1 ? 22.0f : 0.0f, 0.0f, 8.0f));
		}
		if (UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(MakeText(Section.Body, Look.BodySize, Look.BodyColor, false)))
		{
			BodySlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
		}
	}
}
