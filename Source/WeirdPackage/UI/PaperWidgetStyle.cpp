// Copyright Epic Games, Inc. All Rights Reserved.

#include "PaperWidgetStyle.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "WeirdPackage/Core/WeirdPackageGameUserSettings.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace PaperStyle
{
	/** The brushes below live as long as the program, so what they point at must too. */
	template <typename AssetType>
	static AssetType* LoadForever(const TCHAR* Path)
	{
		AssetType* Asset = LoadObject<AssetType>(nullptr, Path);
		if (Asset && !Asset->IsRooted())
		{
			Asset->AddToRoot();
		}
		return Asset;
	}

	static FSlateBrush TextureBrush(const TCHAR* Path, const FVector2f& Size, ESlateBrushDrawType::Type DrawAs, const FMargin& Margin, const FLinearColor& Fallback)
	{
		UTexture2D* Texture = LoadForever<UTexture2D>(Path);
		if (!Texture)
		{
			return FSlateColorBrush(Fallback);
		}
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.SetImageSize(Size);
		Brush.DrawAs = DrawAs;
		Brush.Margin = Margin;
		return Brush;
	}

	float TextScale()
	{
		static const int32 Override = []()
		{
			int32 Value = INDEX_NONE;
			FParse::Value(FCommandLine::Get(), TEXT("WPTextSize="), Value);
			return Value;
		}();
		const UWeirdPackageGameUserSettings* Settings = UWeirdPackageGameUserSettings::Get();
		const int32 Choice = Override != INDEX_NONE ? Override : Settings ? Settings->TextSize : 0;
		return TextSizeScales[FMath::Clamp(Choice, 0, static_cast<int32>(UE_ARRAY_COUNT(TextSizeScales)) - 1)];
	}

	FSlateFontInfo RawFont(int32 Size, bool bBold, bool bPen)
	{
		const float Points = Size * 72.0f / FontConstants::RenderDPI;
		static UFont* const Body = LoadForever<UFont>(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR"));
		static UFont* const Pen = LoadForever<UFont>(TEXT("/Game/UI/Fonts/F_NanumPenScript.F_NanumPenScript"));
		if (UFont* FontObject = bPen ? Pen : Body)
		{
			return FSlateFontInfo(FontObject, Points, bBold && !bPen ? TEXT("Bold") : TEXT("Regular"));
		}
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Points);
	}

	const FSlateBrush* PaperBrush()
	{
		// 9-slice, so the darker edge keeps its width on small slips and big sheets.
		static const FSlateBrush Brush = TextureBrush(TEXT("/Game/UI/Paper/T_UiPaper.T_UiPaper"), FVector2f(1024.0f, 640.0f), ESlateBrushDrawType::Box, FMargin(0.03f, 0.048f), Paper);
		return &Brush;
	}

	const FSlateBrush* ShadowBrush()
	{
		static const FSlateBrush Brush = TextureBrush(TEXT("/Game/UI/Paper/T_UiShadow.T_UiShadow"), FVector2f(128.0f, 128.0f), ESlateBrushDrawType::Box, FMargin(0.38f), FLinearColor::Transparent);
		return &Brush;
	}

	const FSlateBrush* FadeBrush()
	{
		static const FSlateBrush Brush = TextureBrush(TEXT("/Game/UI/Paper/T_UiFade.T_UiFade"), FVector2f(1024.0f, 8.0f), ESlateBrushDrawType::Image, FMargin(0.0f), FLinearColor(0.0f, 0.0f, 0.0f, 0.4f));
		return &Brush;
	}

	const FSlateBrush* NightBrush()
	{
		static const FSlateBrush Brush = FSlateColorBrush(FLinearColor::FromSRGBColor(FColor(11, 16, 22)).CopyWithNewOpacity(0.78f));
		return &Brush;
	}

	const FSlateBrush* StampRingBrush()
	{
		static const FSlateBrush Brush = TextureBrush(TEXT("/Game/UI/Paper/T_UiStampRing.T_UiStampRing"), FVector2f(288.0f, 288.0f), ESlateBrushDrawType::Image, FMargin(0.0f), FLinearColor::Transparent);
		return &Brush;
	}

	// ---- UMG ----

	UTextBlock* ScaledText(UWidgetTree* Tree, const FText& Value, int32 Size, const FLinearColor& Color, bool bBold, bool bPen)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetFont(ScaledFont(Size, bBold, bPen));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetText(Value);
		return Block;
	}

	UBorder* BrushBox(UWidgetTree* Tree, const FSlateBrush* Brush, const FMargin& Inner)
	{
		UBorder* Box = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Box->SetBrush(*Brush);
		Box->SetPadding(Inner);
		return Box;
	}

	UWidget* Sheet(UWidgetTree* Tree, UWidget* Content, const FMargin& Inner)
	{
		UBorder* PaperBox = BrushBox(Tree, PaperBrush(), Inner);
		if (Content)
		{
			PaperBox->SetContent(Content);
		}
		UBorder* ShadowBox = BrushBox(Tree, ShadowBrush(), ShadowPadding());
		ShadowBox->SetContent(PaperBox);
		return ShadowBox;
	}

	UWidget* Stamp(UWidgetTree* Tree, UTextBlock* Writing, float Size, float Angle)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Box->SetWidthOverride(Size);
		Box->SetHeightOverride(Size);
		UBorder* Ring = BrushBox(Tree, StampRingBrush());
		Ring->SetHorizontalAlignment(HAlign_Center);
		Ring->SetVerticalAlignment(VAlign_Center);
		Writing->SetJustification(ETextJustify::Center);
		Writing->SetLineHeightPercentage(0.85f);
		Ring->SetContent(Writing);
		Box->SetContent(Ring);
		Box->SetRenderTransformAngle(Angle);
		Box->SetRenderOpacity(0.9f);
		Box->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Box;
	}

	/** The strip's shadow sticks out of the row, so the row's own size is the paper's size. */
	static FMargin StripOverhang()
	{
		const FMargin Room = ShadowPadding();
		return FMargin(-Room.Left, -Room.Top, -Room.Right, -Room.Bottom);
	}

	UButton* MenuRow(UWidgetTree* Tree, const FText& Label, int32 Size, TObjectPtr<UTextBlock>& OutText, TObjectPtr<UWidget>& OutStrip)
	{
		UOverlay* Face = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		OutStrip = Sheet(Tree, nullptr, FMargin(0.0f));
		OutStrip->SetRenderOpacity(0.0f);
		if (UOverlaySlot* StripSlot = Face->AddChildToOverlay(OutStrip))
		{
			StripSlot->SetHorizontalAlignment(HAlign_Fill);
			StripSlot->SetVerticalAlignment(VAlign_Fill);
			StripSlot->SetPadding(StripOverhang());
		}
		OutText = ScaledText(Tree, Label, Size, Cream, true);
		if (UOverlaySlot* TextSlot = Face->AddChildToOverlay(OutText))
		{
			TextSlot->SetVerticalAlignment(VAlign_Center);
			TextSlot->SetPadding(FMargin(26.0f, 10.0f, 26.0f, 12.0f));
		}
		return PlainButton(Tree, Face);
	}

	void MarkRow(UButton* Button, UTextBlock* RowText, UWidget* Strip, bool bMarked, bool bHovered)
	{
		if (!Button || !RowText || !Strip)
		{
			return;
		}
		Strip->SetRenderOpacity(bMarked ? 1.0f : 0.0f);
		RowText->SetColorAndOpacity(FSlateColor(bMarked ? DeepRed : Cream));
		RowText->SetRenderTranslation(FVector2D(bHovered && !bMarked ? 10.0 : 0.0, 0.0));
		Button->SetRenderTransformAngle(bMarked ? -1.2f : 0.0f);
	}

	// ---- Slate ----

	const FButtonStyle& BareButton()
	{
		static const FButtonStyle Style = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
			.SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	const FButtonStyle& InkButton()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.0f, Ink, 2.5f))
			.SetHovered(FSlateRoundedBoxBrush(DeepRed.CopyWithNewOpacity(0.16f), 4.0f, DeepRed, 2.5f))
			.SetPressed(FSlateRoundedBoxBrush(DeepRed.CopyWithNewOpacity(0.32f), 4.0f, DeepRed, 2.5f))
			.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.05f), 4.0f, SheetRule, 2.5f))
			.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	const FSliderStyle& InkSlider()
	{
		static const FSliderStyle Style = []()
		{
			const FSlateRoundedBoxBrush Bar(FLinearColor::White, 4.0f);
			const FSlateRoundedBoxBrush Thumb(DeepRed, 5.0f, FVector2f(20.0f, 36.0f));
			const FSlateRoundedBoxBrush ThumbHot(Red, 5.0f, Ink, 2.0f, FVector2f(20.0f, 36.0f));
			return FSliderStyle().SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar)
				.SetNormalThumbImage(Thumb).SetHoveredThumbImage(ThumbHot).SetDisabledThumbImage(Thumb).SetBarThickness(8.0f);
		}();
		return Style;
	}

	FEditableTextBoxStyle InkTextBox(int32 Size)
	{
		const FLinearColor Fill = FLinearColor::FromSRGBColor(FColor(255, 251, 242));
		const FSlateRoundedBoxBrush Box(Fill, 3.0f, Ink, 2.5f);
		const FSlateRoundedBoxBrush BoxHot(Fill, 3.0f, DeepRed, 2.5f);
		FEditableTextBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
		FTextBlockStyle Writing = Style.TextStyle;
		Writing.SetFont(ScaledFont(Size)).SetColorAndOpacity(FSlateColor(Ink));
		Style.SetTextStyle(Writing).SetBackgroundImageNormal(Box).SetBackgroundImageHovered(BoxHot).SetBackgroundImageFocused(BoxHot).SetBackgroundImageReadOnly(Box)
			.SetForegroundColor(FSlateColor(Ink)).SetFocusedForegroundColor(FSlateColor(Ink)).SetReadOnlyForegroundColor(FSlateColor(Ink))
			.SetBackgroundColor(FSlateColor(FLinearColor::White)).SetPadding(FMargin(16.0f, 8.0f));
		return Style;
	}

	TSharedRef<SWidget> SlateSheet(TSharedRef<SWidget> Content, const FMargin& Inner)
	{
		return SNew(SBorder).BorderImage(ShadowBrush()).Padding(ShadowPadding())
			[
				SNew(SBorder).BorderImage(PaperBrush()).Padding(Inner)[Content]
			];
	}

	TSharedRef<SWidget> SlateMenuRow(const FText& Label, int32 Size, TFunction<bool(bool)> IsMarked, TFunction<void()> OnClick, const FText& Note)
	{
		TSharedRef<SButton> Button = SNew(SButton)
			.ButtonStyle(&BareButton())
			.ContentPadding(FMargin(0.0f))
			.HAlign(HAlign_Fill)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
		const TWeakPtr<SButton> WeakButton = Button;
		const auto Hovered = [WeakButton]()
		{
			const TSharedPtr<SButton> Pinned = WeakButton.Pin();
			return Pinned.IsValid() && Pinned->IsHovered();
		};
		const auto Marked = [IsMarked, Hovered]() { return IsMarked(Hovered()); };
		Button->SetContent(
			SNew(SOverlay)
			+ SOverlay::Slot().Padding(StripOverhang())
			[
				SNew(SBox).Visibility_Lambda([Marked]() { return Marked() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
				[
					SlateSheet(SNew(SBox), FMargin(0.0f))
				]
			]
			+ SOverlay::Slot().VAlign(VAlign_Center).Padding(26.0f, 10.0f, 26.0f, 12.0f)
			[
				SNew(SVerticalBox)
				.RenderTransform_Lambda([Marked, Hovered]() -> TOptional<FSlateRenderTransform>
				{
					return FSlateRenderTransform(FVector2f(Hovered() && !Marked() ? 10.0f : 0.0f, 0.0f));
				})
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Label).Font_Lambda([Size]() { return ScaledFont(Size, true); })
					.ColorAndOpacity_Lambda([Marked]() { return FSlateColor(Marked() ? DeepRed : Cream); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(Note).AutoWrapText(true).Font_Lambda([]() { return ScaledFont(20); })
					.ColorAndOpacity_Lambda([Marked]() { return FSlateColor(Marked() ? SoftInk : Cream.CopyWithNewOpacity(0.8f)); })
					.Visibility(Note.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
				]
			]);
		Button->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Button->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([Marked]() -> TOptional<FSlateRenderTransform>
		{
			return FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Marked() ? -1.2f : 0.0f)));
		}));
		return Button;
	}

	TSharedRef<SWidget> SlateFaceButton(const FText& Label, int32 Face, TFunction<void()> OnClick)
	{
		static const FSlateBrush Faces[] = {
			FSlateRoundedBoxBrush(DeepRed, 4.0f),
			FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor(239, 230, 207)), 4.0f),
			FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.0f, Cream, 3.0f)};
		const FLinearColor Writing = Face == 1 ? Ink : Face == 0 ? FLinearColor::White : Cream;
		TSharedRef<SButton> Button = SNew(SButton)
			.ButtonStyle(&BareButton())
			.ContentPadding(FMargin(0.0f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(&Faces[FMath::Clamp(Face, 0, 2)]).Padding(FMargin(34.0f, 8.0f, 34.0f, 10.0f))
				[
					SNew(STextBlock).Text(Label).Font_Lambda([]() { return ScaledFont(27, true); }).ColorAndOpacity(FSlateColor(Writing))
				]
			];
		// The faces are plain colours: a slight dimming shows the mouse on them.
		const TWeakPtr<SButton> WeakButton = Button;
		Button->SetColorAndOpacity(TAttribute<FLinearColor>::CreateLambda([WeakButton]()
		{
			const TSharedPtr<SButton> Pinned = WeakButton.Pin();
			return Pinned.IsValid() && Pinned->IsHovered() ? FLinearColor(0.78f, 0.78f, 0.78f, 1.0f) : FLinearColor::White;
		}));
		return Button;
	}

	TSharedRef<SWidget> SlateScreen(const FText& Title, TAttribute<FText> Sub, TSharedRef<SWidget> Rows, TSharedRef<SWidget> Page, TSharedRef<SWidget> Footer, float SheetHeight)
	{
		const FMargin Room = ShadowPadding();
		return SNew(SBorder).BorderImage(NightBrush()).Padding(FMargin(0.0f))
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(130.0f, 62.0f, 0.0f, 0.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(Title).Font(RawFont(84, true)).ColorAndOpacity(FSlateColor(Cream))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Text(Sub).Font_Lambda([]() { return ScaledFont(24); }).ColorAndOpacity(FSlateColor(Cream.CopyWithNewOpacity(0.82f)))
					]
				]
				+ SOverlay::Slot().Padding(0.0f, 262.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(130.0f, 0.0f, 0.0f, 0.0f)
					[
						SNew(SBox).WidthOverride(370.0f)[Rows]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).MaxWidth(1220.0f).Padding(60.0f - Room.Left, -Room.Top, 130.0f - Room.Right, 0.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SBox).HeightOverride(SheetHeight + Room.Top + Room.Bottom)
							[
								SlateSheet(Page, FMargin(54.0f, 28.0f, 54.0f, 28.0f))
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(Room.Left, 4.0f, Room.Right, 0.0f)[Footer]
					]
				]
			];
	}
}
