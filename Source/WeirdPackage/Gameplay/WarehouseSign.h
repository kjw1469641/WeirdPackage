// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Actor.h"
#include "WarehouseSign.generated.h"

class UMaterialInterface;
class UStaticMeshComponent;
class UTextBlock;
class UBorder;
class UWidgetComponent;

/** The paper of a warehouse sign: a big line and a small one, a coloured band on the left. Built in code. */
UCLASS()
class WEIRDPACKAGE_API UWarehouseSignWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetContent(const FText& InTitle, const FText& InLine, const FLinearColor& InBand);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LineText;
	UPROPERTY(Transient) TObjectPtr<UBorder> Band;
};

/**
 * A short sign at a warehouse station (STORY.md section 5: "자리마다 안내문"): a big line and a small one on paper,
 * readable from the front (+X). Keys written in brackets show the player's own keys. Optionally on a pole (bStand).
 * Purely visual, every machine builds its own.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API AWarehouseSign : public AActor
{
	GENERATED_BODY()

public:
	AWarehouseSign();

	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UStaticMeshComponent> Backing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UStaticMeshComponent> Pole;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sign")
	TObjectPtr<UWidgetComponent> Paper;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	FText Line;

	/** Colour band on the left (red = must deliver, blue = optional, yellow = shop...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	FLinearColor BandColor = FLinearColor(0.78f, 0.21f, 0.17f);

	/** Paper size in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	FVector2D Size = FVector2D(120.0f, 60.0f);

	/** Stands on a pole down to the floor (the actor origin is the paper's centre). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	bool bStand = false;

	/** Paper brightness (the warehouse's manual exposure dims unlit widgets; the TV screen material is used). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign", meta = (ClampMin = "0.1"))
	float Brightness = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sign")
	TSoftObjectPtr<UMaterialInterface> PaperMaterial;

protected:
	virtual void BeginPlay() override;

private:
	void ApplyLayout();
	void ApplyText();

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;
};
