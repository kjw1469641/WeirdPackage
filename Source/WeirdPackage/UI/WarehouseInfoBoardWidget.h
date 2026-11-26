// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WarehouseInfoBoardWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

/** One block of text on the warehouse board: a heading and its lines (one per line break). */
USTRUCT(BlueprintType)
struct FWarehouseBoardSection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FText Heading;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board", meta = (MultiLine = true))
	FText Body;
};

/** Colours and type sizes of the board screen. */
USTRUCT(BlueprintType)
struct FWarehouseBoardLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FLinearColor Background = FLinearColor(0.01f, 0.03f, 0.08f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FLinearColor TitleColor = FLinearColor(1.0f, 0.85f, 0.3f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FLinearColor HeadingColor = FLinearColor(0.45f, 0.85f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FLinearColor BodyColor = FLinearColor(0.92f, 0.95f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	int32 TitleSize = 70;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	int32 HeadingSize = 44;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	int32 BodySize = 34;
};

/**
 * The warehouse tutorial board screen, built in code (no widget blueprint): a title across the top and the sections
 * split into a left and a right column. Shown by AWarehouseInfoBoard through a world-space widget component.
 */
UCLASS()
class WEIRDPACKAGE_API UWarehouseInfoBoardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Replaces the text and look; sections [0, LeftColumnCount) go left, the rest right. */
	void SetContent(const FText& InTitle, const TArray<FWarehouseBoardSection>& InSections, int32 InLeftColumnCount,
		const FWarehouseBoardLook& InLook);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	void Refresh();
	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, bool bBold);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Background;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> LeftColumn;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RightColumn;

	FText Title;
	TArray<FWarehouseBoardSection> Sections;
	int32 LeftColumnCount = 1;
	FWarehouseBoardLook Look;
};
