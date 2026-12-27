// Copyright Epic Games, Inc. All Rights Reserved.

#include "VillaCorridorHazards.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "VillaLayoutGenerator.h"
#include "VillaModule.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/PackageEnvironmentVolume.h"
#include "WeirdPackage/Gameplay/Neighborhood/YardHazard.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

namespace
{
	/** Capsule centre below the floor by this much = fallen through. Packages use the smaller value. */
	constexpr float VillaFallDepth = 60.0f;
	/** Ground floor fall: the body put back by the hole sinks down away from it. */
	constexpr float VillaEdgeRagdollSpeed = 100.0f;
	constexpr float VillaPackageFallDepth = 30.0f;
	/** Margin kept between a landing point and the module's walls and ends. */
	constexpr float VillaLandingMargin = 90.0f;
	constexpr float VillaCreakShakeTime = 0.6f;

	// Sizes the floor meshes were made in (build_villa_floors.py).
	constexpr float FloorMeshWidth = 600.0f;
	constexpr float CrackMeshLength = 340.0f;
	constexpr float HoleMeshLength = 900.0f;
	constexpr float BridgeMeshWidth = 34.0f;
	constexpr float WetMeshLength = 300.0f;
	constexpr float HoleEdgeStrip = 36.0f;
	/** Where the ceiling drips onto the wet mesh; it always has a puddle there. */
	const FVector2D WetMeshLeaks[] = {FVector2D(150.0f, -40.0f), FVector2D(176.0f, 8.0f)};
}

AVillaCorridorHazards::AVillaCorridorHazards()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	HazardRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HazardRoot"));
	SetRootComponent(HazardRoot);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Darkness(TEXT("/Game/Villa/Materials/M_VillaDarkness.M_VillaDarkness"));
	if (Darkness.Succeeded())
	{
		BlackoutDarknessMaterial = Darkness.Object;
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Crack(TEXT("/Game/Villa/Floors/SM_FloorCrack.SM_FloorCrack"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Edge(TEXT("/Game/Villa/Floors/SM_HoleEdge.SM_HoleEdge"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ledge(TEXT("/Game/Villa/Floors/SM_HoleLedge.SM_HoleLedge"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Pit(TEXT("/Game/Villa/Floors/SM_HolePit.SM_HolePit"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Bridge(TEXT("/Game/Villa/Floors/SM_HoleBridge.SM_HoleBridge"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Wet(TEXT("/Game/Villa/Floors/SM_FloorWet.SM_FloorWet"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Stain(TEXT("/Game/Villa/Floors/SM_CeilingStain.SM_CeilingStain"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sign(TEXT("/Game/Villa/Floors/SM_WetFloorSign.SM_WetFloorSign"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Slab(TEXT("/Game/Villa/Floors/M_FloorCrackSlab.M_FloorCrackSlab"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Drop(TEXT("/Game/Villa/Floors/MI_Floor_Drop.MI_Floor_Drop"));
	FloorCrackMesh = Crack.Object;
	HoleEdgeMesh = Edge.Object;
	HoleLedgeMesh = Ledge.Object;
	HolePitMesh = Pit.Object;
	HoleBridgeMesh = Bridge.Object;
	FloorWetMesh = Wet.Object;
	CeilingStainMesh = Stain.Object;
	WetFloorSignMesh = Sign.Object;
	CrackSlabMaterial = Slab.Object;
	DropMaterial = Drop.Object;
}

void AVillaCorridorHazards::Configure(AVillaLayoutGenerator* InGenerator, int32 InPlacementIndex, int32 InLevelIndex,
	int32 InHazardLevel, const TArray<FVillaHazardEntry>& InEntries)
{
	Generator = InGenerator;
	PlacementIndex = InPlacementIndex;
	LevelIndex = InLevelIndex;
	HazardLevel = FMath::Clamp(InHazardLevel, 1, 3);
	Entries = InEntries;
}

void AVillaCorridorHazards::BeginPlay()
{
	Super::BeginPlay();
	ApplyToModule();
}

void AVillaCorridorHazards::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearPieces();
	if (AVillaModule* Module = AppliedModule.Get())
	{
		Module->FloorMesh->SetVisibility(true);
		Module->FloorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (IsValid(DarkVolume))
	{
		DarkVolume->Destroy();
	}
	StunnedCharacters.Reset();
	ApplyStunMovement();
	Super::EndPlay(EndPlayReason);
}

void AVillaCorridorHazards::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Modules are local actors that may appear (or be rebuilt) after this hazard arrived.
	ApplyToModule();
	UpdateDarkSounds(DeltaSeconds);
	UpdateLeaks(DeltaSeconds);

	if (HasAuthority() && AppliedModule.IsValid())
	{
		UpdateFloorTraps(DeltaSeconds);
		UpdateSlippery();
		UpdateFalls();
		UpdateStuns();
	}

	// Creaking slabs tremble a little.
	for (auto It = ShakeTimeLeft.CreateIterator(); It; ++It)
	{
		It->Value -= DeltaSeconds;
		const int32 EntryIndex = It->Key;
		if (TrapSlabs.IsValidIndex(EntryIndex) && TrapSlabs[EntryIndex])
		{
			const FVector Base = TrapSlabs[EntryIndex]->GetRelativeLocation();
			const float Jitter = It->Value > 0.0f ? FMath::Sin(It->Value * 90.0f) * 1.2f : 0.0f;
			TrapSlabs[EntryIndex]->SetRelativeLocation(FVector(Base.X, Base.Y, Jitter));
		}
		if (It->Value <= 0.0f)
		{
			It.RemoveCurrent();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Local module reshaping

void AVillaCorridorHazards::ApplyToModule()
{
	AVillaModule* Module = IsValid(Generator) ? Generator->FindSpawnedModule(PlacementIndex) : nullptr;
	if (!Module || Module == AppliedModule.Get())
	{
		return;
	}
	AppliedModule = Module;
	SetActorTransform(Module->GetActorTransform());
	ModuleLength = Module->ModuleLength;
	ModuleWidth = Module->ModuleWidth;
	FloorThickness = Module->SurfaceThickness;
	ModuleHeight = Module->ModuleHeight;

	const bool bBlackout = Entries.ContainsByPredicate([](const FVillaHazardEntry& Entry) { return Entry.Type == EVillaHazardType::Blackout; });
	// The dead corridor's lamps go out and darkness fills it (BuildDarkness). The two patches below are the old
	// lighting's, kept only for "-WPVillaLightsOld" comparisons.
	if (bBlackout)
	{
		for (UPointLightComponent* Light : Module->GetCeilingLights())
		{
			Light->SetIntensity(0.0f);
			Light->SetVisibility(false);
		}
	}
	const bool bLegacyLighting = AVillaModule::UsesLegacyLighting();
	// Old: neighbours' lamps whose reach touched the corridor cast shadows (the walls cast none, so this did little).
	if (bBlackout && bLegacyLighting)
	{
		const FBox DeadBox(FVector(0.0f, -Module->ModuleWidth * 0.5f, 0.0f),
			FVector(Module->ModuleLength, Module->ModuleWidth * 0.5f, Module->ModuleHeight + FMath::Max(0.0f, Module->VerticalRise)));
		for (int32 Index = 0; Index < Generator->GeneratedLayout.Num(); ++Index)
		{
			AVillaModule* Other = Index != PlacementIndex ? Generator->FindSpawnedModule(Index) : nullptr;
			UPointLightComponent* Light = Other ? Other->CeilingLight.Get() : nullptr;
			if (!Light || !Light->IsVisible())
			{
				continue;
			}
			const FVector LightLocal = Module->GetActorTransform().InverseTransformPosition(Light->GetComponentLocation());
			if (DeadBox.ComputeSquaredDistanceToPoint(LightLocal) < FMath::Square(Light->AttenuationRadius))
			{
				Light->SetCastShadows(true);
			}
		}
	}
	// Old: exposure pulled down inside the dead corridor, because the light through the walls kept it bright.
	if (bBlackout && bLegacyLighting && !DarkPostProcess)
	{
		DarkBounds = NewObject<UBoxComponent>(this, TEXT("BlackoutBounds"));
		DarkBounds->SetupAttachment(HazardRoot);
		DarkBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DarkBounds->RegisterComponent();
		DarkPostProcess = NewObject<UPostProcessComponent>(this, TEXT("BlackoutPostProcess"));
		DarkPostProcess->SetupAttachment(DarkBounds);
		DarkPostProcess->bUnbound = false;
		DarkPostProcess->BlendRadius = 150.0f;
		DarkPostProcess->Settings.bOverride_AutoExposureBias = true;
		DarkPostProcess->Settings.AutoExposureBias = BlackoutExposureBias;
		DarkPostProcess->Settings.bOverride_AutoExposureSpeedUp = true;
		DarkPostProcess->Settings.AutoExposureSpeedUp = 0.3f;
		DarkPostProcess->RegisterComponent();
	}
	if (DarkBounds)
	{
		DarkBounds->SetRelativeLocation(FVector(Module->ModuleLength * 0.5f, 0.0f, Module->ModuleHeight * 0.5f));
		DarkBounds->SetBoxExtent(FVector(Module->ModuleLength * 0.5f, Module->ModuleWidth * 0.5f, Module->ModuleHeight * 0.5f));
	}
	if (bBlackout && !bLegacyLighting)
	{
		BuildDarkness(Module);
	}
	if (bBlackout)
	{
		StartDarkSounds();
	}
	// Flowers treat the dead corridor as a dark, closed space.
	if (bBlackout && HasAuthority() && !IsValid(DarkVolume))
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		DarkVolume = GetWorld()->SpawnActor<APackageEnvironmentVolume>(APackageEnvironmentVolume::StaticClass(),
			GetActorTransform().TransformPosition(FVector(ModuleLength * 0.5f, 0.0f, Module->ModuleHeight * 0.5f)),
			GetActorRotation(), Params);
		if (DarkVolume && DarkVolume->EnvironmentVolume)
		{
			DarkVolume->bDark = true;
			DarkVolume->bEnclosed = true;
			DarkVolume->EnvironmentVolume->SetBoxExtent(FVector(ModuleLength * 0.5f, ModuleWidth * 0.5f, Module->ModuleHeight * 0.5f));
		}
	}
	BuildFloor(Module);
}

void AVillaCorridorHazards::StartDarkSounds()
{
	const UGameSoundSet* Sounds = UGameSoundSet::Get(this);
	USoundBase* Loop = Sounds && !IsNetMode(NM_DedicatedServer) ? Sounds->DarkAmbience.Pick() : nullptr;
	if (!Loop)
	{
		return;
	}
	if (!DarkAmbience)
	{
		DarkAmbience = NewObject<UAudioComponent>(this);
		DarkAmbience->SetupAttachment(HazardRoot);
		DarkAmbience->bAutoActivate = false;
		DarkAmbience->RegisterComponent();
	}
	// Even all through the corridor and from no direction, fading out past its ends.
	DarkAmbience->SetRelativeLocation(FVector(ModuleLength * 0.5f, 0.0f, ModuleHeight * 0.5f));
	FSoundAttenuationSettings Reach;
	Reach.bAttenuate = true;
	Reach.bSpatialize = false;
	Reach.AttenuationShape = EAttenuationShape::Box;
	Reach.AttenuationShapeExtents = FVector(ModuleLength, ModuleWidth, ModuleHeight) * 0.5f;
	Reach.FalloffDistance = FMath::Max(Sounds->DarkAmbienceFade, 1.0f);
	DarkAmbience->bOverrideAttenuation = true;
	DarkAmbience->AttenuationOverrides = Reach;
	DarkAmbience->SetSound(Loop);
	DarkAmbience->SetVolumeMultiplier(Sounds->DarkAmbience.Volume);
	DarkAmbience->Play();
	DistantSoundIn = FMath::FRandRange(Sounds->DarkDistantGap.X, Sounds->DarkDistantGap.Y) * 0.4f;
	UE_LOG(LogWPSound, Verbose, TEXT("%s loop in dark corridor %d"), *Loop->GetName(), PlacementIndex);
}

void AVillaCorridorHazards::UpdateDarkSounds(float DeltaSeconds)
{
	const UGameSoundSet* Sounds = DarkAmbience ? UGameSoundSet::Get(this) : nullptr;
	const APlayerCameraManager* Camera = Sounds ? UGameplayStatics::GetPlayerCameraManager(this, 0) : nullptr;
	if (!Camera)
	{
		return;
	}
	const FVector Ear = ToLocal(Camera->GetCameraLocation());
	if (Ear.X < 0.0f || Ear.X > ModuleLength || FMath::Abs(Ear.Y) > ModuleWidth * 0.5f || Ear.Z < 0.0f || Ear.Z > ModuleHeight)
	{
		return;
	}
	DistantSoundIn -= DeltaSeconds;
	if (DistantSoundIn <= 0.0f)
	{
		float Scale = 1.0f;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("WPDistantGap="), Scale);
#endif
		DistantSoundIn = FMath::FRandRange(Sounds->DarkDistantGap.X, Sounds->DarkDistantGap.Y) * Scale;
		const float Side = FMath::RandBool() ? 1.0f : -1.0f;
		const FVector From = Ear + FVector(Side * FMath::FRandRange(Sounds->DarkDistantRange.X, Sounds->DarkDistantRange.Y), FMath::FRandRange(-300.0f, 300.0f), 0.0f);
		UGameSoundSet::Play(this, &UGameSoundSet::DarkDistant, GetActorTransform().TransformPosition(From));
	}
}

void AVillaCorridorHazards::BuildDarkness(const AVillaModule* Module)
{
	for (UStaticMeshComponent* Piece : DarknessPieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	DarknessPieces.Reset();
	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto AddCube = [this, Cube](const FVector& Center, const FVector& Size)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetupAttachment(HazardRoot);
		Piece->SetStaticMesh(Cube);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetRelativeLocation(Center);
		Piece->SetRelativeScale3D(Size / 100.0f);
		DarknessPieces.Add(Piece);
		return Piece;
	};
	const float Height = Module->ModuleHeight;

	// Unseen black sheets across the corridor that only indirect light (Lumen) meets. They cast no shadow: at the ends
	// that cut next door's light off in a hard line on the floor and walls, and it would cut flashlight beams too.
	float StopDepth = BlackoutBounceStopDepth;
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("WPDarkCurtain="), StopDepth);
#endif
	TArray<float, TInlineAllocator<2>> SheetPositions;
	if (StopDepth > 0.0f)
	{
		SheetPositions.Add(FMath::Min(StopDepth, ModuleLength * 0.5f));
		if (ModuleLength - StopDepth > SheetPositions[0] + 10.0f)
		{
			SheetPositions.Add(ModuleLength - StopDepth);
		}
	}
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Black = Plain ? UMaterialInstanceDynamic::Create(Plain, this) : nullptr;
	if (Black)
	{
		Black->SetVectorParameterValue(TEXT("Color"), FLinearColor::Black);
	}
	for (const float X : SheetPositions)
	{
		UStaticMeshComponent* Curtain = AddCube(FVector(X, 0.0f, Height * 0.5f), FVector(4.0f, ModuleWidth, Height));
		if (Black)
		{
			Curtain->SetMaterial(0, Black);
		}
		Curtain->SetHiddenInGame(true);
		Curtain->SetCastShadow(false);
		Curtain->SetAffectIndirectLightingWhileHidden(true);
		Curtain->RegisterComponent();
	}

	if (BlackoutDarknessMaterial)
	{
		float ClearDistance = BlackoutClearDistance;
		float DarkDistance = BlackoutDarkDistance;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("WPDarkClear="), ClearDistance);
		FParse::Value(FCommandLine::Get(), TEXT("WPDarkFar="), DarkDistance);
#endif
		UStaticMeshComponent* Darkness = AddCube(FVector(ModuleLength * 0.5f, 0.0f, Height * 0.5f), FVector(ModuleLength, ModuleWidth, Height));
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(BlackoutDarknessMaterial, this);
		Dynamic->SetScalarParameterValue(TEXT("ClearDistance"), ClearDistance);
		Dynamic->SetScalarParameterValue(TEXT("DarkDistance"), DarkDistance);
		Darkness->SetMaterial(0, Dynamic);
		Darkness->SetCastShadow(false);
		Darkness->SetAffectDynamicIndirectLighting(false);
		Darkness->SetAffectDistanceFieldLighting(false);
		Darkness->SetVisibleInRayTracing(false);
		Darkness->SetReceivesDecals(false);
		// Behind other see-through things, so a prompt or effect near the player is not painted over.
		Darkness->SetTranslucentSortPriority(-10);
		Darkness->RegisterComponent();
	}
}

void AVillaCorridorHazards::ClearPieces()
{
	for (UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Pieces.Reset();
	TrapSlabs.Reset();
	Leaks.Reset();
}

namespace
{
	/**
	 * What can be stood on must not be Movable. Movement on a movable base is sent relative to that base, and these pieces
	 * exist separately on every machine: a client cannot tell which one is meant and throws the whole update away, so
	 * the server's corrections never arrived and a client walked beside the plank without knowing (2026-12-27).
	 * Set before attaching: changing it later would change the parent too. It cannot be moved once registered.
	 */
	void SetFloorMobility(UStaticMeshComponent* Piece, bool bCollide)
	{
		Piece->SetMobility(bCollide ? EComponentMobility::Stationary : EComponentMobility::Movable);
	}
}

UStaticMeshComponent* AVillaCorridorHazards::AddPiece(const FVector& Center, const FVector& Size, const FLinearColor* Color,
	UMaterialInterface* Material, bool bCollide, const FRotator& Rotation)
{
	static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	SetFloorMobility(Piece, bCollide);
	Piece->SetupAttachment(HazardRoot);
	Piece->SetStaticMesh(Cube);
	Piece->SetRelativeLocationAndRotation(Center, Rotation);
	Piece->SetRelativeScale3D(Size / 100.0f);
	if (bCollide)
	{
		Piece->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Color)
	{
		if (UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			Dynamic->SetVectorParameterValue(TEXT("Color"), *Color);
			Piece->SetMaterial(0, Dynamic);
		}
	}
	else if (Material)
	{
		Piece->SetMaterial(0, Material);
	}
	Piece->RegisterComponent();
	Pieces.Add(Piece);
	return Piece;
}

UStaticMeshComponent* AVillaCorridorHazards::AddMesh(UStaticMesh* Mesh, const FVector& Location, float Yaw, const FVector& Scale, bool bCollide)
{
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	SetFloorMobility(Piece, bCollide);
	Piece->SetupAttachment(HazardRoot);
	Piece->SetStaticMesh(Mesh);
	Piece->SetRelativeLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f));
	Piece->SetRelativeScale3D(Scale);
	if (bCollide)
	{
		Piece->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Piece->RegisterComponent();
	Pieces.Add(Piece);
	return Piece;
}

TArray<UStaticMeshComponent*> AVillaCorridorHazards::AddAcross(UStaticMesh* Mesh, const FVector& Location, float Yaw, float LengthScale,
	float HeightScale, bool bCollide)
{
	const int32 Copies = FMath::Max(1, FMath::RoundToInt(ModuleWidth / FloorMeshWidth));
	const float CopyWidth = GetInnerWidth() / Copies;
	TArray<UStaticMeshComponent*> Added;
	for (int32 Copy = 0; Copy < Copies; ++Copy)
	{
		const float Y = Location.Y - GetInnerWidth() * 0.5f + CopyWidth * (Copy + 0.5f);
		const float Mirror = Copy % 2 == 0 ? 1.0f : -1.0f;
		Added.Add(AddMesh(Mesh, FVector(Location.X, Y, Location.Z), Yaw, FVector(LengthScale, Mirror * CopyWidth / FloorMeshWidth, HeightScale), bCollide));
	}
	return Added;
}

void AVillaCorridorHazards::BuildFloor(AVillaModule* Module)
{
	ClearPieces();
	TrapSlabs.SetNum(Entries.Num());

	// Holes and trap slabs replace the module's one-piece floor with solid runs between them.
	struct FSpan { float Start; float End; bool bHole; };
	TArray<FSpan> Cuts;
	for (const FVillaHazardEntry& Entry : Entries)
	{
		if (Entry.Type == EVillaHazardType::FloorTrap || Entry.Type == EVillaHazardType::CollapsedFloor)
		{
			Cuts.Add({Entry.StartX, Entry.StartX + Entry.Length, Entry.HasOpenHole()});
		}
	}
	UMaterialInterface* FloorMaterial = Module->FloorMesh ? Module->FloorMesh->GetMaterial(0) : nullptr;
	if (!Cuts.IsEmpty())
	{
		Module->FloorMesh->SetVisibility(false);
		Module->FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cuts.Sort([](const FSpan& A, const FSpan& B) { return A.Start < B.Start; });
		// Where a run meets a hole its last bit is only felt: the broken edge's mesh shows the floor there.
		auto AddRun = [this, FloorMaterial](float Start, float End, bool bHoleBefore, bool bHoleAfter)
		{
			auto AddBox = [this, FloorMaterial](float From, float To, bool bShown)
			{
				if (To > From + 1.0f)
				{
					AddPiece(FVector((From + To) * 0.5f, 0.0f, -FloorThickness * 0.5f), FVector(To - From, ModuleWidth, FloorThickness),
						nullptr, FloorMaterial, true)->SetVisibility(bShown);
				}
			};
			const float ShownStart = bHoleBefore ? FMath::Min(Start + HoleEdgeStrip, End) : Start;
			const float ShownEnd = bHoleAfter ? FMath::Max(End - HoleEdgeStrip, ShownStart) : End;
			AddBox(Start, ShownStart, false);
			AddBox(ShownStart, ShownEnd, true);
			AddBox(ShownEnd, End, false);
		};
		float Cursor = 0.0f;
		bool bHoleBefore = false;
		for (const FSpan& Cut : Cuts)
		{
			AddRun(Cursor, Cut.Start, bHoleBefore, Cut.bHole);
			Cursor = FMath::Max(Cursor, Cut.End);
			bHoleBefore = Cut.bHole;
		}
		AddRun(Cursor, ModuleLength, bHoleBefore, false);
	}

	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FVillaHazardEntry& Entry = Entries[Index];
		if (Entry.HasOpenHole())
		{
			BuildHole(Entry, FloorMaterial);
		}
		else if (Entry.Type == EVillaHazardType::FloorTrap)
		{
			BuildCrackedFloor(Module, Index);
		}
		else if (Entry.Type == EVillaHazardType::SlipperyFloor)
		{
			BuildWetFloor(Module, Entry);
		}
	}
}

void AVillaCorridorHazards::BuildCrackedFloor(const AVillaModule* Module, int32 EntryIndex)
{
	const FVillaHazardEntry& Entry = Entries[EntryIndex];
	const float CenterX = Entry.StartX + Entry.Length * 0.5f;
	const float Depth = FMath::Clamp(CrackDepthByLevel.Get(HazardLevel), 0.05f, 1.0f);
	const float Open = FMath::Clamp(CrackOpenByLevel.Get(HazardLevel), 0.0f, 1.0f);
	const float LengthScale = Entry.Length / CrackMeshLength;
	if (!FloorCrackMesh)
	{
		return;
	}

	// Seen and stood on apart: the seen one trembles (Tick), the one under the feet has to stay put.
	for (UStaticMeshComponent* Ground : AddAcross(FloorCrackMesh, FVector(Entry.StartX, 0.0f, 0.0f), 0.0f, LengthScale, Depth, true))
	{
		Ground->SetVisibility(false);
	}
	for (UStaticMeshComponent* Carpet : AddAcross(FloorCrackMesh, FVector(Entry.StartX, 0.0f, 0.0f), 0.0f, LengthScale, Depth, false))
	{
		if (UMaterialInstanceDynamic* Look = Carpet->CreateDynamicMaterialInstance(0))
		{
			Look->SetVectorParameterValue(TEXT("Color"), Module->InteriorFloorColor);
			Look->SetScalarParameterValue(TEXT("Open"), Open);
			Look->SetScalarParameterValue(TEXT("Depth"), Depth);
		}
		if (!TrapSlabs[EntryIndex])
		{
			TrapSlabs[EntryIndex] = Carpet;
		}
		else
		{
			Carpet->AttachToComponent(TrapSlabs[EntryIndex], FAttachmentTransformRules::KeepWorldTransform);
		}
	}
	if (Open > 0.0f && CrackSlabMaterial)
	{
		for (UStaticMeshComponent* Slab : AddAcross(FloorCrackMesh, FVector(Entry.StartX, 0.0f, -3.5f), 0.0f, LengthScale, Depth, false))
		{
			if (UMaterialInstanceDynamic* Look = Slab->CreateDynamicMaterialInstance(0, CrackSlabMaterial))
			{
				Look->SetScalarParameterValue(TEXT("Open"), Open);
			}
			Slab->AttachToComponent(TrapSlabs[EntryIndex], FAttachmentTransformRules::KeepWorldTransform);
		}
		AddPit(Entry);
	}
	// The floor sinks away from the walls: carry them on below it. Under it all, something solid for whatever falls fast.
	const FLinearColor WallColor = Module->InteriorWallColor;
	for (const float Side : {-1.0f, 1.0f})
	{
		AddPiece(FVector(CenterX, Side * (GetInnerWidth() * 0.5f + 1.0f), -21.0f), FVector(Entry.Length, 2.0f, 42.0f), &WallColor, nullptr, false);
	}
	AddPiece(FVector(CenterX, 0.0f, -42.0f - FloorThickness * 0.5f), FVector(Entry.Length, ModuleWidth, FloorThickness), nullptr, nullptr, true)
		->SetVisibility(false);
}

void AVillaCorridorHazards::AddPit(const FVillaHazardEntry& Entry)
{
	// Black below the floor. The pale fog outside the villa used to show through. It ends above the ceiling of the
	// floor below, and things still fall through it.
	if (HolePitMesh)
	{
		AddMesh(HolePitMesh, FVector(Entry.StartX, 0.0f, 0.0f), 0.0f,
			FVector(Entry.Length / HoleMeshLength, (GetInnerWidth() + 6.0f) / FloorMeshWidth, 1.0f), false)->SetCastShadow(false);
	}
}

void AVillaCorridorHazards::BuildHole(const FVillaHazardEntry& Entry, UMaterialInterface* FloorMaterial)
{
	const float EndX = Entry.StartX + Entry.Length;
	const float LengthScale = Entry.Length / HoleMeshLength;
	AddPit(Entry);
	if (HoleEdgeMesh)
	{
		TArray<UStaticMeshComponent*> Edges = AddAcross(HoleEdgeMesh, FVector(Entry.StartX, 0.0f, 0.0f), 0.0f, 1.0f, 1.0f, false);
		Edges.Append(AddAcross(HoleEdgeMesh, FVector(EndX, 0.0f, 0.0f), 180.0f, 1.0f, 1.0f, false));
		for (UStaticMeshComponent* Edge : Edges)
		{
			const int32 CarpetSlot = Edge->GetMaterialIndex(TEXT("Carpet"));
			if (FloorMaterial && CarpetSlot != INDEX_NONE)
			{
				Edge->SetMaterial(CarpetSlot, FloorMaterial);
			}
		}
	}
	if (HoleLedgeMesh)
	{
		const float WallY = GetInnerWidth() * 0.5f;
		AddMesh(HoleLedgeMesh, FVector(Entry.StartX, WallY, 0.0f), 0.0f, FVector(LengthScale, 1.0f, 1.0f), false);
		AddMesh(HoleLedgeMesh, FVector(EndX, -WallY, 0.0f), 180.0f, FVector(LengthScale, 1.0f, 1.0f), false);
	}
	if (Entry.Type == EVillaHazardType::CollapsedFloor)
	{
		UStaticMeshComponent* Bridge = AddPiece(FVector(Entry.StartX + Entry.Length * 0.5f, Entry.PlankY, -1.0f),
			FVector(Entry.Length + 40.0f, Entry.PlankWidth, 6.0f), nullptr, nullptr, true);
		Bridge->ComponentTags.Add(TEXT("FloorWood"));  // footsteps
		if (HoleBridgeMesh)
		{
			Bridge->SetVisibility(false);
			AddMesh(HoleBridgeMesh, FVector(Entry.StartX, Entry.PlankY, 0.0f), 0.0f, FVector(LengthScale, Entry.PlankWidth / BridgeMeshWidth, 1.0f), false);
		}
	}
}

void AVillaCorridorHazards::BuildWetFloor(const AVillaModule* Module, const FVillaHazardEntry& Entry)
{
	if (!FloorWetMesh)
	{
		return;
	}
	const float LengthScale = Entry.Length / WetMeshLength;
	const float Shown = FMath::Clamp(WetShownByLevel.Get(HazardLevel), 0.0f, 1.0f);
	const float CeilingZ = ModuleHeight - FloorThickness * 0.5f;
	for (UStaticMeshComponent* Wet : AddAcross(FloorWetMesh, FVector(Entry.StartX, 0.0f, 0.35f), 0.0f, LengthScale, 1.0f, false))
	{
		Wet->SetCastShadow(false);
		UMaterialInstanceDynamic* Puddle = Wet->CreateDynamicMaterialInstance(0);
		if (!Puddle)
		{
			continue;
		}
		Puddle->SetVectorParameterValue(TEXT("Color"), Module->InteriorFloorColor);
		Puddle->SetScalarParameterValue(TEXT("Shown"), Shown);
		Puddle->SetScalarParameterValue(TEXT("PoolLevel"), FMath::Lerp(0.72f, 0.55f, Shown));

		auto Above = [Wet](const FVector2D& Point) { return Wet->GetRelativeTransform().TransformPosition(FVector(Point.X, Point.Y, 0.0f)); };
		if (CeilingStainMesh)
		{
			const FVector Leak = Above(WetMeshLeaks[0]);
			UStaticMeshComponent* Stain = AddMesh(CeilingStainMesh, FVector(Leak.X, Leak.Y, CeilingZ - 0.4f), 0.0f, FVector::OneVector, false);
			Stain->SetCastShadow(false);
			if (UMaterialInstanceDynamic* Look = Stain->CreateDynamicMaterialInstance(0))
			{
				Look->SetVectorParameterValue(TEXT("Color"), Module->InteriorCeilingColor);
			}
		}
		static UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (GetNetMode() == NM_DedicatedServer || !Sphere)
		{
			continue;
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(WetMeshLeaks); ++Index)
		{
			FLeak& Leak = Leaks.AddDefaulted_GetRef();
			Leak.MeshPoint = WetMeshLeaks[Index];
			Leak.From = Above(Leak.MeshPoint);
			Leak.From.Z = CeilingZ - 1.0f;
			Leak.Puddle = Puddle;
			Leak.RingParameter = Index == 0 ? TEXT("DripA") : TEXT("DripB");
			Leak.Wait = FMath::FRandRange(0.2f, 1.5f);
			UStaticMeshComponent* Drop = AddMesh(Sphere, Leak.From, 0.0f, FVector(0.013f, 0.013f, 0.024f), false);
			Drop->SetMaterial(0, DropMaterial);
			Drop->SetCastShadow(false);
			Drop->SetVisibility(false);
			Leak.Drop = Drop;
		}
	}
	if (HazardLevel < 3 && WetFloorSignMesh)
	{
		AddMesh(WetFloorSignMesh, FVector(Entry.StartX - 35.0f, GetInnerWidth() * 0.5f - 65.0f, 0.2f), -80.0f, FVector::OneVector, false);
	}
}

void AVillaCorridorHazards::UpdateLeaks(float DeltaSeconds)
{
	constexpr float Gravity = 980.0f;
	for (FLeak& Leak : Leaks)
	{
		UStaticMeshComponent* Drop = Leak.Drop.Get();
		UMaterialInstanceDynamic* Puddle = Leak.Puddle.Get();
		if (!Drop || !Puddle)
		{
			continue;
		}
		Leak.RingAge += DeltaSeconds;
		if (Leak.bFalling)
		{
			Leak.FallTime += DeltaSeconds;
			const float Z = Leak.From.Z - 0.5f * Gravity * FMath::Square(Leak.FallTime);
			if (Z <= 0.5f)
			{
				Leak.bFalling = false;
				Leak.RingAge = 0.0f;
				// The first spot drips steadily, the other now and then.
				Leak.Wait = Leak.RingParameter == FName(TEXT("DripA")) ? FMath::FRandRange(0.4f, 1.1f) : FMath::FRandRange(1.2f, 3.5f);
				Drop->SetVisibility(false);
			}
			else
			{
				Drop->SetRelativeLocation(FVector(Leak.From.X, Leak.From.Y, Z));
			}
		}
		else if ((Leak.Wait -= DeltaSeconds) <= 0.0f)
		{
			Leak.bFalling = true;
			Leak.FallTime = 0.0f;
			Drop->SetRelativeLocation(Leak.From);
			Drop->SetVisibility(true);
		}
		if (Leak.RingAge < 4.0f)
		{
			Puddle->SetVectorParameterValue(Leak.RingParameter, FLinearColor(Leak.MeshPoint.X, Leak.MeshPoint.Y, Leak.RingAge));
		}
	}
}

void AVillaCorridorHazards::OnRep_Entries()
{
	if (AVillaModule* Module = AppliedModule.Get())
	{
		BuildFloor(Module);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Server behaviour

bool AVillaCorridorHazards::IsInStretch(const FVillaHazardEntry& Entry, const FVector& Local) const
{
	return Local.X >= Entry.StartX && Local.X <= Entry.StartX + Entry.Length && FMath::Abs(Local.Y) <= ModuleWidth * 0.5f;
}

bool AVillaCorridorHazards::HasOpenHoleAt(float LocalX) const
{
	return Entries.ContainsByPredicate([LocalX](const FVillaHazardEntry& Entry)
	{
		return Entry.HasOpenHole() && LocalX >= Entry.StartX - VillaLandingMargin && LocalX <= Entry.StartX + Entry.Length + VillaLandingMargin;
	});
}

void AVillaCorridorHazards::UpdateFloorTraps(float DeltaSeconds)
{
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		FVillaHazardEntry& Entry = Entries[Index];
		if (Entry.Type != EVillaHazardType::FloorTrap || Entry.bCollapsed)
		{
			continue;
		}
		bool bOccupied = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && !bOccupied; ++It)
		{
			const AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
			if (!IsValid(Character) || !Character->GetCharacterMovement() || Character->GetCharacterMovement()->IsFalling())
			{
				continue;
			}
			const FVector Local = ToLocal(Character->GetActorLocation());
			bOccupied = IsInStretch(Entry, Local) && Local.Z > 0.0f && Local.Z < 200.0f;
		}

		float& StandTime = TrapStandTimes.FindOrAdd(Index);
		if (!bOccupied)
		{
			StandTime = FMath::Max(0.0f, StandTime - DeltaSeconds * 0.5f);
			continue;
		}
		if (!CreakedTraps.Contains(Index) || StandTime <= 0.0f)
		{
			CreakedTraps.Add(Index);
			MulticastCreak(Index);
		}
		StandTime += DeltaSeconds;
		if (StandTime >= CollapseDelayByLevel.Get(HazardLevel))
		{
			Entry.bCollapsed = true;
			OnRep_Entries();
			MulticastFloorCollapsed(Index);
			ForceNetUpdate();
		}
	}
}

void AVillaCorridorHazards::UpdateSlippery()
{
	const float SlipSpeed = SlipSpeedByLevel.Get(HazardLevel);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
		if (!IsValid(Character) || !Movement || StunEndTimes.Contains(Character))
		{
			continue;
		}
		if (const float* ImmuneUntil = SlipImmuneUntil.Find(Character))
		{
			if (GetWorld()->GetTimeSeconds() < *ImmuneUntil)
			{
				continue;
			}
			SlipImmuneUntil.Remove(Character);
		}
		const FVector Local = ToLocal(Character->GetActorLocation());
		const bool bOverWet = Entries.ContainsByPredicate([this, &Local](const FVillaHazardEntry& Entry)
		{
			return Entry.Type == EVillaHazardType::SlipperyFloor && IsInStretch(Entry, Local) && Local.Z > -20.0f && Local.Z < 250.0f;
		});
		if (!bOverWet)
		{
			AirborneOverWet.Remove(Character);
			continue;
		}
		if (Movement->IsFalling())
		{
			if (Character->GetVelocity().Z < -SlipLandingSpeed)
			{
				AirborneOverWet.Add(Character);
			}
			continue;
		}
		if (AirborneOverWet.Remove(Character) > 0 || Character->GetVelocity().Size2D() > SlipSpeed)
		{
			Slip(Character);
		}
	}
}

void AVillaCorridorHazards::Slip(AWeirdPackageCharacter* Character)
{
	if (Character->HealthComponent && Character->HealthComponent->bIsDowned)
	{
		return;
	}
	// The package flies on in the direction the player was going.
	const FVector Velocity = Character->GetVelocity();
	if (ADeliveryPackage* Package = AYardHazard::FindHeldPackage(Character))
	{
		Character->ForceReleasePackage(Package);
		if (Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
		{
			Package->PackageMesh->SetPhysicsLinearVelocity(FVector(Velocity.X, Velocity.Y, 0.0f) * 1.1f + FVector(0.0f, 0.0f, 150.0f));
		}
	}
	const float Damage = SlipDamageByLevel.Get(HazardLevel);
	if (Damage > 0.0f)
	{
		UGameplayStatics::ApplyDamage(Character, Damage, nullptr, this, UDamageType::StaticClass());
	}
	StunEndTimes.Add(Character, GetWorld()->GetTimeSeconds() + SlipStunByLevel.Get(HazardLevel));
	StunnedCharacters.AddUnique(Character);
	ApplyStunMovement();
	// Feet go out: a little hop on in the running direction, then an almost frictionless slide. The body goes limp
	// with it and gets up when the slide is over.
	const FVector SlipLaunch = FVector(Velocity.X, Velocity.Y, 0.0f) * SlipSlideBoost + FVector(0.0f, 0.0f, 120.0f);
	Character->LaunchCharacter(SlipLaunch, true, true);
	Character->PlayRagdoll(FMath::Max(Character->StumbleRagdollTime, SlipStunByLevel.Get(HazardLevel) + 0.3f), SlipLaunch + Character->RagdollKick);
	MulticastSlip(Character->GetActorLocation());
	ForceNetUpdate();
}

void AVillaCorridorHazards::UpdateStuns()
{
	const float Now = GetWorld()->GetTimeSeconds();
	bool bChanged = false;
	for (auto It = StunEndTimes.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid() || Now >= It->Value)
		{
			SlipImmuneUntil.Add(It->Key, Now + 0.8f);
			StunnedCharacters.Remove(It->Key.Get());
			It.RemoveCurrent();
			bChanged = true;
		}
	}
	StunnedCharacters.RemoveAll([](const TObjectPtr<AWeirdPackageCharacter>& Character) { return !IsValid(Character); });
	if (bChanged)
	{
		ApplyStunMovement();
		ForceNetUpdate();
	}
}

void AVillaCorridorHazards::OnRep_Stunned()
{
	ApplyStunMovement();
}

void AVillaCorridorHazards::ApplyStunMovement()
{
	// Runs on the server and, through OnRep, on every client, so the owning client predicts the same slide.
	TSet<TWeakObjectPtr<AWeirdPackageCharacter>> Sliding;
	for (AWeirdPackageCharacter* Character : StunnedCharacters)
	{
		UCharacterMovementComponent* Movement = IsValid(Character) ? Character->GetCharacterMovement() : nullptr;
		if (!Movement)
		{
			continue;
		}
		Sliding.Add(Character);
		if (!SlidingCharacters.Contains(Character))
		{
			FSavedMovement& Saved = SlidingCharacters.Add(Character);
			Saved.GroundFriction = Movement->GroundFriction;
			Saved.BrakingDecelerationWalking = Movement->BrakingDecelerationWalking;
			Saved.BrakingFrictionFactor = Movement->BrakingFrictionFactor;
			Saved.MaxAcceleration = Movement->MaxAcceleration;
			Movement->GroundFriction = SlideGroundFriction;
			Movement->BrakingDecelerationWalking = 0.0f;
			Movement->BrakingFrictionFactor = 0.0f;
			Movement->MaxAcceleration = SlideAcceleration;
		}
	}
	for (auto It = SlidingCharacters.CreateIterator(); It; ++It)
	{
		if (Sliding.Contains(It->Key))
		{
			continue;
		}
		AWeirdPackageCharacter* Character = It->Key.Get();
		if (UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr)
		{
			Movement->GroundFriction = It->Value.GroundFriction;
			Movement->BrakingDecelerationWalking = It->Value.BrakingDecelerationWalking;
			Movement->BrakingFrictionFactor = It->Value.BrakingFrictionFactor;
			Movement->MaxAcceleration = It->Value.MaxAcceleration;
		}
		It.RemoveCurrent();
	}
}

void AVillaCorridorHazards::UpdateFalls()
{
	TArray<const FVillaHazardEntry*> Holes;
	for (const FVillaHazardEntry& Entry : Entries)
	{
		if (Entry.HasOpenHole())
		{
			Holes.Add(&Entry);
		}
	}
	if (Holes.IsEmpty())
	{
		return;
	}
	auto InHole = [this, &Holes](const FVector& Local, float Depth)
	{
		return Local.Z < -Depth && Local.Z > -2000.0f
			&& Holes.ContainsByPredicate([this, &Local](const FVillaHazardEntry* Entry) { return IsInStretch(*Entry, Local); });
	};

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AWeirdPackageCharacter* Character = It->Get() ? Cast<AWeirdPackageCharacter>(It->Get()->GetPawn()) : nullptr;
		if (IsValid(Character) && InHole(ToLocal(Character->GetActorLocation()), VillaFallDepth))
		{
			FallThrough(Character);
		}
	}
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (IsValid(Package) && !IsValid(Package->HoldingCharacter) && !Package->bIsLost && !Package->IsSwallowed()
			&& !Package->IsStoredInCargo() && InHole(ToLocal(Package->GetActorLocation()), VillaPackageFallDepth))
		{
			FallThrough(Package);
		}
	}
}

bool AVillaCorridorHazards::FindLandingPoint(FVector& OutLocation) const
{
	if (!IsValid(Generator) || LevelIndex <= 0)
	{
		return false;
	}
	// Flat modules on the nearest level below that has any (a half floor counts), avoiding their own holes.
	auto IsLandable = [](const FVillaModulePlacement& Placement)
	{
		const AVillaModule* ModuleCDO = Placement.ModuleClass ? Placement.ModuleClass->GetDefaultObject<AVillaModule>() : nullptr;
		return ModuleCDO && FMath::IsNearlyZero(ModuleCDO->VerticalRise) && ModuleCDO->ModuleKind != EVillaModuleKind::Stair
			&& !Placement.bAnomaly;
	};
	int32 LandingLevel = INDEX_NONE;
	for (const FVillaModulePlacement& Placement : Generator->GeneratedLayout)
	{
		if (Placement.LevelIndex < LevelIndex && IsLandable(Placement))
		{
			LandingLevel = FMath::Max(LandingLevel, Placement.LevelIndex);
		}
	}
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Generator->GeneratedLayout.Num(); ++Index)
	{
		const FVillaModulePlacement& Placement = Generator->GeneratedLayout[Index];
		if (Placement.LevelIndex == LandingLevel && IsLandable(Placement))
		{
			Candidates.Add(Index);
		}
	}
	float TotalArea = 0.0f;
	for (const int32 Index : Candidates)
	{
		const AVillaModule* ModuleCDO = Generator->GeneratedLayout[Index].ModuleClass->GetDefaultObject<AVillaModule>();
		TotalArea += ModuleCDO->ModuleLength * ModuleCDO->ModuleWidth;
	}
	for (int32 Attempt = 0; Attempt < 24 && !Candidates.IsEmpty(); ++Attempt)
	{
		int32 Index = Candidates.Last();
		float Roll = FMath::FRandRange(0.0f, TotalArea);
		for (const int32 Candidate : Candidates)
		{
			const AVillaModule* ModuleCDO = Generator->GeneratedLayout[Candidate].ModuleClass->GetDefaultObject<AVillaModule>();
			Roll -= ModuleCDO->ModuleLength * ModuleCDO->ModuleWidth;
			if (Roll <= 0.0f)
			{
				Index = Candidate;
				break;
			}
		}
		const FVillaModulePlacement& Placement = Generator->GeneratedLayout[Index];
		const AVillaModule* ModuleCDO = Placement.ModuleClass->GetDefaultObject<AVillaModule>();
		const float HalfLength = FMath::Max(0.0f, ModuleCDO->ModuleLength * 0.5f - VillaLandingMargin);
		const float HalfWidth = FMath::Max(0.0f, ModuleCDO->ModuleWidth * 0.5f - VillaLandingMargin);
		const float LocalX = ModuleCDO->ModuleLength * 0.5f + FMath::FRandRange(-HalfLength, HalfLength);
		bool bOverHole = false;
		for (TActorIterator<AVillaCorridorHazards> HazardIt(GetWorld()); HazardIt; ++HazardIt)
		{
			bOverHole |= HazardIt->PlacementIndex == Index && HazardIt->HasOpenHoleAt(LocalX);
		}
		if (bOverHole)
		{
			continue;
		}
		const FTransform ModuleWorld = Placement.RelativeTransform * Generator->GetActorTransform();
		OutLocation = ModuleWorld.TransformPosition(FVector(LocalX, FMath::FRandRange(-HalfWidth, HalfWidth), 0.0f));
		return true;
	}
	return false;
}

void AVillaCorridorHazards::FallThrough(AWeirdPackageCharacter* Character)
{
	const FVector From = Character->GetActorLocation();
	ADeliveryPackage* Package = AYardHazard::FindHeldPackage(Character);
	FVector Landing;
	if (FindLandingPoint(Landing))
	{
		// Arrive high in the room below (under its ceiling), still holding the package, then let it fall out of the
		// hands. The body comes down limp and gets up after the impact.
		float DropHeight = VillaFallArrivalHeight;
		{
			FHitResult CeilingHit;
			FCollisionQueryParams CeilingParams(SCENE_QUERY_STAT(VillaFallCeiling), false, Character);
			const FVector TraceStart = Landing + FVector(0.0f, 0.0f, 60.0f);
			if (GetWorld()->LineTraceSingleByChannel(CeilingHit, TraceStart, Landing + FVector(0.0f, 0.0f, VillaFallArrivalHeight + 200.0f),
				ECC_Visibility, CeilingParams))
			{
				const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
				DropHeight = FMath::Clamp(CeilingHit.ImpactPoint.Z - Landing.Z - HalfHeight - 15.0f, 120.0f, VillaFallArrivalHeight);
			}
		}
		Character->TeleportWithHeldPackage(FTransform(Character->GetActorRotation(), Landing + FVector(0.0f, 0.0f, DropHeight)));
		if (IsValid(Package))
		{
			Character->ForceReleasePackage(Package);
			if (Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
			{
				Package->PackageMesh->SetPhysicsLinearVelocity(FVector(0.0f, 0.0f,
					-FMath::FRandRange(PackageFallSpeedRange.X, PackageFallSpeedRange.Y)));
			}
		}
		UGameplayStatics::ApplyDamage(Character, FallDamageByLevel.Get(HazardLevel), nullptr, this, UDamageType::StaticClass());
		Character->PlayRagdoll(Character->ImpactRagdollTime, FVector(0.0f, 0.0f, -VillaFallRagdollSpeed));
		MulticastFall(From, Landing);
		return;
	}

	// Ground floor: nothing below. The package is gone and the fall is fatal; the body is put back by the hole
	// so it does not drop out of the world.
	if (IsValid(Package))
	{
		Character->ForceReleasePackage(Package);
		Package->MarkLost();
	}
	const FVector Local = ToLocal(From);
	const FVillaHazardEntry* Hole = Entries.FindByPredicate([this, &Local](const FVillaHazardEntry& Entry)
	{
		return Entry.HasOpenHole() && IsInStretch(Entry, Local);
	});
	const float EdgeX = Hole ? FMath::Max(40.0f, Hole->StartX - 60.0f) : 40.0f;
	Character->TeleportWithHeldPackage(FTransform(Character->GetActorRotation(), GetActorTransform().TransformPosition(FVector(EdgeX, Local.Y * 0.5f, 100.0f))));
	// Limp first, then dead: the call carries the place along. Told only that it died, the falling player's own machine
	// went limp down in the hole, and the body (with the camera, and the server's copy after it) fell out of the world.
	Character->PlayRagdoll(Character->ImpactRagdollTime, GetActorForwardVector() * -VillaEdgeRagdollSpeed, false, true);
	const float Lethal = Character->HealthComponent ? Character->HealthComponent->MaxHealth * 10.0f : 10000.0f;
	UGameplayStatics::ApplyDamage(Character, Lethal, nullptr, this, UDamageType::StaticClass());
	MulticastFall(From, From);
}

void AVillaCorridorHazards::FallThrough(ADeliveryPackage* Package)
{
	FVector Landing;
	if (!FindLandingPoint(Landing))
	{
		Package->MarkLost();
		return;
	}
	const FVector From = Package->GetActorLocation();
	Package->SetActorLocation(Landing + FVector(0.0f, 0.0f, 150.0f), false, nullptr, ETeleportType::TeleportPhysics);
	if (Package->PackageMesh && Package->PackageMesh->IsSimulatingPhysics())
	{
		Package->PackageMesh->SetPhysicsLinearVelocity(FVector(0.0f, 0.0f, -FMath::FRandRange(PackageFallSpeedRange.X, PackageFallSpeedRange.Y)));
	}
	MulticastFall(From, Landing);
}

// ---------------------------------------------------------------------------------------------------------------

void AVillaCorridorHazards::MulticastCreak_Implementation(int32 EntryIndex)
{
	ShakeTimeLeft.Add(EntryIndex, VillaCreakShakeTime);
	if (Entries.IsValidIndex(EntryIndex))
	{
		const FVillaHazardEntry& Entry = Entries[EntryIndex];
		const FVector Middle = GetActorTransform().TransformPosition(FVector(Entry.StartX + Entry.Length * 0.5f, 0.0f, 0.0f));
		UGameSoundSet::Play(this, &UGameSoundSet::FloorCreak, Middle);
		BP_OnFloorCreak(Middle);
	}
}

void AVillaCorridorHazards::MulticastFloorCollapsed_Implementation(int32 EntryIndex)
{
	if (Entries.IsValidIndex(EntryIndex))
	{
		const FVillaHazardEntry& Entry = Entries[EntryIndex];
		const FVector Middle = GetActorTransform().TransformPosition(FVector(Entry.StartX + Entry.Length * 0.5f, 0.0f, 0.0f));
		UGameSoundSet::Play(this, &UGameSoundSet::FloorCollapse, Middle);
		BP_OnFloorCollapsed(Middle);
	}
}

void AVillaCorridorHazards::MulticastSlip_Implementation(FVector Location)
{
	BP_OnSlip(Location);
}

void AVillaCorridorHazards::MulticastFall_Implementation(FVector FromLocation, FVector ToLocation)
{
	BP_OnFall(FromLocation, ToLocation);
}

void AVillaCorridorHazards::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AVillaCorridorHazards, Generator);
	DOREPLIFETIME(AVillaCorridorHazards, PlacementIndex);
	DOREPLIFETIME(AVillaCorridorHazards, LevelIndex);
	DOREPLIFETIME(AVillaCorridorHazards, HazardLevel);
	DOREPLIFETIME(AVillaCorridorHazards, Entries);
	DOREPLIFETIME(AVillaCorridorHazards, StunnedCharacters);
}
