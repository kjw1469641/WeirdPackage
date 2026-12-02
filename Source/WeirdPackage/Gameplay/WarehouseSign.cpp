// Copyright Epic Games, Inc. All Rights Reserved.

#include "WarehouseSign.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/KeyBindings.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/UI/PaperWidgetStyle.h"

namespace
{
	/** Widget pixels per cm of paper. */
	constexpr float SignPixelsPerCm = 8.0f;
}

TSharedRef<SWidget> UWarehouseSignWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		using namespace PaperStyle;
		UBorder* Sheet = Flat(WidgetTree, Paper, FMargin(0.0f));
		WidgetTree->RootWidget = Sheet;
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Sheet->SetContent(Row);
		USizeBox* BandSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BandSize->SetWidthOverride(56.0f);
		Band = Flat(WidgetTree, Red);
		BandSize->SetContent(Band);
		if (UHorizontalBoxSlot* BandSlot = Row->AddChildToHorizontalBox(BandSize))
		{
			BandSlot->SetVerticalAlignment(VAlign_Fill);
		}
		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UHorizontalBoxSlot* LinesSlot = Row->AddChildToHorizontalBox(Lines))
		{
			LinesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LinesSlot->SetVerticalAlignment(VAlign_Center);
			LinesSlot->SetPadding(FMargin(44.0f, 20.0f, 36.0f, 20.0f));
		}
		TitleText = Text(WidgetTree, FText::GetEmpty(), 104, Ink, true);
		Lines->AddChildToVerticalBox(TitleText);
		LineText = Text(WidgetTree, FText::GetEmpty(), 52, FadedInk);
		LineText->SetAutoWrapText(true);
		if (UVerticalBoxSlot* LineSlot = Lines->AddChildToVerticalBox(LineText))
		{
			LineSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
		}
	}
	return Super::RebuildWidget();
}

void UWarehouseSignWidget::SetContent(const FText& InTitle, const FText& InLine, const FLinearColor& InBand, float LineScale)
{
	if (!TitleText)
	{
		TakeWidget();
	}
	if (TitleText)
	{
		TitleText->SetText(InTitle);
		LineText->SetText(InLine);
		FSlateFontInfo LineFont = LineText->GetFont();
		LineFont.Size = FMath::RoundToInt(52.0f * FMath::Max(LineScale, 0.2f));
		LineText->SetFont(LineFont);
		LineText->SetVisibility(InLine.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		Band->SetBrushColor(InBand);
	}
}

AWarehouseSign::AWarehouseSign()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Shape(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ShapeMaterial = Shape.Succeeded() ? Shape.Object : nullptr;

	Backing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backing"));
	Backing->SetupAttachment(SceneRoot);
	Backing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CubeMesh.Succeeded())
	{
		Backing->SetStaticMesh(CubeMesh.Object);
	}

	Pole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));
	Pole->SetupAttachment(SceneRoot);
	Pole->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	if (CylinderMesh.Succeeded())
	{
		Pole->SetStaticMesh(CylinderMesh.Object);
	}

	Paper = CreateDefaultSubobject<UWidgetComponent>(TEXT("Paper"));
	Paper->SetupAttachment(SceneRoot);
	Paper->SetWidgetSpace(EWidgetSpace::World);
	Paper->SetWidgetClass(UWarehouseSignWidget::StaticClass());
	Paper->SetPivot(FVector2D(0.5f, 0.5f));
	Paper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Paper->SetCastShadow(false);

	PaperMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/TvTutorial/M_TvScreen.M_TvScreen")));
}

void AWarehouseSign::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLayout();
}

void AWarehouseSign::BeginPlay()
{
	Super::BeginPlay();
	ApplyLayout();
	if (!IsRunningDedicatedServer())
	{
		Paper->InitWidget();
		ApplyText();
	}
	if (bFirstDayOnly)
	{
		// The day arrives with the replicated GameState: look again until it is known (or give up after 15 s).
		GetWorldTimerManager().SetTimer(DayCheckTimer, this, &AWarehouseSign::ApplyDayVisibility, 0.5f, true, 0.0f);
	}
}

void AWarehouseSign::ApplyDayVisibility()
{
	const AWeirdPackageGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr;
	if (GameState && GameState->DeliveryDay > 0)
	{
		const bool bHide = GameState->DeliveryDay > 1;
		SetActorHiddenInGame(bHide);
		SetActorEnableCollision(!bHide);
		GetWorldTimerManager().ClearTimer(DayCheckTimer);
		return;
	}
	if (++DayChecks > 30)
	{
		GetWorldTimerManager().ClearTimer(DayCheckTimer);
	}
}

void AWarehouseSign::ApplyLayout()
{
	// A dark board 4 cm bigger all round behind the paper; the paper 1 cm in front of it (+X).
	const float Depth = 3.0f;
	Backing->SetRelativeLocation(FVector(-Depth * 0.5f, 0.0f, 0.0f));
	Backing->SetRelativeScale3D(FVector(Depth, Size.X + 8.0f, Size.Y + 8.0f) / 100.0f);
	if (ShapeMaterial)
	{
		if (UMaterialInstanceDynamic* Material = Backing->CreateDynamicMaterialInstance(0, ShapeMaterial))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.05f, 0.05f, 0.06f));
		}
		if (UMaterialInstanceDynamic* Material = Pole->CreateDynamicMaterialInstance(0, ShapeMaterial))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.32f, 0.34f));
		}
	}

	// The pole: from under the paper down to the floor (the actor origin is the paper's centre).
	const float PoleLength = FMath::Max(1.0f, static_cast<float>(GetActorLocation().Z) - Size.Y * 0.5f);
	Pole->SetVisibility(bStand);
	Pole->SetCollisionEnabled(bStand ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Pole->SetRelativeLocation(FVector(-Depth, 0.0f, -Size.Y * 0.5f - PoleLength * 0.5f));
	Pole->SetRelativeScale3D(FVector(0.06f, 0.06f, PoleLength / 100.0f));

	// Fewer widget pixels per cm print everything bigger on the same paper.
	const float PixelsPerCm = SignPixelsPerCm / FMath::Max(TextScale, 0.2f);
	const FVector2D DrawSize = Size * PixelsPerCm;
	Paper->SetDrawSize(DrawSize);
	Paper->SetRelativeLocation(FVector(1.0f, 0.0f, 0.0f));
	Paper->SetRelativeScale3D(FVector(1.0f, 1.0f / PixelsPerCm, 1.0f / PixelsPerCm));
	if (UMaterialInterface* Material = PaperMaterial.LoadSynchronous())
	{
		Paper->SetMaterial(0, Material);
	}
	Paper->SetTintColorAndOpacity(FLinearColor(Brightness, Brightness, Brightness, 1.0f));
}

void AWarehouseSign::ApplyText()
{
	if (UWarehouseSignWidget* Widget = Cast<UWarehouseSignWidget>(Paper->GetUserWidgetObject()))
	{
		Widget->SetContent(WPKeyBindings::ReplaceKeyLabels(Title), WPKeyBindings::ReplaceKeyLabels(Line), BandColor, LineScale);
	}
}
