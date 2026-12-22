// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaModule.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

AVillaModule::AVillaModule()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	ModuleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ModuleRoot"));
	SetRootComponent(ModuleRoot);
	ModuleRoot->SetMobility(EComponentMobility::Static);

	EntryConnector = CreateDefaultSubobject<USceneComponent>(TEXT("EntryConnector"));
	EntryConnector->SetupAttachment(ModuleRoot);
	EntryConnector->SetMobility(EComponentMobility::Static);

	ExitConnector = CreateDefaultSubobject<USceneComponent>(TEXT("ExitConnector"));
	ExitConnector->SetupAttachment(ModuleRoot);
	ExitConnector->SetMobility(EComponentMobility::Static);

	DeliveryMarker = CreateDefaultSubobject<USceneComponent>(TEXT("DeliveryMarker"));
	DeliveryMarker->SetupAttachment(ModuleRoot);
	DeliveryMarker->SetMobility(EComponentMobility::Static);

	ModuleBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("ModuleBounds"));
	ModuleBounds->SetupAttachment(ModuleRoot);
	ModuleBounds->SetMobility(EComponentMobility::Static);
	ModuleBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ModuleBounds->SetHiddenInGame(true);

	FloorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FloorMesh"));
	FloorMesh->SetupAttachment(ModuleRoot);
	LeftWallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftWallMesh"));
	LeftWallMesh->SetupAttachment(ModuleRoot);
	RightWallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightWallMesh"));
	RightWallMesh->SetupAttachment(ModuleRoot);
	CeilingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CeilingMesh"));
	CeilingMesh->SetupAttachment(ModuleRoot);
	EndWallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EndWallMesh"));
	EndWallMesh->SetupAttachment(ModuleRoot);
	LeftWallAfterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftWallAfterMesh"));
	LeftWallAfterMesh->SetupAttachment(ModuleRoot);
	RightWallAfterMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightWallAfterMesh"));
	RightWallAfterMesh->SetupAttachment(ModuleRoot);
	FrontWallSecondMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FrontWallSecondMesh"));
	FrontWallSecondMesh->SetupAttachment(ModuleRoot);
	BackWallFirstMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BackWallFirstMesh"));
	BackWallFirstMesh->SetupAttachment(ModuleRoot);
	BackWallSecondMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BackWallSecondMesh"));
	BackWallSecondMesh->SetupAttachment(ModuleRoot);
	StairStepsMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("StairStepsMesh"));
	StairStepsMesh->SetupAttachment(ModuleRoot);
	FixedShellMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FixedShellMesh"));
	FixedShellMesh->SetupAttachment(ModuleRoot);
	StairDividerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StairDividerMesh"));
	StairDividerMesh->SetupAttachment(ModuleRoot);
	StairRampCollisionA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StairRampCollisionA"));
	StairRampCollisionA->SetupAttachment(ModuleRoot);
	StairRampCollisionB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StairRampCollisionB"));
	StairRampCollisionB->SetupAttachment(ModuleRoot);
	StairLandingCollision = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StairLandingCollision"));
	StairLandingCollision->SetupAttachment(ModuleRoot);
	DoorPanelsMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DoorPanelsMesh"));
	DoorPanelsMesh->SetupAttachment(ModuleRoot);
	DoorPanelsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DoorPanelsMesh->SetCanEverAffectNavigation(false);

	CeilingLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CeilingLight"));
	CeilingLight->SetupAttachment(ModuleRoot);
	CeilingLight->SetMobility(EComponentMobility::Movable);
	CeilingLight->SetLightColor(FLinearColor(1.0f, 0.91f, 0.78f));
	CeilingLight->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		FloorMesh->SetStaticMesh(CubeMesh.Object);
		LeftWallMesh->SetStaticMesh(CubeMesh.Object);
		RightWallMesh->SetStaticMesh(CubeMesh.Object);
		CeilingMesh->SetStaticMesh(CubeMesh.Object);
		EndWallMesh->SetStaticMesh(CubeMesh.Object);
		LeftWallAfterMesh->SetStaticMesh(CubeMesh.Object);
		RightWallAfterMesh->SetStaticMesh(CubeMesh.Object);
		FrontWallSecondMesh->SetStaticMesh(CubeMesh.Object);
		BackWallFirstMesh->SetStaticMesh(CubeMesh.Object);
		BackWallSecondMesh->SetStaticMesh(CubeMesh.Object);
		StairStepsMesh->SetStaticMesh(CubeMesh.Object);
		FixedShellMesh->SetStaticMesh(CubeMesh.Object);
		StairDividerMesh->SetStaticMesh(CubeMesh.Object);
		StairRampCollisionA->SetStaticMesh(CubeMesh.Object);
		StairRampCollisionB->SetStaticMesh(CubeMesh.Object);
		StairLandingCollision->SetStaticMesh(CubeMesh.Object);
		DoorPanelsMesh->SetStaticMesh(CubeMesh.Object);
	}

	UpdateBlockoutGeometry();
}

void AVillaModule::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateBlockoutGeometry();
}

FTransform AVillaModule::GetExitConnectorRelativeTransform() const
{
	return FTransform(FRotator(0.0f, ExitYawOffset, 0.0f), FVector(ModuleLength, 0.0f, VerticalRise));
}

FTransform AVillaModule::GetEntryConnectorRelativeTransform() const
{
	return FTransform(EntryRelativeRotation, EntryRelativeLocation);
}

FVillaModuleConnector AVillaModule::GetEntryConnectorDefinition() const
{
	FVillaModuleConnector Result;
	Result.ConnectorId = TEXT("Entry");
	Result.RelativeLocation = EntryRelativeLocation;
	Result.RelativeRotation = EntryRelativeRotation;
	Result.OpeningWidth = EntryOpeningWidth;
	Result.OpeningHeight = EntryOpeningHeight;
	Result.ConnectionType = EntryConnectionType;
	return Result;
}

TArray<FVillaModuleConnector> AVillaModule::GetExitConnectorDefinitions() const
{
	if (bTerminalModule)
	{
		return {};
	}
	if (!ExitConnectors.IsEmpty())
	{
		return ExitConnectors;
	}
	FVillaModuleConnector LegacyExit;
	LegacyExit.ConnectorId = TEXT("Exit_1");
	LegacyExit.RelativeLocation = FVector(ModuleLength, 0.0f, VerticalRise);
	LegacyExit.RelativeRotation = FRotator(0.0f, ExitYawOffset, 0.0f);
	LegacyExit.OpeningWidth = EntryOpeningWidth;
	LegacyExit.OpeningHeight = EntryOpeningHeight;
	LegacyExit.ConnectionType = EntryConnectionType;
	return {LegacyExit};
}

TArray<FTransform> AVillaModule::GetExitConnectorRelativeTransforms() const
{
	TArray<FTransform> Result;
	const TArray<FVillaModuleConnector> Definitions = GetExitConnectorDefinitions();
	Result.Reserve(Definitions.Num());
	for (const FVillaModuleConnector& Connector : Definitions)
	{
		Result.Emplace(Connector.RelativeRotation, Connector.RelativeLocation);
	}
	return Result;
}

FTransform AVillaModule::GetDeliveryMarkerRelativeTransform() const
{
	return FTransform(DeliveryMarkerRotation, DeliveryMarkerLocation);
}

FTransform AVillaModule::GetDoorZoneRelativeTransform(int32 DoorSlotIndex) const
{
	if (!DoorSlots.IsValidIndex(DoorSlotIndex))
	{
		return GetDeliveryMarkerRelativeTransform();
	}
	const FVillaDoorSlot& Slot = DoorSlots[DoorSlotIndex];
	const FVector Outward = Slot.RelativeRotation.Vector();
	// Delivery zones put their address text on local +Y, so turning the zone -90 makes the text face the corridor.
	return FTransform(
		Slot.RelativeRotation + FRotator(0.0f, -90.0f, 0.0f),
		Slot.RelativeLocation + Outward * DoorZoneDistance + FVector(0.0f, 0.0f, DeliveryMarkerLocation.Z));
}

FBox AVillaModule::GetPlacementBounds(const FTransform& RelativePlacement, float BoundsInset) const
{
	const TArray<FBox> BoundsList = GetPlacementBoundsList(RelativePlacement, BoundsInset);
	FBox CombinedBounds(EForceInit::ForceInit);
	for (const FBox& Bounds : BoundsList)
	{
		CombinedBounds += Bounds;
	}
	return CombinedBounds;
}

TArray<FBox> AVillaModule::GetPlacementBoundsList(const FTransform& RelativePlacement, float BoundsInset) const
{
	TArray<FBox> Result;
	const float SafeInset = FMath::Max(0.0f, BoundsInset);
	if (!OccupancyBoxes.IsEmpty())
	{
		Result.Reserve(OccupancyBoxes.Num());
		for (const FVillaModuleOccupancyBox& OccupancyBox : OccupancyBoxes)
		{
			const FVector SafeExtent(
				FMath::Max(OccupancyBox.Extent.X - SafeInset, 1.0f),
				FMath::Max(OccupancyBox.Extent.Y - SafeInset, 1.0f),
				FMath::Max(OccupancyBox.Extent.Z - SafeInset, 1.0f));
			const FTransform BoxTransform(OccupancyBox.RelativeRotation, OccupancyBox.RelativeCenter);
			Result.Add(FBox(-SafeExtent, SafeExtent).TransformBy(BoxTransform * RelativePlacement));
		}
		return Result;
	}

	const float HalfLength = FMath::Max(ModuleLength * 0.5f - SafeInset, 1.0f);
	const float HalfWidth = FMath::Max(ModuleWidth * 0.5f - SafeInset, 1.0f);
	const float TotalHeight = ModuleHeight + FMath::Abs(VerticalRise);
	const FVector LocalCenter(ModuleLength * 0.5f, 0.0f, FMath::Min(0.0f, VerticalRise) + TotalHeight * 0.5f);
	const FVector LocalExtent(HalfLength, HalfWidth, FMath::Max(TotalHeight * 0.5f - SafeInset, 1.0f));
	Result.Add(FBox(LocalCenter - LocalExtent, LocalCenter + LocalExtent).TransformBy(RelativePlacement));
	return Result;
}

void AVillaModule::ApplyGeneratedPlacement(FName ModuleId, int32 FloorIndex, FName DeliveryAddressId, const FText& DisplayAddress,
	const TArray<int32>& OpenExitConnectorIndices, const TArray<int32>& LabeledDoorSlots)
{
	// Only doors that received a unit number are drawn; other slots stay plain wall.
	DoorPanelsMesh->ClearInstances();
	for (const int32 SlotIndex : LabeledDoorSlots)
	{
		if (!DoorSlots.IsValidIndex(SlotIndex))
		{
			continue;
		}
		const FVillaDoorSlot& Slot = DoorSlots[SlotIndex];
		const float PanelThickness = DoorPanelThickness;
		const FVector PanelLocation = Slot.RelativeLocation
			+ Slot.RelativeRotation.Vector() * (PanelThickness * 0.5f)
			+ FVector(0.0f, 0.0f, DoorHeight * 0.5f);
		DoorPanelsMesh->AddInstance(FTransform(
			Slot.RelativeRotation,
			PanelLocation,
			FVector(PanelThickness / 100.0f, DoorWidth / 100.0f, DoorHeight / 100.0f)));
	}
	if (DoorPanelsMesh->GetInstanceCount() > 0)
	{
		if (UMaterialInterface* DoorBaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* DoorMaterial = UMaterialInstanceDynamic::Create(DoorBaseMaterial, this);
			DoorMaterial->SetVectorParameterValue(TEXT("Color"), DoorColor);
			DoorPanelsMesh->SetMaterial(0, DoorMaterial);
		}
	}

	GeneratedModuleId = ModuleId;
	GeneratedFloorIndex = FloorIndex;
	GeneratedDeliveryAddressId = DeliveryAddressId;
	GeneratedDisplayAddress = DisplayAddress;
	if (!bHasGeneratedConnectorState)
	{
		PrepareGeneratedConnectorState(OpenExitConnectorIndices);
		UpdateBlockoutGeometry();
	}
	BP_OnGeneratedPlacementApplied();
}

void AVillaModule::PrepareGeneratedConnectorState(const TArray<int32>& OpenExitConnectorIndices)
{
	GeneratedOpenExitConnectorIndices = OpenExitConnectorIndices;
	GeneratedOpenExitConnectorIndices.Sort();
	for (int32 Index = GeneratedOpenExitConnectorIndices.Num() - 1; Index > 0; --Index)
	{
		if (GeneratedOpenExitConnectorIndices[Index] == GeneratedOpenExitConnectorIndices[Index - 1])			
		{
			GeneratedOpenExitConnectorIndices.RemoveAt(Index);
		}
	}
	bHasGeneratedConnectorState = true;
}

void AVillaModule::UpdateBlockoutGeometry()
{
	const float SafeLength = FMath::Max(ModuleLength, 20.0f);
	const float SafeWidth = FMath::Max(ModuleWidth, 150.0f);
	const float SafeHeight = FMath::Max(ModuleHeight, 200.0f);
	const float SafeThickness = FMath::Max(SurfaceThickness, 5.0f);
	const float RampLength = FMath::Sqrt(FMath::Square(SafeLength) + FMath::Square(VerticalRise));
	const float RampPitch = FMath::RadiansToDegrees(FMath::Atan2(VerticalRise, SafeLength));
	const float AppliedConnectorOverlap = FMath::IsNearlyZero(VerticalRise) ? 0.0f : FloorConnectorOverlap;

	EntryConnector->SetRelativeTransform(GetEntryConnectorRelativeTransform());
	const TArray<FTransform> PreviewConnectors = GetExitConnectorRelativeTransforms();
	ExitConnector->SetRelativeTransform(PreviewConnectors.IsEmpty() ? GetExitConnectorRelativeTransform() : PreviewConnectors[0]);
	DeliveryMarker->SetRelativeTransform(GetDeliveryMarkerRelativeTransform());

	const float TotalBoundsHeight = SafeHeight + FMath::Abs(VerticalRise);
	ModuleBounds->SetRelativeLocation(FVector(SafeLength * 0.5f, 0.0f, FMath::Min(0.0f, VerticalRise) + TotalBoundsHeight * 0.5f));
	ModuleBounds->SetBoxExtent(FVector(SafeLength * 0.5f, SafeWidth * 0.5f, TotalBoundsHeight * 0.5f));

	const bool bBuildSteps = !FMath::IsNearlyZero(VerticalRise) && StairStyle != EVillaStairStyle::Ramp;
	ConfigureBlockoutMesh(FloorMesh, !bBuildSteps);
	FloorMesh->SetRelativeLocation(FVector(SafeLength * 0.5f, 0.0f, VerticalRise * 0.5f - SafeThickness * 0.5f));
	FloorMesh->SetRelativeRotation(FRotator(RampPitch, 0.0f, 0.0f));
	FloorMesh->SetRelativeScale3D(FVector((RampLength + AppliedConnectorOverlap * 2.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));

	StairStepsMesh->ClearInstances();
	StairStepsMesh->SetVisibility(bBuildSteps);
	StairStepsMesh->SetHiddenInGame(!bBuildSteps);
	StairStepsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StairStepsMesh->SetCastShadow(!UsesLegacyLighting());
	StairStepsMesh->SetMobility(EComponentMobility::Static);
	if (UMaterialInterface* Surface = GetSurfaceMaterial(StairStepsMesh))
	{
		StairStepsMesh->SetMaterial(0, Surface);
	}
	FixedShellMesh->ClearInstances();
	FixedShellMesh->SetVisibility(bBuildConnectorShell);
	FixedShellMesh->SetHiddenInGame(!bBuildConnectorShell);
	FixedShellMesh->SetCollisionEnabled(bBuildConnectorShell ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	FixedShellMesh->SetCollisionResponseToAllChannels(ECR_Block);
	FixedShellMesh->SetCastShadow(!UsesLegacyLighting());
	FixedShellMesh->SetMobility(EComponentMobility::Static);
	if (UMaterialInterface* Surface = GetSurfaceMaterial(FixedShellMesh))
	{
		FixedShellMesh->SetMaterial(0, Surface);
	}
	ConfigureBlockoutMesh(StairDividerMesh, false);
	auto ConfigureHiddenRamp = [](UStaticMeshComponent* RampComponent, bool bEnabled, const FVector& Location,
		const FRotator& Rotation, const FVector& Scale)
	{
		RampComponent->SetVisibility(false);
		RampComponent->SetHiddenInGame(true);
		RampComponent->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		RampComponent->SetCollisionResponseToAllChannels(ECR_Block);
		RampComponent->SetCastShadow(false);
		RampComponent->SetMobility(EComponentMobility::Static);
		RampComponent->SetRelativeLocation(Location);
		RampComponent->SetRelativeRotation(Rotation);
		RampComponent->SetRelativeScale3D(Scale);
	};
	ConfigureHiddenRamp(StairRampCollisionA, false, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector);
	ConfigureHiddenRamp(StairRampCollisionB, false, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector);
	ConfigureHiddenRamp(StairLandingCollision, false, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector);

	if (bBuildSteps)
	{
		auto AddSolidStep = [this, SafeThickness](const FVector& CenterXY, float SizeX, float SizeY, float TopZ)
		{
			const float BlockHeight = FMath::Max(TopZ + SafeThickness, SafeThickness);
			const FVector Location(CenterXY.X, CenterXY.Y, (TopZ - SafeThickness) * 0.5f);
			const FVector Scale(SizeX / 100.0f, SizeY / 100.0f, BlockHeight / 100.0f);
			StairStepsMesh->AddInstance(FTransform(FRotator::ZeroRotator, Location, Scale));
		};

		if (StairStyle == EVillaStairStyle::SplitLevel)
		{
			// Flight, flat landing corridor at half height (doors live here), flight.
			const int32 StepsPerFlight = FMath::Max(4, StairStepCount / 2);
			const float FlightLength = FMath::Clamp(SafeLength * 0.25f, 300.0f, 600.0f);
			const float LandingEnd = SafeLength - FlightLength;
			const float HalfRise = VerticalRise * 0.5f;
			const float StepDepth = FlightLength / static_cast<float>(StepsPerFlight);
			for (int32 StepIndex = 0; StepIndex < StepsPerFlight; ++StepIndex)
			{
				const float FirstTop = HalfRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepsPerFlight);
				AddSolidStep(FVector((StepIndex + 0.5f) * StepDepth, 0.0f, 0.0f), StepDepth + 1.0f, SafeWidth, FirstTop);
				const float SecondTop = HalfRise + HalfRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepsPerFlight);
				AddSolidStep(FVector(LandingEnd + (StepIndex + 0.5f) * StepDepth, 0.0f, 0.0f), StepDepth + 1.0f, SafeWidth, SecondTop);
			}
			AddSolidStep(FVector((FlightLength + LandingEnd) * 0.5f, 0.0f, 0.0f), LandingEnd - FlightLength + 1.0f, SafeWidth, HalfRise);
			const float FlightRampLength = FMath::Sqrt(FMath::Square(FlightLength) + FMath::Square(HalfRise));
			const float FlightPitch = FMath::RadiansToDegrees(FMath::Atan2(HalfRise, FlightLength));
			ConfigureHiddenRamp(
				StairRampCollisionA,
				true,
				FVector(FlightLength * 0.5f, 0.0f, HalfRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(FlightPitch, 0.0f, 0.0f),
				FVector((FlightRampLength + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
			ConfigureHiddenRamp(
				StairRampCollisionB,
				true,
				FVector(LandingEnd + FlightLength * 0.5f, 0.0f, HalfRise + HalfRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(FlightPitch, 0.0f, 0.0f),
				FVector((FlightRampLength + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
			ConfigureHiddenRamp(
				StairLandingCollision,
				true,
				FVector((FlightLength + LandingEnd) * 0.5f, 0.0f, HalfRise - SafeThickness * 0.5f + 2.0f),
				FRotator::ZeroRotator,
				FVector((LandingEnd - FlightLength + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
		}
		else if (StairStyle == EVillaStairStyle::HalfTurn)
		{
			const int32 StepsPerFlight = FMath::Max(4, StairStepCount / 2);
			const float LandingDepth = FMath::Clamp(SafeLength * 0.22f, 160.0f, 300.0f);
			const float FlightLength = SafeLength - LandingDepth;
			// The two flights meet on the module centerline. A tiny overlap hides
			// floating-point/render seams and also keeps the invisible walk ramps
			// continuous when the player crosses the middle edge.
			constexpr float FlightSeamOverlap = 2.0f;
			const float FlightWidth = SafeWidth * 0.5f + FlightSeamOverlap * 0.5f;
			const float FlightCenterY = SafeWidth * 0.25f;
			const float StepDepth = FlightLength / static_cast<float>(StepsPerFlight);
			const float HalfRise = VerticalRise * 0.5f;

			for (int32 StepIndex = 0; StepIndex < StepsPerFlight; ++StepIndex)
			{
				const float FirstTop = HalfRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepsPerFlight);
				AddSolidStep(FVector((StepIndex + 0.5f) * StepDepth, -FlightCenterY, 0.0f), StepDepth + 1.0f, FlightWidth, FirstTop);
				const float SecondTop = HalfRise + HalfRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepsPerFlight);
				AddSolidStep(FVector(FlightLength - (StepIndex + 0.5f) * StepDepth, FlightCenterY, 0.0f), StepDepth + 1.0f, FlightWidth, SecondTop);
			}
			AddSolidStep(FVector(FlightLength + LandingDepth * 0.5f, 0.0f, 0.0f), LandingDepth, SafeWidth, HalfRise);
			const float FlightRampLength = FMath::Sqrt(FMath::Square(FlightLength) + FMath::Square(HalfRise));
			const float FlightPitch = FMath::RadiansToDegrees(FMath::Atan2(HalfRise, FlightLength));
			ConfigureHiddenRamp(
				StairRampCollisionA,
				true,
				FVector(FlightLength * 0.5f, -FlightCenterY, HalfRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(FlightPitch, 0.0f, 0.0f),
				FVector((FlightRampLength + 4.0f) / 100.0f, FlightWidth / 100.0f, SafeThickness / 100.0f));
			ConfigureHiddenRamp(
				StairRampCollisionB,
				true,
				FVector(FlightLength * 0.5f, FlightCenterY, HalfRise + HalfRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(-FlightPitch, 0.0f, 0.0f),
				FVector((FlightRampLength + 4.0f) / 100.0f, FlightWidth / 100.0f, SafeThickness / 100.0f));
			ConfigureHiddenRamp(
				StairLandingCollision,
				true,
				FVector(FlightLength + LandingDepth * 0.5f, 0.0f, HalfRise - SafeThickness * 0.5f + 2.0f),
				FRotator::ZeroRotator,
				FVector((LandingDepth + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
		}
		else if (StairStyle == EVillaStairStyle::Grand)
		{
			const int32 StepCount = FMath::Max(4, StairStepCount);
			const float LandingDepth = FMath::Clamp(SafeLength * 0.2f, 240.0f, 360.0f);
			const float FlightLength = SafeLength - LandingDepth;
			const float StepDepth = FlightLength / static_cast<float>(StepCount);
			for (int32 StepIndex = 0; StepIndex < StepCount; ++StepIndex)
			{
				const float TopZ = VerticalRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepCount);
				AddSolidStep(FVector((StepIndex + 0.5f) * StepDepth, 0.0f, 0.0f), StepDepth + 1.0f, SafeWidth, TopZ);
			}
			AddSolidStep(
				FVector(FlightLength + LandingDepth * 0.5f, 0.0f, 0.0f),
				LandingDepth,
				SafeWidth,
				VerticalRise);

			const float GrandRampLength = FMath::Sqrt(FMath::Square(FlightLength) + FMath::Square(VerticalRise));
			const float GrandRampPitch = FMath::RadiansToDegrees(FMath::Atan2(VerticalRise, FlightLength));
			ConfigureHiddenRamp(
				StairRampCollisionA,
				true,
				FVector(FlightLength * 0.5f, 0.0f, VerticalRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(GrandRampPitch, 0.0f, 0.0f),
				FVector((GrandRampLength + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
			ConfigureHiddenRamp(
				StairLandingCollision,
				true,
				FVector(FlightLength + LandingDepth * 0.5f, 0.0f, VerticalRise - SafeThickness * 0.5f + 2.0f),
				FRotator::ZeroRotator,
				FVector((LandingDepth + 4.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
		}
		else
		{
			const int32 StepCount = FMath::Max(4, StairStepCount);
			const float StepDepth = SafeLength / static_cast<float>(StepCount);
			for (int32 StepIndex = 0; StepIndex < StepCount; ++StepIndex)
			{
				const float TopZ = VerticalRise * static_cast<float>(StepIndex + 1) / static_cast<float>(StepCount);
				AddSolidStep(FVector((StepIndex + 0.5f) * StepDepth, 0.0f, 0.0f), StepDepth + 1.0f, SafeWidth, TopZ);
			}
			ConfigureHiddenRamp(
				StairRampCollisionA,
				true,
				FVector(SafeLength * 0.5f, 0.0f, VerticalRise * 0.5f - SafeThickness * 0.5f + 2.0f),
				FRotator(RampPitch, 0.0f, 0.0f),
				FVector((RampLength + AppliedConnectorOverlap * 2.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
		}
	}

	if (bBuildConnectorShell)
	{
		RebuildFixedConnectorShell(SafeLength, SafeWidth, SafeHeight, SafeThickness);
		ConfigureBlockoutMesh(LeftWallMesh, false);
		ConfigureBlockoutMesh(LeftWallAfterMesh, false);
		ConfigureBlockoutMesh(RightWallMesh, false);
		ConfigureBlockoutMesh(RightWallAfterMesh, false);
	}
	else
	{
		const float SideWallCenter = SafeWidth * 0.5f - SafeThickness * 0.5f;
		const float RampWallHeight = SafeHeight + FMath::Abs(VerticalRise);
		const float RampWallCenterZ = FMath::Min(0.0f, VerticalRise) + RampWallHeight * 0.5f;
		ConfigureBlockoutMesh(LeftWallMesh, bHasLeftWall);
		LeftWallMesh->SetRelativeLocation(FVector(SafeLength * 0.5f, -SideWallCenter, RampWallCenterZ));
		LeftWallMesh->SetRelativeRotation(FRotator::ZeroRotator);
		LeftWallMesh->SetRelativeScale3D(FVector(SafeLength / 100.0f, SafeThickness / 100.0f, RampWallHeight / 100.0f));
		ConfigureBlockoutMesh(LeftWallAfterMesh, false);
		ConfigureBlockoutMesh(RightWallMesh, bHasRightWall);
		RightWallMesh->SetRelativeLocation(FVector(SafeLength * 0.5f, SideWallCenter, RampWallCenterZ));
		RightWallMesh->SetRelativeRotation(FRotator::ZeroRotator);
		RightWallMesh->SetRelativeScale3D(FVector(SafeLength / 100.0f, SafeThickness / 100.0f, RampWallHeight / 100.0f));
		ConfigureBlockoutMesh(RightWallAfterMesh, false);
	}

	ConfigureBlockoutMesh(CeilingMesh, bHasCeiling);
	if (StairStyle == EVillaStairStyle::HalfTurn && !FMath::IsNearlyZero(VerticalRise))
	{
		CeilingMesh->SetRelativeLocation(FVector(SafeLength * 0.5f, 0.0f, VerticalRise + SafeHeight));
		CeilingMesh->SetRelativeRotation(FRotator::ZeroRotator);
		CeilingMesh->SetRelativeScale3D(FVector(SafeLength / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
	}
	else
	{
		CeilingMesh->SetRelativeLocation(FVector(SafeLength * 0.5f, 0.0f, VerticalRise * 0.5f + SafeHeight));
		CeilingMesh->SetRelativeRotation(FRotator(RampPitch, 0.0f, 0.0f));
		CeilingMesh->SetRelativeScale3D(FVector((RampLength + AppliedConnectorOverlap * 2.0f) / 100.0f, SafeWidth / 100.0f, SafeThickness / 100.0f));
	}

	if (bBuildConnectorShell)
	{
		ConfigureBlockoutMesh(EndWallMesh, false);
		ConfigureBlockoutMesh(FrontWallSecondMesh, false);
		ConfigureBlockoutMesh(BackWallFirstMesh, false);
		ConfigureBlockoutMesh(BackWallSecondMesh, false);
	}
	else if (bBuildSteps && StairStyle == EVillaStairStyle::HalfTurn)
	{
		// The turn happens at the far landing, so this side must always be sealed.
		ConfigureBlockoutMesh(EndWallMesh, true);
		EndWallMesh->SetRelativeLocation(FVector(SafeLength - SafeThickness * 0.5f, 0.0f, TotalBoundsHeight * 0.5f));
		EndWallMesh->SetRelativeRotation(FRotator::ZeroRotator);
		EndWallMesh->SetRelativeScale3D(FVector(SafeThickness / 100.0f, SafeWidth / 100.0f, TotalBoundsHeight / 100.0f));
		ConfigureBlockoutMesh(FrontWallSecondMesh, false);
		ConfigureBlockoutMesh(BackWallFirstMesh, false);
		ConfigureBlockoutMesh(BackWallSecondMesh, false);
	}
	else if (bBuildSteps && StairStyle == EVillaStairStyle::Grand)
	{
		ConfigureBlockoutMesh(EndWallMesh, false);
		ConfigureBlockoutMesh(FrontWallSecondMesh, false);
		ConfigureBlockoutMesh(BackWallFirstMesh, false);
		ConfigureBlockoutMesh(BackWallSecondMesh, false);
	}
	else
	{
		ConfigureBlockoutMesh(EndWallMesh, bClosesExit);
		EndWallMesh->SetRelativeLocation(FVector(SafeLength - SafeThickness * 0.5f, 0.0f, VerticalRise + SafeHeight * 0.5f));
		EndWallMesh->SetRelativeRotation(FRotator(0.0f, ExitYawOffset, 0.0f));
		EndWallMesh->SetRelativeScale3D(FVector(SafeThickness / 100.0f, SafeWidth / 100.0f, SafeHeight / 100.0f));
		ConfigureBlockoutMesh(FrontWallSecondMesh, false);
		ConfigureBlockoutMesh(BackWallFirstMesh, false);
		ConfigureBlockoutMesh(BackWallSecondMesh, false);
	}

	UpdateCeilingLights(SafeLength, SafeWidth, SafeHeight);
}

bool AVillaModule::UsesLegacyLighting()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	static const bool bLegacy = FParse::Param(FCommandLine::Get(), TEXT("WPVillaLightsOld"));
	return bLegacy;
#endif
}

TArray<UPointLightComponent*> AVillaModule::GetCeilingLights() const
{
	TArray<UPointLightComponent*> Lights;
	if (CeilingLight)
	{
		Lights.Add(CeilingLight);
	}
	for (UPointLightComponent* Light : ExtraCeilingLights)
	{
		if (Light)
		{
			Lights.Add(Light);
		}
	}
	return Lights;
}

void AVillaModule::UpdateCeilingLights(float SafeLength, float SafeWidth, float SafeHeight)
{
	const bool bLegacy = UsesLegacyLighting();
	float IntensityScale = 1.0f;
	float RadiusScale = CeilingLightRadiusScale;
#if !UE_BUILD_SHIPPING
	// Tuning without a rebuild: "-WPVillaLightScale=1.5 -WPVillaLightRadius=1.3".
	FParse::Value(FCommandLine::Get(), TEXT("WPVillaLightScale="), IntensityScale);
	FParse::Value(FCommandLine::Get(), TEXT("WPVillaLightRadius="), RadiusScale);
#endif
	const float Intensity = bHasCeilingLight ? CeilingLightIntensity * CeilingLightBrightness * IntensityScale : 0.0f;
	auto SetUpLamp = [&](UPointLightComponent* Light, const FVector& Location, float Radius)
	{
		Light->SetVisibility(bHasCeilingLight);
		Light->SetLightColor(CeilingLightColor);
		Light->SetIntensity(Intensity);
		Light->SetAttenuationRadius(Radius);
		Light->SetRelativeLocation(Location);
		Light->SetCastShadows(!bLegacy && bCeilingLightShadows);
		Light->MaxDrawDistance = bLegacy ? 0.0f : CeilingLightMaxDrawDistance;
		Light->MaxDistanceFadeRange = FMath::Min(500.0f, Light->MaxDrawDistance * 0.25f);
		Light->MarkRenderStateDirty();
	};

	int32 Columns = 1;
	int32 Rows = 1;
	if (!bLegacy)
	{
		const int32 MaxLamps = FMath::Max(1, MaxCeilingLights);
		Columns = FMath::Clamp(FMath::RoundToInt(SafeLength / CeilingLightSpacing), 1, MaxLamps);
		Rows = FMath::Clamp(FMath::RoundToInt(SafeWidth / CeilingLightSpacing), 1, MaxLamps);
		while (Columns * Rows > MaxLamps && Rows > 1)
		{
			--Rows;
		}
		Columns = FMath::Min(Columns, MaxLamps / Rows);
	}

	// Extra lamps exist only in play: components made here in the editor would pile up on every construction rerun.
	const UWorld* World = GetWorld();
	const int32 ExtraCount = World && World->IsGameWorld() ? Columns * Rows - 1 : 0;
	while (ExtraCeilingLights.Num() > ExtraCount)
	{
		if (UPointLightComponent* Light = ExtraCeilingLights.Pop())
		{
			Light->DestroyComponent();
		}
	}
	while (ExtraCeilingLights.Num() < ExtraCount)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(ModuleRoot);
		Light->RegisterComponent();
		ExtraCeilingLights.Add(Light);
	}

	if (bLegacy)
	{
		SetUpLamp(CeilingLight, FVector(SafeLength * 0.5f, 0.0f, VerticalRise * 0.5f + SafeHeight - 35.0f),
			FMath::Max(SafeLength, SafeWidth) * 0.9f * CeilingLightReach);
		return;
	}

	// Lamps hang 35 cm under the ceiling, which follows the ramp (a half-turn stair has a flat ceiling at the top).
	const bool bFlatTopCeiling = StairStyle == EVillaStairStyle::HalfTurn && !FMath::IsNearlyZero(VerticalRise);
	const float LampDrop = SafeHeight - 35.0f + (bFlatTopCeiling ? FMath::Abs(VerticalRise) : 0.0f);
	const float PatchLength = SafeLength / Columns;
	const float PatchWidth = SafeWidth / Rows;
	const float Radius = RadiusScale * FMath::Sqrt(FMath::Square(PatchLength * 0.5f) + FMath::Square(PatchWidth * 0.5f) + FMath::Square(LampDrop));
	const TArray<UPointLightComponent*> Lamps = GetCeilingLights();
	for (int32 Index = 0; Index < Lamps.Num() && Index < Columns * Rows; ++Index)
	{
		const float X = (Index % Columns + 0.5f) * PatchLength;
		const float Y = -SafeWidth * 0.5f + (Index / Columns + 0.5f) * PatchWidth;
		const float CeilingZ = bFlatTopCeiling ? VerticalRise + SafeHeight : VerticalRise * X / SafeLength + SafeHeight;
		SetUpLamp(Lamps[Index], FVector(X, Y, CeilingZ - 35.0f), Radius);
	}
}

void AVillaModule::RebuildFixedConnectorShell(float SafeLength, float SafeWidth, float SafeHeight, float SafeThickness)
{
	enum class EWallFace : uint8
	{
		Back,
		Front,
		Left,
		Right
	};
	struct FWallOpening
	{
		float CenterU = 0.0f;
		float MinZ = 0.0f;
		float Width = 600.0f;
		float Height = 400.0f;
	};

	TArray<FWallOpening> OpeningsByFace[4];
	auto AddConnectorOpening = [&](const FVillaModuleConnector& Connector)
	{
		const FVector& Location = Connector.RelativeLocation;
		const float Distances[4] = {
			FMath::Abs(Location.X),
			FMath::Abs(Location.X - SafeLength),
			FMath::Abs(Location.Y + SafeWidth * 0.5f),
			FMath::Abs(Location.Y - SafeWidth * 0.5f)
		};
		int32 BestFace = 0;
		for (int32 FaceIndex = 1; FaceIndex < 4; ++FaceIndex)
		{
			if (Distances[FaceIndex] < Distances[BestFace])
			{
				BestFace = FaceIndex;
			}
		}
		FWallOpening& Opening = OpeningsByFace[BestFace].AddDefaulted_GetRef();
		Opening.CenterU = BestFace <= static_cast<int32>(EWallFace::Front) ? Location.Y : Location.X;
		Opening.MinZ = Location.Z;
		Opening.Width = FMath::Max(100.0f, Connector.OpeningWidth);
		Opening.Height = FMath::Max(100.0f, Connector.OpeningHeight);
	};

	// The entry is always open: on the root it is the villa's only exterior
	// door, and on every other module it is connected to its parent.
	AddConnectorOpening(GetEntryConnectorDefinition());
	const TArray<FVillaModuleConnector> ExitDefinitions = GetExitConnectorDefinitions();
	for (int32 ExitIndex = 0; ExitIndex < ExitDefinitions.Num(); ++ExitIndex)
	{
		// Editor previews expose every declared socket. Runtime-generated modules
		// expose only sockets confirmed by the proxy plan; unused sockets remain
		// solid pieces of this module's own shell instead of separate end caps.
		if (!bHasGeneratedConnectorState || GeneratedOpenExitConnectorIndices.Contains(ExitIndex))
		{
			AddConnectorOpening(ExitDefinitions[ExitIndex]);
		}
	}

	const float WallBottomZ = FMath::Min(0.0f, VerticalRise);
	const float WallTopZ = FMath::Max(SafeHeight, VerticalRise + SafeHeight);
	auto AddFace = [&](EWallFace Face, float MinU, float MaxU)
	{
		const int32 FaceIndex = static_cast<int32>(Face);
		TArray<float> UCuts = {MinU, MaxU};
		TArray<float> ZCuts = {WallBottomZ, WallTopZ};
		for (const FWallOpening& Opening : OpeningsByFace[FaceIndex])
		{
			UCuts.Add(FMath::Clamp(Opening.CenterU - Opening.Width * 0.5f, MinU, MaxU));
			UCuts.Add(FMath::Clamp(Opening.CenterU + Opening.Width * 0.5f, MinU, MaxU));
			ZCuts.Add(FMath::Clamp(Opening.MinZ, WallBottomZ, WallTopZ));
			ZCuts.Add(FMath::Clamp(Opening.MinZ + Opening.Height, WallBottomZ, WallTopZ));
		}
		UCuts.Sort();
		ZCuts.Sort();

		for (int32 UIndex = 0; UIndex + 1 < UCuts.Num(); ++UIndex)
		{
			const float CellMinU = UCuts[UIndex];
			const float CellMaxU = UCuts[UIndex + 1];
			if (CellMaxU - CellMinU <= 1.0f)
			{
				continue;
			}
			for (int32 ZIndex = 0; ZIndex + 1 < ZCuts.Num(); ++ZIndex)
			{
				const float CellMinZ = ZCuts[ZIndex];
				const float CellMaxZ = ZCuts[ZIndex + 1];
				if (CellMaxZ - CellMinZ <= 1.0f)
				{
					continue;
				}
				const float CenterU = (CellMinU + CellMaxU) * 0.5f;
				const float CenterZ = (CellMinZ + CellMaxZ) * 0.5f;
				bool bInsideOpening = false;
				for (const FWallOpening& Opening : OpeningsByFace[FaceIndex])
				{
					if (CenterU > Opening.CenterU - Opening.Width * 0.5f
						&& CenterU < Opening.CenterU + Opening.Width * 0.5f
						&& CenterZ > Opening.MinZ
						&& CenterZ < Opening.MinZ + Opening.Height)
					{
						bInsideOpening = true;
						break;
					}
				}
				if (bInsideOpening)
				{
					continue;
				}

				const float SizeU = CellMaxU - CellMinU;
				const float SizeZ = CellMaxZ - CellMinZ;
				FVector Location;
				FVector Scale;
				if (Face == EWallFace::Back || Face == EWallFace::Front)
				{
					Location = FVector(
						Face == EWallFace::Back ? SafeThickness * 0.5f : SafeLength - SafeThickness * 0.5f,
						CenterU,
						CenterZ);
					Scale = FVector(SafeThickness / 100.0f, SizeU / 100.0f, SizeZ / 100.0f);
				}
				else
				{
					Location = FVector(
						CenterU,
						Face == EWallFace::Left ? -SafeWidth * 0.5f + SafeThickness * 0.5f : SafeWidth * 0.5f - SafeThickness * 0.5f,
						CenterZ);
					Scale = FVector(SizeU / 100.0f, SafeThickness / 100.0f, SizeZ / 100.0f);
				}
				FixedShellMesh->AddInstance(FTransform(FRotator::ZeroRotator, Location, Scale));
			}
		}
	};

	AddFace(EWallFace::Back, -SafeWidth * 0.5f, SafeWidth * 0.5f);
	AddFace(EWallFace::Front, -SafeWidth * 0.5f, SafeWidth * 0.5f);
	AddFace(EWallFace::Left, 0.0f, SafeLength);
	AddFace(EWallFace::Right, 0.0f, SafeLength);
}

void AVillaModule::ConfigureBlockoutMesh(UStaticMeshComponent* MeshComponent, bool bVisible) const
{
	if (!MeshComponent)
	{
		return;
	}

	MeshComponent->SetVisibility(bVisible);
	MeshComponent->SetHiddenInGame(!bVisible);
	MeshComponent->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	// Villa surfaces block the lamps, so each lamp's light stays in its own room.
	MeshComponent->SetCastShadow(!UsesLegacyLighting());
	MeshComponent->SetMobility(EComponentMobility::Static);
	if (UMaterialInterface* Surface = GetSurfaceMaterial(MeshComponent))
	{
		MeshComponent->SetMaterial(0, Surface);
	}
}

UMaterialInterface* AVillaModule::GetSurfaceMaterial(const UStaticMeshComponent* MeshComponent) const
{
	if (!bInteriorColors)
	{
		return BlockoutMaterial;
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base)
	{
		return BlockoutMaterial;
	}
	const bool bFloor = MeshComponent == FloorMesh || MeshComponent == StairStepsMesh;
	const bool bCeiling = MeshComponent == CeilingMesh;
	UMaterialInstanceDynamic* Surface = UMaterialInstanceDynamic::Create(Base, const_cast<AVillaModule*>(this));
	Surface->SetVectorParameterValue(TEXT("Color"), bFloor ? InteriorFloorColor : bCeiling ? InteriorCeilingColor : InteriorWallColor);
	return Surface;
}
