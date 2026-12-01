// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeirdPackage/UI/WarehouseInfoBoardWidget.h"
#include "WarehouseInfoBoard.generated.h"

class UStaticMeshComponent;
class UWidgetComponent;
class UMaterialInterface;

/** What the board looks like: a wall TV, an LED sign or a paper notice board. */
UENUM(BlueprintType)
enum class EWarehouseBoardStyle : uint8
{
	TV,
	LedSign,
	NoticeBoard
};

/** One page of the board: its sections, split into two columns. */
USTRUCT(BlueprintType)
struct FWarehouseBoardPage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	TArray<FWarehouseBoardSection> Sections;

	/** Sections before this index go in the left column, the rest in the right one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	int32 LeftColumnCount = 1;
};

/**
 * A screen in the warehouse with how the game works, the first-delivery tutorial, the shop and the keys. With Pages
 * set it turns a page every PageSeconds (title shows "1/3"); keys written in brackets ("[E]", "[Shift]") show the
 * player's own keys (WPKeyBindings::ReplaceKeyLabels).
 * The readable side faces the actor's +X. Purely visual: not replicated, every machine builds its own from the
 * placed actor. Text and look are editable per instance; Style fills the look unless bCustomLook is set.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AWarehouseInfoBoard : public AActor
{
	GENERATED_BODY()

public:
	AWarehouseInfoBoard();

	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UStaticMeshComponent> Frame;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Board")
	TObjectPtr<UWidgetComponent> Screen;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	EWarehouseBoardStyle Style = EWarehouseBoardStyle::TV;

	/** Screen size in cm (the frame adds a border around it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board")
	FVector2D ScreenSize = FVector2D(480.0f, 270.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Text")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Text")
	TArray<FWarehouseBoardSection> Sections;

	/** Sections before this index go in the left column, the rest in the right one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Text")
	int32 LeftColumnCount = 1;

	/** Pages shown in turn (Sections / LeftColumnCount are used only when this is empty). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Text")
	TArray<FWarehouseBoardPage> Pages;

	/** Seconds each page stays up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Text", meta = (ClampMin = "3.0"))
	float PageSeconds = 15.0f;

	/** Shows this page now (the timer goes on from it). */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void ShowPage(int32 PageIndex);

	int32 GetPageCount() const { return Pages.Num(); }

	/** Use Look as set here instead of the Style's colours. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Look")
	bool bCustomLook = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Board|Look")
	FWarehouseBoardLook Look;

protected:
	virtual void BeginPlay() override;

private:
	/** Frame size and colour, screen size, then the text on the widget (creating it if needed). */
	void ApplyBoard();
	FWarehouseBoardLook GetStyleLook(FLinearColor& OutFrameColor, float& OutBorder, float& OutDepth) const;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> FrameMaterial;

	void NextPage();
	int32 CurrentPage = 0;
	FTimerHandle PageTimerHandle;
};
