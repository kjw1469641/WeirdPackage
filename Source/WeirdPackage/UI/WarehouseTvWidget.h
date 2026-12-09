// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WarehouseTvWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

/**
 * The warehouse TV picture (STORY.md, 진우 picked "A VHS 교육 테이프"): a VHS tape look with an on-screen display at the
 * top, and 상자 반장's subtitle at the bottom. Two modes: the training tape (a slide picture fills the screen) and the
 * morning briefing (상자 반장 on the left, today's notes on the right). AWarehouseTv drives it. Built in code.
 */
UCLASS()
class WEIRDPACKAGE_API UWarehouseTvWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Training tape: the slide picture (it carries the title and the art). */
	void ShowSlide(UTexture2D* Slide);

	/** Morning briefing: background, 상자 반장, a heading and the notes on the right. */
	void ShowBriefing(UTexture2D* Background, UTexture2D* Chief, const FText& Heading, const FText& Notes);

	/** Top corners: left "▶ PLAY" / "● LIVE" (its colour), right the clock and the slide number. */
	void SetOsd(const FText& Left, const FLinearColor& LeftColor, const FText& Right);

	/** The subtitle box: "상자 반장:" and the part of the line typed so far. Empty hides the box. */
	void SetSubtitle(const FText& Speaker, const FText& Typed);

	/** Letter size of the subtitle (speaker and line). */
	void SetSubtitleSize(int32 Size);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color, bool bBold, bool bPen = false);

	UPROPERTY(Transient) TObjectPtr<UImage> SlideImage;
	UPROPERTY(Transient) TObjectPtr<UImage> ChiefImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BriefingHeading;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BriefingNotes;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OsdLeft;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OsdRight;
	UPROPERTY(Transient) TObjectPtr<UBorder> SubtitleBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SubtitleSpeaker;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> BriefingPanel;
};
