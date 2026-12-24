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
	constexpr float VillaPackageFallDepth = 30.0f;
	/** Margin kept between a landing point and the module's walls and ends. */
	constexpr float VillaLandingMargin = 90.0f;
	constexpr float VillaCreakShakeTime = 0.6f;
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
			TrapSlabs[EntryIndex]->SetRelativeLocation(FVector(Base.X, Base.Y, -FloorThickness * 0.5f + Jitter));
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
}

UStaticMeshComponent* AVillaCorridorHazards::AddPiece(const FVector& Center, const FVector& Size, const FLinearColor* Color,
	UMaterialInterface* Material, bool bCollide, const FRotator& Rotation)
{
	static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetupAttachment(HazardRoot);
	Piece->SetStaticMesh(Cube);
	Piece->SetMobility(EComponentMobility::Movable);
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

void AVillaCorridorHazards::BuildFloor(AVillaModule* Module)
{
	ClearPieces();
	TrapSlabs.SetNum(Entries.Num());

	// Holes and trap slabs replace the module's one-piece floor with solid runs between them.
	struct FSpan { float Start; float End; };
	TArray<FSpan> Cuts;
	for (const FVillaHazardEntry& Entry : Entries)
	{
		if (Entry.Type == EVillaHazardType::FloorTrap || Entry.Type == EVillaHazardType::CollapsedFloor)
		{
			Cuts.Add({Entry.StartX, Entry.StartX + Entry.Length});
		}
	}
	UMaterialInterface* FloorMaterial = Module->FloorMesh ? Module->FloorMesh->GetMaterial(0) : nullptr;
	if (!Cuts.IsEmpty())
	{
		Module->FloorMesh->SetVisibility(false);
		Module->FloorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cuts.Sort([](const FSpan& A, const FSpan& B) { return A.Start < B.Start; });
		float Cursor = 0.0f;
		for (const FSpan& Cut : Cuts)
		{
			if (Cut.Start > Cursor + 1.0f)
			{
				AddPiece(FVector((Cursor + Cut.Start) * 0.5f, 0.0f, -FloorThickness * 0.5f),
					FVector(Cut.Start - Cursor, ModuleWidth, FloorThickness), nullptr, FloorMaterial, true);
			}
			Cursor = FMath::Max(Cursor, Cut.End);
		}
		if (ModuleLength > Cursor + 1.0f)
		{
			AddPiece(FVector((Cursor + ModuleLength) * 0.5f, 0.0f, -FloorThickness * 0.5f),
				FVector(ModuleLength - Cursor, ModuleWidth, FloorThickness), nullptr, FloorMaterial, true);
		}
		// Blackout: a black box under each hole. The pale fog outside the villa showed through and lit the hole up,
		// flashlight or not. No collision (things still fall through); it ends above the ceiling of the floor below.
		if (!AVillaModule::UsesLegacyLighting()
			&& Entries.ContainsByPredicate([](const FVillaHazardEntry& Entry) { return Entry.Type == EVillaHazardType::Blackout; }))
		{
			constexpr float PitBottom = -95.0f;
			const FLinearColor Black = FLinearColor::Black;
			const float SideHeight = -FloorThickness - PitBottom;
			const float SideZ = PitBottom + SideHeight * 0.5f;
			for (const FSpan& Cut : Cuts)
			{
				const float Length = Cut.End - Cut.Start;
				const float Middle = (Cut.Start + Cut.End) * 0.5f;
				AddPiece(FVector(Middle, 0.0f, PitBottom), FVector(Length, ModuleWidth, 2.0f), &Black, nullptr, false);
				for (const float Side : {-1.0f, 1.0f})
				{
					AddPiece(FVector(Middle + Side * (Length * 0.5f + 1.0f), 0.0f, SideZ), FVector(2.0f, ModuleWidth, SideHeight), &Black, nullptr, false);
					AddPiece(FVector(Middle, Side * (ModuleWidth * 0.5f - 1.0f), SideZ), FVector(Length, 2.0f, SideHeight), &Black, nullptr, false);
				}
			}
		}
	}

	const float CrackVisibility = FMath::Clamp(CrackVisibilityByLevel.Get(HazardLevel), 0.0f, 1.0f);
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FVillaHazardEntry& Entry = Entries[Index];
		const float CenterX = Entry.StartX + Entry.Length * 0.5f;
		switch (Entry.Type)
		{
		case EVillaHazardType::FloorTrap:
		{
			if (Entry.bCollapsed)
			{
				break;
			}
			UStaticMeshComponent* Slab = AddPiece(FVector(CenterX, 0.0f, -FloorThickness * 0.5f),
				FVector(Entry.Length - 2.0f, ModuleWidth, FloorThickness), nullptr, FloorMaterial, true);
			TrapSlabs[Index] = Slab;
			// Cracks: dark hairlines across the slab, fewer and fainter at higher levels.
			FRandomStream CrackStream(PlacementIndex * 131 + Index);
			const int32 CrackCount = FMath::Max(1, FMath::RoundToInt(2.0f + 5.0f * CrackVisibility));
			const FLinearColor Color = FMath::Lerp(FLinearColor(0.32f, 0.32f, 0.3f), CrackColor, CrackVisibility);
			for (int32 Crack = 0; Crack < CrackCount; ++Crack)
			{
				const FVector CrackCenter(CenterX + CrackStream.FRandRange(-0.35f, 0.35f) * Entry.Length,
					CrackStream.FRandRange(-0.4f, 0.4f) * ModuleWidth, 0.3f);
				const float CrackLength = CrackStream.FRandRange(0.3f, 0.7f) * ModuleWidth * (0.5f + 0.5f * CrackVisibility);
				UStaticMeshComponent* Line = AddPiece(CrackCenter, FVector(1.5f + 2.0f * CrackVisibility, CrackLength, 0.4f), &Color,
					nullptr, false, FRotator(0.0f, CrackStream.FRandRange(-40.0f, 40.0f), 0.0f));
				Line->AttachToComponent(Slab, FAttachmentTransformRules::KeepWorldTransform);
			}
			break;
		}
		case EVillaHazardType::CollapsedFloor:
		{
			const FLinearColor Color = PlankColor;
			AddPiece(FVector(CenterX, Entry.PlankY, -3.0f), FVector(Entry.Length + 40.0f, Entry.PlankWidth, 6.0f), &Color, nullptr, true)
				->ComponentTags.Add(TEXT("FloorWood"));  // footsteps
			// Broken boards hang from both edges.
			const FLinearColor Splinter = FLinearColor(0.25f, 0.2f, 0.15f);
			AddPiece(FVector(Entry.StartX + 8.0f, ModuleWidth * 0.25f, -40.0f), FVector(10.0f, ModuleWidth * 0.3f, 60.0f), &Splinter, nullptr, false,
				FRotator(-25.0f, 0.0f, 0.0f));
			AddPiece(FVector(Entry.StartX + Entry.Length - 8.0f, -ModuleWidth * 0.2f, -40.0f), FVector(10.0f, ModuleWidth * 0.35f, 60.0f), &Splinter,
				nullptr, false, FRotator(25.0f, 0.0f, 0.0f));
			break;
		}
		case EVillaHazardType::SlipperyFloor:
		{
			// The wet sheen is plainer at low levels; the yellow sign only stands there at levels 1 and 2.
			const float Plainness = HazardLevel <= 1 ? 1.0f : (HazardLevel == 2 ? 0.6f : 0.3f);
			const FLinearColor Color = FMath::Lerp(FLinearColor(0.3f, 0.3f, 0.3f), WetColor, Plainness);
			AddPiece(FVector(CenterX, 0.0f, 0.4f), FVector(Entry.Length, ModuleWidth - 20.0f, 0.5f), &Color, nullptr, false);
			if (HazardLevel < 3)
			{
				const FLinearColor Sign = FLinearColor(0.95f, 0.78f, 0.05f);
				const float SignY = ModuleWidth * 0.5f - 60.0f;
				AddPiece(FVector(Entry.StartX - 30.0f, SignY, 35.0f), FVector(6.0f, 40.0f, 70.0f), &Sign, nullptr, false, FRotator(0.0f, 0.0f, 0.0f));
				AddPiece(FVector(Entry.StartX - 40.0f, SignY, 35.0f), FVector(6.0f, 40.0f, 70.0f), &Sign, nullptr, false, FRotator(25.0f, 0.0f, 0.0f));
			}
			break;
		}
		default:
			break;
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
