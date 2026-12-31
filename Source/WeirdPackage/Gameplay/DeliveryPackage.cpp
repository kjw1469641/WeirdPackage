// Copyright Epic Games, Inc. All Rights Reserved.

#include "DeliveryPackage.h"

#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "DeliveryDropoffZone.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsReplicationInterface.h"
#include "PackageEnvironmentVolume.h"
#include "PhysicsEngine/RadialForceComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "WeirdPackage/Core/WeirdPackageGameInstance.h"
#include "WeirdPackage/Core/WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/Data/GameSoundSet.h"
#include "WeirdPackage/Gameplay/Data/PackageDefinition.h"
#include "WeirdPackage/Gameplay/Data/WorldFeedbackCue.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"

ADeliveryPackage::ADeliveryPackage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = 0.1f;
	bReplicates = true;
	SetReplicateMovement(true);

	PackageMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PackageMesh"));
	SetRootComponent(PackageMesh);
	LeftHandGrip = CreateDefaultSubobject<USceneComponent>(TEXT("LeftHandGrip"));
	LeftHandGrip->SetupAttachment(PackageMesh);
	RightHandGrip = CreateDefaultSubobject<USceneComponent>(TEXT("RightHandGrip"));
	RightHandGrip->SetupAttachment(PackageMesh);
	PackageMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	PackageMesh->SetSimulatePhysics(true);
	// Not a replicated component: the actor's own movement replication moves it (see ServerMeshScale).
	PackageMesh->SetNotifyRigidBodyCollision(true);
	PackageMesh->OnComponentHit.AddDynamic(this, &ADeliveryPackage::HandlePackageHit);

	ExplosionForce = CreateDefaultSubobject<URadialForceComponent>(TEXT("ExplosionForce"));
	ExplosionForce->SetupAttachment(PackageMesh);
	ExplosionForce->bAutoActivate = false;
	ExplosionForce->bImpulseVelChange = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PadMesh(TEXT("/Game/Shop/Cushion/SM_CushionPad.SM_CushionPad"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoamMaterial(TEXT("/Game/Shop/Cushion/MI_Cushion_Foam.MI_Cushion_Foam"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> StrapMaterial(TEXT("/Game/Shop/Cushion/MI_Cushion_Strap.MI_Cushion_Strap"));
	CushionPadMesh = PadMesh.Object;
	CushionCornerMaterial = FoamMaterial.Object;
	CushionStrapMaterial = StrapMaterial.Object;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BrokenMesh(TEXT("/Game/Packages/SM_PackageBoxBroken.SM_PackageBoxBroken"));
	BrokenBoxMesh = BrokenMesh.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PressedMesh(TEXT("/Game/Packages/SM_PackageBoxPressed.SM_PackageBoxPressed"));
	PressedBoxMesh = PressedMesh.Object;
}

bool ADeliveryPackage::GetHandGripWorldTransforms(FTransform& LeftGrip, FTransform& RightGrip, bool bForceLowSideGrip, float PullBack) const
{
	LeftGrip = FTransform::Identity;
	RightGrip = FTransform::Identity;
	if (!IsValid(PackageMesh) || !PackageMesh->GetStaticMesh() || !IsValid(LeftHandGrip) || !IsValid(RightHandGrip))
	{
		return false;
	}
	LeftGrip = LeftHandGrip->GetComponentTransform();
	RightGrip = RightHandGrip->GetComponentTransform();
	if (bAutoHandGripsFromBounds)
	{
		FVector Min, Max;
		PackageMesh->GetLocalBounds(Min, Max);
		const FVector Center = (Min + Max) * 0.5;
		const FTransform& MeshWorld = PackageMesh->GetComponentTransform();
		const FVector Scale = MeshWorld.GetScale3D().GetAbs().ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
		// Short arms grip nearer the carrier (-X), never closer than a hand's width to the near edge.
		auto PullGripBack = [&](double GripX)
		{
			return PullBack > 0.0f ? FMath::Max(Min.X + 4.0 / Scale.X, GripX - PullBack / Scale.X) : GripX;
		};
		if (UsesLowSideGrip() || bForceLowSideGrip)
		{
			// On the side faces near the bottom, toward the far end (the box is carried with +X along the view).
			const double Depth = (Max.X - Min.X) * Scale.X;
			const double Height = (Max.Z - Min.Z) * Scale.Z;
			const double GripX = PullGripBack(Min.X + FMath::Min<double>(Depth * LowGripDepthFraction, LowGripMaxDepth) / Scale.X);
			const double GripZ = Min.Z + FMath::Min<double>(LowGripHeight, Height * LowGripMaxHeightFraction) / Scale.Z;
			const double Outset = LowGripOutset / Scale.Y;
			LeftGrip.AddToTranslation(MeshWorld.TransformVector(FVector(GripX, Min.Y - Outset, GripZ)));
			RightGrip.AddToTranslation(MeshWorld.TransformVector(FVector(GripX, Max.Y + Outset, GripZ)));
		}
		else
		{
			// TransformVector includes scale: grip spacing follows scaled boxes too.
			const double GripX = PullGripBack(Center.X);
			LeftGrip.AddToTranslation(MeshWorld.TransformVector(FVector(GripX, Min.Y, Center.Z)));
			RightGrip.AddToTranslation(MeshWorld.TransformVector(FVector(GripX, Max.Y, Center.Z)));
		}
	}
	// IK targets describe a pose, not a scale to apply to the character's hands.
	LeftGrip.SetScale3D(FVector::OneVector);
	RightGrip.SetScale3D(FVector::OneVector);
	return true;
}

bool ADeliveryPackage::GetTopSideGripWorldTransforms(float TopInset, float NearInset, double MaxWorldZ, FTransform& LeftGrip, FTransform& RightGrip) const
{
	LeftGrip = FTransform::Identity;
	RightGrip = FTransform::Identity;
	if (!IsValid(PackageMesh) || !PackageMesh->GetStaticMesh())
	{
		return false;
	}
	FVector Min, Max;
	PackageMesh->GetLocalBounds(Min, Max);
	const FVector Center = (Min + Max) * 0.5;
	const FTransform& MeshWorld = PackageMesh->GetComponentTransform();
	const FVector Scale = MeshWorld.GetScale3D().GetAbs().ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
	const double GripX = FMath::Min<double>(Center.X, Min.X + NearInset / Scale.X);
	const double GripZ = FMath::Max<double>(Center.Z, Max.Z - TopInset / Scale.Z);
	FVector Left = MeshWorld.TransformPosition(FVector(GripX, Min.Y, GripZ));
	FVector Right = MeshWorld.TransformPosition(FVector(GripX, Max.Y, GripZ));
	// A box reaching above the eyes: the wrists go down the sides to below eye level (not under the bottom face).
	const double Bottom = MeshWorld.TransformPosition(FVector(GripX, Center.Y, Min.Z)).Z + TopInset;
	Left.Z = FMath::Min(Left.Z, FMath::Max(MaxWorldZ, Bottom));
	Right.Z = FMath::Min(Right.Z, FMath::Max(MaxWorldZ, Bottom));
	LeftGrip.SetLocation(Left);
	RightGrip.SetLocation(Right);
	LeftGrip.SetRotation(MeshWorld.GetRotation());
	RightGrip.SetRotation(MeshWorld.GetRotation());
	return true;
}

void ADeliveryPackage::BeginLocalCarryPrediction()
{
	if (bLocalCarryPrediction || HasAuthority() || !PackageMesh)
	{
		return;
	}
	bLocalCarryPrediction = true;
	bLocalCarryHadGravity = PackageMesh->IsGravityEnabled();
	// Physics replication keeps pulling the body toward the last server state it was given, every physics step;
	// drop that target so only this client's own drive moves the box.
	if (UWorld* World = GetWorld())
	{
		if (FPhysScene* Scene = World->GetPhysicsScene())
		{
			if (IPhysicsReplication* Replication = Scene->GetPhysicsReplication())
			{
				Replication->RemoveReplicatedTarget(PackageMesh);
			}
		}
	}
	PackageMesh->SetSimulatePhysics(true);
	PackageMesh->SetEnableGravity(false);
}

void ADeliveryPackage::EndLocalCarryPrediction()
{
	if (!bLocalCarryPrediction)
	{
		return;
	}
	bLocalCarryPrediction = false;
	if (PackageMesh)
	{
		PackageMesh->SetEnableGravity(bLocalCarryHadGravity);
	}
	// Take the server's state again (thrown, dropped, stored).
	OnRep_ReplicatedMovement();
}

void ADeliveryPackage::SetLocalCartRide(bool bRiding)
{
	if (bLocalCartRide == bRiding || HasAuthority() || !PackageMesh)
	{
		return;
	}
	bLocalCartRide = bRiding;
	if (!bRiding)
	{
		if (!bLocalCarryPrediction)
		{
			OnRep_ReplicatedMovement();
		}
		return;
	}
	FPhysScene* Scene = GetWorld() ? GetWorld()->GetPhysicsScene() : nullptr;
	if (IPhysicsReplication* Replication = Scene ? Scene->GetPhysicsReplication() : nullptr)
	{
		Replication->RemoveReplicatedTarget(PackageMesh);
	}
}

void ADeliveryPackage::OnRep_ReplicatedMovement()
{
	const FRepMovement& Server = GetReplicatedMovement();
	if ((bLocalCarryPrediction || bLocalCartRide) && PackageMesh && Server.bRepPhysics && PackageMesh->IsSimulatingPhysics())
	{
		const float MaxError = bLocalCarryPrediction ? LocalCarryMaxError : LocalCartRideMaxError;
		const FVector ServerLocation = FRepMovement::RebaseOntoLocalOrigin(Server.Location, this);
		if (FVector::DistSquared(ServerLocation, PackageMesh->GetComponentLocation()) > FMath::Square(MaxError))
		{
			// Picked up straight into the hands on the server, or held back there: start again from its place. Not through
			// Super: the physics replication target it sets would stay and pull against this client's own drive.
			PackageMesh->SetWorldLocationAndRotation(ServerLocation, Server.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			PackageMesh->SetPhysicsLinearVelocity(Server.LinearVelocity);
			PackageMesh->SetPhysicsAngularVelocityInDegrees(Server.AngularVelocity);
		}
		return;
	}
	Super::OnRep_ReplicatedMovement();
}

void ADeliveryPackage::OnRep_AttachmentReplication()
{
	// A simulated body does not stay attached: physics off first, or the box stays where it was on this machine instead of
	// going to its shelf slot. (The replicated mesh component used to hide this, see ServerMeshScale.)
	if (GetAttachmentReplication().AttachParent && PackageMesh && PackageMesh->IsSimulatingPhysics())
	{
		PackageMesh->SetSimulatePhysics(false);
	}
	Super::OnRep_AttachmentReplication();
}

void ADeliveryPackage::MarkThrownBy(AWeirdPackageCharacter* Thrower, const FVector& Direction)
{
	if (HasAuthority())
	{
		ThrownBy = Thrower;
		ThrownTime = GetWorld()->GetTimeSeconds();
		FragileThrownTime = ThrownTime;
		ThrownDirection = Direction.GetSafeNormal2D();
	}
}

bool ADeliveryPackage::UsesLowSideGrip() const
{
	return bLowSideGripForLargerSizes && PackageSize != EPackageSize::Small;
}

void ADeliveryPackage::BeginPlay()
{
	Super::BeginPlay();
	ApplyPackageDefinition();

	// Size: remember the small scale once (a dispatch snapshot may have set it already), then grow to full size.
	if (HasAuthority() && PackageMesh)
	{
		if (BaseMeshScale.IsNearlyZero())
		{
			BaseMeshScale = PackageMesh->GetComponentScale();
		}
		if (!IsStoredInCargo())
		{
			PackageMesh->SetWorldScale3D(GetFullSizeMeshScale());
		}
	}
	// A restored (dispatched) box or a mirror copy of a cushioned one has bCushioned before it starts.
	RefreshCushionVisual();
	RefreshDamageVisual();

	SetActorTickEnabled(HasAuthority() && !bIsMirrorDecoy && !bIsLost && UsesTimedPackageRule());
	if (bIsLost)
	{
		ApplyLostState();
		return;
	}

	// Initial contacts are solver settling, not player-caused delivery damage.
	if (DamageArmingDelay <= 0.0f)
	{
		ArmDamage();
	}
	else
	{
		GetWorldTimerManager().SetTimer(DamageArmingTimerHandle, this, &ADeliveryPackage::ArmDamage, DamageArmingDelay, false);
	}

	if (!bIsMirrorDecoy && bRequiredForRound)
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
		{
			DeliveryGameState->RegisterRequiredPackage(this);
		}
	}

	if (!bIsMirrorDecoy)
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
		{
			DeliveryGameState->RegisterPackageForManifest(this);
		}
	}
}

void ADeliveryPackage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// A package seated in a truck cargo slot is in a safe zone: every timed rule pauses. So does a swallowed one.
	if (HasAuthority() && !bIsLost && !IsStoredInCargo() && !IsSwallowed())
	{
		UpdateCarbonatedPressure(DeltaSeconds);
		UpdateFragileGlass(DeltaSeconds);
		UpdateVentilationSensitiveFlowers(DeltaSeconds);
		UpdateVintageMirror();
	}
}

void ADeliveryPackage::ResetDamageState()
{
	if (bIsLost)
	{
		return;
	}

	bIsDamaged = false;
	RefreshDamageVisual();
	LastImpactStrength = 0.0f;
	LastImpactSpeed = 0.0f;
	GlassFloorExposureTime = 0.0f;
	SetGlassFloorExposureProgress(0.0f);
	bGlassWarningTriggered = false;
	FlowerDangerExposureTime = 0.0f;
	SetFlowerDangerExposureProgress(0.0f);
	bFlowerWarningTriggered = false;
	bFlowerOvergrown = false;
	SetCarbonatedPressure(0.0f);
	RainExposureTime = 0.0f;
	SetWetness(0.0f);
	bWetWarningTriggered = false;
	bSoaked = false;

	SetActorTickEnabled(HasAuthority() && !bIsMirrorDecoy && UsesTimedPackageRule());
}

bool ADeliveryPackage::MarkDelivered()
{
	if (bIsMirrorDecoy || bIsDelivered || bIsDetonated || bIsLost)
	{
		return false;
	}

	bIsDelivered = true;
	OnPackageDelivered.Broadcast(this);
	return true;
}

bool ADeliveryPackage::MarkLost()
{
	if (!HasAuthority() || bIsLost || bIsDelivered)
	{
		return false;
	}

	bIsLost = true;
	bIsLoadedForDispatch = false;
	if (!bIsMirrorDecoy)
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr)
		{
			DeliveryGameState->RegisterLostPackage(this);
		}
	}

	ApplyLostState();
	ForceNetUpdate();
	return true;
}

bool ADeliveryPackage::SetDeliveryZonePresence(ADeliveryDropoffZone* DeliveryZone, bool bPresent)
{
	if (!HasAuthority() || !IsValid(DeliveryZone) || bIsMirrorDecoy || bIsDetonated || bIsLost)
	{
		return false;
	}

	const bool bWasDelivered = bIsDelivered;
	if (bPresent)
	{
		ActiveDeliveryZones.Add(DeliveryZone);
	}
	else
	{
		ActiveDeliveryZones.Remove(DeliveryZone);
	}

	bIsDelivered = ActiveDeliveryZones.Num() > 0;
	return bWasDelivered != bIsDelivered;
}

void ADeliveryPackage::SetEnvironmentVolumePresence(APackageEnvironmentVolume* EnvironmentVolume, bool bPresent)
{
	if (!HasAuthority() || !IsValid(EnvironmentVolume))
	{
		return;
	}

	if (bPresent)
	{
		ActiveEnvironmentVolumes.Add(EnvironmentVolume);
	}
	else
	{
		ActiveEnvironmentVolumes.Remove(EnvironmentVolume);
	}
}

bool ADeliveryPackage::HearSpokenRecipientName(const FText& SpokenName, const FVector& SourceLocation, float SourceBroadcastRadius)
{
	if (!HasAuthority()
		|| !PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::RecipientNameToy
		|| bIsMirrorDecoy
		|| bToyAwakened
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost
		|| IsStoredInCargo())
	{
		return false;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld()
		? GetWorld()->GetGameState<AWeirdPackageGameState>()
		: nullptr;
	if (!DeliveryGameState || !DeliveryGameState->IsDeliveryPhaseActive())
	{
		return false;
	}

	const FString HeardName = SpokenName.ToString().TrimStartAndEnd();
	const FString ExpectedName = RecipientName.ToString().TrimStartAndEnd();
	if (HeardName.IsEmpty() || ExpectedName.IsEmpty() || !HeardName.Equals(ExpectedName, ESearchCase::IgnoreCase))
	{
		return false;
	}

	const float EffectiveHearingRange = FMath::Min(FMath::Max(ToyHearingRange, 0.0f), FMath::Max(SourceBroadcastRadius, 0.0f));
	if (EffectiveHearingRange <= 0.0f
		|| FVector::DistSquared(GetActorLocation(), SourceLocation) > FMath::Square(EffectiveHearingRange))
	{
		return false;
	}

	bToyAwakened = true;
	OnToyAwakened.Broadcast(this);
	PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback);
	BP_OnToyAwakenedEffect();
	NoteWitnessed(EPackageWitness::Outcome);
	ForceNetUpdate();

	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Magenta, TEXT("[DEBUG] 장난감 상자: 수신인 이름을 듣고 깨어났습니다."));
	}

	return true;
}

bool ADeliveryPackage::TryClaim(AWeirdPackageCharacter* ClaimingCharacter)
{
	if (!HasAuthority() || !IsValid(ClaimingCharacter) || bIsDelivered || bIsDetonated || bIsLost || IsSwallowed())
	{
		return false;
	}

	if (IsValid(HoldingCharacter) && HoldingCharacter != ClaimingCharacter)
	{
		return false;
	}

	HoldingCharacter = ClaimingCharacter;
	FragileThrownTime = -1.0f;
	UGameSoundSet::Play(this, &UGameSoundSet::BoxPick, GetActorLocation(), 1.0f, GetSoundPitch());
	return true;
}

float ADeliveryPackage::GetSoundPitch() const
{
	return PackageSize == EPackageSize::Large ? 0.82f : (PackageSize == EPackageSize::Medium ? 0.91f : 1.0f);
}

void ADeliveryPackage::MulticastImpactSound_Implementation(uint8 Hardness, float VolumeScale)
{
	UGameSoundSet::Play(this, Hardness >= 2 ? &UGameSoundSet::BoxHit : (Hardness == 1 ? &UGameSoundSet::BoxDrop : &UGameSoundSet::BoxSoft),
		GetActorLocation(), VolumeScale, GetSoundPitch());
}

void ADeliveryPackage::OnRep_HoldingCharacter()
{
	if (!PackageMesh || IsStoredInCargo() || IsSwallowed() || bIsLost)
	{
		return;
	}
	const bool bHeld = IsValid(HoldingCharacter);
	PackageMesh->SetEnableGravity(!bHeld);
	PackageMesh->CanCharacterStepUpOn = bHeld ? ECB_No : ECB_Yes;
	if (bHeld)
	{
		UGameSoundSet::Play(this, &UGameSoundSet::BoxPick, GetActorLocation(), 1.0f, GetSoundPitch());
	}
}

void ADeliveryPackage::SetStoredInTruck(ADeliveryTruck* Truck)
{
	if (HasAuthority() && StoredInTruck != Truck)
	{
		StoredInTruck = Truck;
		RefreshDamageVisual();
		// Not for the boxes put back on their shelves when the delivery map opens.
		if (IsStoredInCargo() && GetGameTimeSinceCreation() > 3.0f)
		{
			MulticastImpactSound(0, 1.0f);
		}
		ForceNetUpdate();
	}
}

float ADeliveryPackage::GetSizeScaleFactor() const
{
	switch (PackageSize)
	{
	case EPackageSize::Medium: return FMath::Max(1.0f, MediumSizeScale);
	case EPackageSize::Large: return FMath::Max(1.0f, LargeSizeScale);
	default: return 1.0f;
	}
}

float ADeliveryPackage::GetThrowScale() const
{
	switch (PackageSize)
	{
	case EPackageSize::Medium: return FMath::Clamp(MediumThrowScale, 0.0f, 1.0f);
	case EPackageSize::Large: return FMath::Clamp(LargeThrowScale, 0.0f, 1.0f);
	default: return 1.0f;
	}
}

FVector ADeliveryPackage::GetBaseMeshScale() const
{
	if (!BaseMeshScale.IsNearlyZero())
	{
		return BaseMeshScale;
	}
	return PackageMesh ? PackageMesh->GetComponentScale() / GetSizeScaleFactor() : FVector::OneVector;
}

FVector ADeliveryPackage::GetFullSizeMeshScale() const
{
	return GetBaseMeshScale() * GetSizeScaleFactor();
}

float ADeliveryPackage::GetEffectiveCarryDistanceOffset() const
{
	// A bigger box is held further out by the extra half depth, so its near face stays clear of the camera.
	float ExtraHalfDepth = 0.0f;
	if (PackageMesh && PackageMesh->GetStaticMesh())
	{
		const FVector Extent = PackageMesh->GetStaticMesh()->GetBounds().BoxExtent * GetBaseMeshScale();
		ExtraHalfDepth = FMath::Max(Extent.X, Extent.Y) * (GetSizeScaleFactor() - 1.0f);
	}
	return CarryDistanceOffset + ExtraHalfDepth - (UsesLowSideGrip() ? LowHoldPullIn : 0.0f);
}

float ADeliveryPackage::GetEffectiveCarryDownOffset() const
{
	const float Lift = PackageSize == EPackageSize::Large ? LargeCarryLift
		: PackageSize == EPackageSize::Medium ? MediumCarryLift
		: 0.0f;
	return CarryDownOffset - Lift;
}

void ADeliveryPackage::StartCargoInsertAnimation(const FTransform& TargetRelative)
{
	if (!HasAuthority() || !GetRootComponent())
	{
		return;
	}
	bCargoInsertAnimation = true;
	CargoAnimationStart = GetRootComponent()->GetRelativeTransform();
	CargoAnimationTarget = TargetRelative;
	CargoAnimationStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(CargoAnimationTimerHandle, this, &ADeliveryPackage::StepCargoAnimation, 1.0f / 60.0f, true);
}

void ADeliveryPackage::StartCargoExitAnimation()
{
	if (!HasAuthority() || !PackageMesh)
	{
		return;
	}
	bCargoInsertAnimation = false;
	if (PackageSize == EPackageSize::Small)
	{
		GetWorldTimerManager().ClearTimer(CargoAnimationTimerHandle);
		PackageMesh->SetWorldScale3D(GetFullSizeMeshScale());
		return;
	}
	CargoAnimationStart.SetScale3D(PackageMesh->GetComponentScale());
	CargoAnimationTarget.SetScale3D(GetFullSizeMeshScale());
	CargoAnimationStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(CargoAnimationTimerHandle, this, &ADeliveryPackage::StepCargoAnimation, 1.0f / 60.0f, true);
}

void ADeliveryPackage::StepCargoAnimation()
{
	USceneComponent* Root = GetRootComponent();
	if (!Root || bIsLost)
	{
		GetWorldTimerManager().ClearTimer(CargoAnimationTimerHandle);
		return;
	}
	const float Linear = FMath::Clamp((GetWorld()->GetTimeSeconds() - CargoAnimationStartTime) / FMath::Max(0.05f, CargoAnimationDuration), 0.0f, 1.0f);
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, Linear);
	if (bCargoInsertAnimation)
	{
		// Seated: slide along the attach parent's frame while the scale eases down to the small size.
		FTransform Blended;
		Blended.Blend(CargoAnimationStart, CargoAnimationTarget, Alpha);
		Root->SetRelativeTransform(Blended);
	}
	else
	{
		// Taken out: only the scale; the carrier moves the box.
		Root->SetWorldScale3D(FMath::Lerp(CargoAnimationStart.GetScale3D(), CargoAnimationTarget.GetScale3D(), Alpha));
	}
	ForceNetUpdate();
	if (Linear >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(CargoAnimationTimerHandle);
	}
}

void ADeliveryPackage::OnRep_PackageSize()
{
	// The server's mesh scale replicates as well (ServerMeshScale); this only covers the first frames before it arrives.
	if (PackageMesh && !IsStoredInCargo() && !BaseMeshScale.IsNearlyZero())
	{
		PackageMesh->SetWorldScale3D(GetFullSizeMeshScale());
	}
}

void ADeliveryPackage::PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker)
{
	Super::PreReplication(ChangedPropertyTracker);
	if (PackageMesh)
	{
		ServerMeshScale = PackageMesh->GetRelativeScale3D();
	}
}

void ADeliveryPackage::OnRep_ServerMeshScale()
{
	if (PackageMesh && !ServerMeshScale.IsNearlyZero())
	{
		PackageMesh->SetRelativeScale3D(ServerMeshScale);
	}
}

bool ADeliveryPackage::Swallow(AActor* Swallower)
{
	if (!HasAuthority() || !IsValid(Swallower) || IsSwallowed() || IsValid(HoldingCharacter) || IsStoredInCargo()
		|| bIsDelivered || bIsLost || bIsDetonated)
	{
		return false;
	}
	SwallowedBy = Swallower;
	ApplySwallowedState();
	ForceNetUpdate();
	return true;
}

bool ADeliveryPackage::ReleaseFromSwallow(const FVector& Location, const FVector& Velocity)
{
	if (!HasAuthority() || !IsSwallowed() || bIsLost)
	{
		return false;
	}
	SwallowedBy = nullptr;
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	ApplySwallowedState();
	if (PackageMesh && PackageMesh->IsSimulatingPhysics())
	{
		PackageMesh->SetPhysicsLinearVelocity(Velocity);
	}
	ForceNetUpdate();
	return true;
}

bool ADeliveryPackage::IsWaterSensitive() const
{
	return PackageDefinition
		&& (PackageDefinition->Material == EPackageMaterial::Paper || PackageDefinition->Material == EPackageMaterial::Electronics);
}

void ADeliveryPackage::AddRainExposure(float DeltaSeconds)
{
	if (!HasAuthority() || DeltaSeconds <= 0.0f || !IsWaterSensitive() || bIsMirrorDecoy
		|| bSoaked || bIsDamaged || bIsDelivered || bIsDetonated || bIsLost || IsStoredInCargo() || IsSwallowed())
	{
		return;
	}

	RainExposureTime += DeltaSeconds;
	const float DamageTime = FMath::Max(WetDamageTime, 0.1f);
	SetWetness(RainExposureTime / DamageTime);

	if (!bWetWarningTriggered && RainExposureTime >= FMath::Min(WetWarningTime, DamageTime))
	{
		bWetWarningTriggered = true;
		NotifyWetWarning();
		ForceNetUpdate();
	}
	if (RainExposureTime >= DamageTime)
	{
		bSoaked = true;
		NotifySoaked();
		DamagePackage(0.0f);
		ForceNetUpdate();
	}
}

void ADeliveryPackage::SetWetness(float NewWetness)
{
	const float Clamped = FMath::Clamp(NewWetness, 0.0f, 1.0f);
	if (FMath::IsNearlyEqual(Wetness, Clamped, 0.001f))
	{
		return;
	}
	Wetness = Clamped;
	OnRep_Wetness();
}

void ADeliveryPackage::OnRep_Wetness()
{
	OnWetnessChanged.Broadcast(this, Wetness);
	BP_OnWetnessChanged(Wetness);
}

void ADeliveryPackage::OnRep_WetWarningTriggered()
{
	if (bWetWarningTriggered)
	{
		NotifyWetWarning();
	}
}

void ADeliveryPackage::OnRep_Soaked()
{
	if (bSoaked)
	{
		NotifySoaked();
	}
}

void ADeliveryPackage::NotifyWetWarning()
{
	const EPackageMaterial PackageMaterial = PackageDefinition ? PackageDefinition->Material : EPackageMaterial::Standard;
	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, PackageMaterial == EPackageMaterial::Electronics
			? TEXT("[DEBUG] 전자기기 상자: 빗물이 스며들어 지직거립니다.")
			: TEXT("[DEBUG] 종이 상자: 비에 젖어 흐물흐물해집니다."));
	}
	BP_OnWetWarningEffect(PackageMaterial);
}

void ADeliveryPackage::NotifySoaked()
{
	const EPackageMaterial PackageMaterial = PackageDefinition ? PackageDefinition->Material : EPackageMaterial::Standard;
	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, PackageMaterial == EPackageMaterial::Electronics
			? TEXT("[DEBUG] 전자기기 상자: 합선됐습니다.")
			: TEXT("[DEBUG] 종이 상자: 다 젖어서 망가졌습니다."));
	}
	BP_OnSoakedEffect(PackageMaterial);
}

void ADeliveryPackage::OnRep_StoredInTruck()
{
	if (!PackageMesh || bIsLost)
	{
		return;
	}
	RefreshDamageVisual();
	if (IsStoredInCargo())
	{
		// Same as ADeliveryTruck::StorePackageInCargoSlot on the server.
		PackageMesh->SetSimulatePhysics(false);
		PackageMesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		if (GetAttachmentReplication().AttachParent)
		{
			OnRep_AttachmentReplication();
		}
	}
	else
	{
		// Simulation comes back through replicated movement once the package is detached.
		PackageMesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
	}
}

void ADeliveryPackage::OnRep_SwallowedBy()
{
	ApplySwallowedState();
}

void ADeliveryPackage::ApplySwallowedState()
{
	// A lost package keeps its own frozen state (ApplyLostState).
	if (bIsLost || !PackageMesh)
	{
		return;
	}
	const bool bSwallowed = IsSwallowed();
	SetActorHiddenInGame(bSwallowed);
	if (HasAuthority())
	{
		// Hidden with no collision would make the engine stop replicating it, and clients would destroy their copy.
		bAlwaysRelevant = bSwallowed;
	}
	if (bSwallowed)
	{
		PackageMesh->SetSimulatePhysics(false);
		PackageMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		PackageMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
		PackageMesh->SetSimulatePhysics(true);
	}
}

void ADeliveryPackage::ReleaseClaim(AWeirdPackageCharacter* ReleasingCharacter)
{
	if (HasAuthority() && HoldingCharacter == ReleasingCharacter)
	{
		HoldingCharacter = nullptr;
	}
}

void ADeliveryPackage::SetLoadedForDispatch(bool bNewLoadedForDispatch)
{
	if (HasAuthority() && !bIsLost)
	{
		bIsLoadedForDispatch = bNewLoadedForDispatch;
	}
}

void ADeliveryPackage::HandlePackageHit(
	UPrimitiveComponent* HitComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	// All package rules are server-authoritative; clients only receive their resulting state.
	if (!HasAuthority() || bIsDelivered || bIsDetonated || bIsLost || IsStoredInCargo())
	{
		return;
	}

	// Carried packages have physics off: their sweep hits carry no impulse, and GetMass would warn.
	if (!PackageMesh || !PackageMesh->IsSimulatingPhysics())
	{
		return;
	}

	// Heard everywhere, the warehouse included. Resting contact pushes by about 16 cm/s a step and stays silent.
	{
		const float Speed = NormalImpulse.Size() / FMath::Max(PackageMesh->GetMass(), 1.0f);
		const float Limit = FMath::Max(GetBreakSpeed(), 1.0f);
		const float Now = GetWorld()->GetTimeSeconds();
		const uint8 Hardness = Speed >= Limit * 0.7f ? 2 : (Speed >= Limit * 0.3f ? 1 : 0);
		// A tumbling box touches down many times a second: one knock, not a rattle (진우 2026-12-23). Only a harder blow cuts in.
		const float Since = Now - LastImpactSoundTime;
		if (Speed > 40.0f && (Since > 0.45f || (Since > 0.12f && Hardness > LastImpactHardness)) && GetGameTimeSinceCreation() > 2.0f)
		{
			LastImpactSoundTime = Now;
			LastImpactHardness = Hardness;
			MulticastImpactSound(Hardness, (bCushioned ? 0.6f : 1.0f) * FMath::GetMappedRangeValueClamped(FVector2f(40.0f, Limit), FVector2f(0.6f, 1.0f), Speed));
		}
	}

	// A freshly thrown box knocks over the player it hits (not the thrower). In the warehouse too: trolling.
	if (ThrownTime >= 0.0f)
	{
		AWeirdPackageCharacter* Victim = Cast<AWeirdPackageCharacter>(OtherActor);
		if (GetWorld()->GetTimeSeconds() - ThrownTime > ThrownHitWindow)
		{
			ThrownTime = -1.0f;
		}
		else if (IsValid(Victim) && Victim != ThrownBy.Get() && !Victim->IsRagdolling()
			&& !(Victim->HealthComponent && Victim->HealthComponent->bIsDowned))
		{
			const FVector Velocity = PackageMesh->GetPhysicsLinearVelocity();
			const float Speed = FMath::Max(Velocity.Size(), NormalImpulse.Size() / FMath::Max(PackageMesh->GetMass(), 1.0f));
			if (Speed >= ThrownHitMinSpeed)
			{
				ThrownTime = -1.0f;
				const float Damage = PackageSize == EPackageSize::Large ? ThrownHitDamage.Z
					: PackageSize == EPackageSize::Medium ? ThrownHitDamage.Y : ThrownHitDamage.X;
				AController* ThrowerController = ThrownBy.IsValid() ? ThrownBy->GetController() : nullptr;
				UGameplayStatics::ApplyDamage(Victim, Damage, ThrowerController, this, UDamageType::StaticClass());
				// The throw direction: by the time OnHit runs the contact has already turned the box's velocity around.
				const FVector Path = !ThrownDirection.IsNearlyZero() ? ThrownDirection
					: (Velocity.IsNearlyZero() ? (Victim->GetActorLocation() - GetActorLocation()) : Velocity).GetSafeNormal2D();
				Victim->PlayRagdoll(Victim->ImpactRagdollTime, Path * ThrownHitKnockback + FVector(0.0f, 0.0f, ThrownHitLift));
			}
		}
	}

	// Warehouse loading is intentionally consequence-free. Damage rules start only after truck departure.
	if (const AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		if (!DeliveryGameState->IsDeliveryPhaseActive())
		{
			return;
		}
	}

	LastImpactStrength = NormalImpulse.Size() * (bCushioned ? CushionImpactScale : 1.0f);
	const float PackageMass = FMath::Max(PackageMesh->GetMass(), 1.0f);
	LastImpactSpeed = LastImpactStrength / PackageMass;
	OnPackageImpact.Broadcast(this, LastImpactStrength);

	float BreakSpeed = GetBreakSpeed();
	if (PackageDefinition && PackageDefinition->Fragility == EPackageFragility::Fragile && !bCushioned
		&& FragileThrownTime >= 0.0f && GetWorld()->GetTimeSeconds() - FragileThrownTime <= FragileThrownWindow
		&& OtherActor != ThrownBy.Get())  // leaving the thrower's own hands is not a landing
	{
		BreakSpeed = FMath::Min(BreakSpeed, FragileThrownBreakSpeed);
	}
	const bool bWillBeDamaged = bIsDamageArmed && !bIsDamaged && LastImpactSpeed >= BreakSpeed;
	if (bIsDamageArmed && !bIsDamaged)
	{
		AddCarbonatedPressure(LastImpactSpeed);
	}

	// DEBUG: This is intentionally event-driven, so one line is shown for each physical collision.
	if (bShowImpactDebug && GEngine)
	{
		const TCHAR* DamageResult = !bIsDamageArmed ? TEXT("Ignored: arming") : (bWillBeDamaged ? TEXT("DAMAGED") : (bIsDamaged ? TEXT("Already damaged") : TEXT("Safe")));
		const FColor DebugColor = bWillBeDamaged ? FColor::Red : FColor::Yellow;
		const FString DebugText = FString::Printf(
			TEXT("[DEBUG] Raw: %.0f | Impact: %.0f cm/s / Threshold: %.0f cm/s -> %s"),
			LastImpactStrength,
			LastImpactSpeed,
			BreakSpeed,
			DamageResult);
		GEngine->AddOnScreenDebugMessage(-1, ImpactDebugDisplayDuration, DebugColor, DebugText);
	}

	if (bWillBeDamaged)
	{
		DamagePackage(LastImpactStrength);
	}
}

void ADeliveryPackage::ArmDamage()
{
	bIsDamageArmed = true;
}

float ADeliveryPackage::GetBreakSpeed() const
{
	return PackageDefinition && PackageDefinition->Fragility == EPackageFragility::Fragile ? FragileBreakSpeed : NormalBreakSpeed;
}

void ADeliveryPackage::ApplyPackageDefinition()
{
	if (!PackageDefinition)
	{
		return;
	}

	DamageRatingPenalty = PackageDefinition->DamageRatingPenalty;
	LossRatingPenalty = PackageDefinition->LossRatingPenalty;
	GlassFloorWarningTime = PackageDefinition->GlassFloorWarningTime;
	GlassFloorBreakTime = PackageDefinition->GlassFloorBreakTime;
	GlassGroundCheckDistance = PackageDefinition->GlassGroundCheckDistance;
	FlowerWarningTime = PackageDefinition->FlowerWarningTime;
	FlowerOvergrowthTime = PackageDefinition->FlowerOvergrowthTime;
	MirrorDecoyOffset = PackageDefinition->MirrorDecoyOffset;
	ToyHearingRange = PackageDefinition->ToyHearingRange;
	WetWarningTime = PackageDefinition->WetWarningTime;
	WetDamageTime = PackageDefinition->WetDamageTime;
	CarbonatedMinimumImpactFraction = PackageDefinition->CarbonatedMinimumImpactFraction;
	CarbonatedPressurePerImpact = PackageDefinition->CarbonatedPressurePerImpact;
	CarbonatedPressureDecayRate = PackageDefinition->CarbonatedPressureDecayRate;
	CarbonatedWarningThreshold = PackageDefinition->CarbonatedWarningThreshold;
	CarbonatedCriticalThreshold = PackageDefinition->CarbonatedCriticalThreshold;
}

void ADeliveryPackage::PlayConfiguredFeedback(const FWorldFeedbackCue& Cue, ADeliveryPackage* VisualTarget)
{
	ADeliveryPackage* TargetPackage = IsValid(VisualTarget) ? VisualTarget : this;
	UWorldFeedbackLibrary::PlayFeedbackCue(
		this,
		Cue,
		TargetPackage->GetActorTransform(),
		TargetPackage->PackageMesh);
}

void ADeliveryPackage::AddCarbonatedPressure(float ImpactSpeed)
{
	if (!PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::Carbonated
		|| bIsDamaged
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost)
	{
		return;
	}

	const float SafeDamageThreshold = FMath::Max(GetBreakSpeed(), 1.0f);
	const float ImpactFraction = FMath::Clamp(ImpactSpeed / SafeDamageThreshold, 0.0f, 1.0f);
	const float MinimumFraction = FMath::Clamp(CarbonatedMinimumImpactFraction, 0.0f, 0.99f);
	if (ImpactFraction < MinimumFraction)
	{
		return;
	}

	const float EffectiveImpact = (ImpactFraction - MinimumFraction) / (1.0f - MinimumFraction);
	SetCarbonatedPressure(CarbonatedPressure + EffectiveImpact * CarbonatedPressurePerImpact);
}

void ADeliveryPackage::UpdateCarbonatedPressure(float DeltaSeconds)
{
	if (!PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::Carbonated
		|| CarbonatedPressure <= 0.0f
		|| bIsDamaged
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost)
	{
		return;
	}

	SetCarbonatedPressure(CarbonatedPressure - CarbonatedPressureDecayRate * DeltaSeconds);
}

void ADeliveryPackage::SetCarbonatedPressure(float NewPressure)
{
	const float ClampedPressure = FMath::Clamp(NewPressure, 0.0f, 1.0f);
	const ECarbonatedPressureState NewState = CalculateCarbonatedPressureState(ClampedPressure);
	const bool bPressureChanged = !FMath::IsNearlyEqual(CarbonatedPressure, ClampedPressure, 0.001f);
	const ECarbonatedPressureState PreviousState = CarbonatedPressureState;
	const bool bStateChanged = PreviousState != NewState;

	CarbonatedPressure = ClampedPressure;
	CarbonatedPressureState = NewState;

	if (bPressureChanged)
	{
		NotifyCarbonatedPressureChanged();
	}

	if (bStateChanged)
	{
		NotifyCarbonatedPressureStateChanged(PreviousState);
		ForceNetUpdate();
	}
}

ECarbonatedPressureState ADeliveryPackage::CalculateCarbonatedPressureState(float Pressure) const
{
	const float WarningThreshold = FMath::Clamp(CarbonatedWarningThreshold, 0.0f, 1.0f);
	const float CriticalThreshold = FMath::Clamp(FMath::Max(CarbonatedCriticalThreshold, WarningThreshold), 0.0f, 1.0f);
	if (Pressure >= CriticalThreshold)
	{
		return ECarbonatedPressureState::Critical;
	}

	return Pressure >= WarningThreshold ? ECarbonatedPressureState::Warning : ECarbonatedPressureState::Stable;
}

void ADeliveryPackage::NotifyCarbonatedPressureChanged()
{
	OnCarbonatedPressureChanged.Broadcast(this, CarbonatedPressure);
	BP_OnCarbonatedPressureChanged(CarbonatedPressure);
}

void ADeliveryPackage::NotifyCarbonatedPressureStateChanged(ECarbonatedPressureState PreviousState)
{
	OnCarbonatedPressureStateChanged.Broadcast(this, CarbonatedPressureState);
	/** Only a rise is a warning; settling back from Critical to Warning is good news and stays silent. */
	if (PackageDefinition && CarbonatedPressureState > PreviousState)
	{
		if (CarbonatedPressureState == ECarbonatedPressureState::Warning)
		{
			PlayConfiguredFeedback(PackageDefinition->WarningFeedback);
		}
		else if (CarbonatedPressureState == ECarbonatedPressureState::Critical)
		{
			PlayConfiguredFeedback(PackageDefinition->CriticalFeedback);
		}
	}
	BP_OnCarbonatedPressureStateChanged(CarbonatedPressureState);
	if (CarbonatedPressureState != ECarbonatedPressureState::Stable)
	{
		NoteWitnessed(EPackageWitness::Warning);
	}

	if (bShowRuleStateDebug && GEngine && CarbonatedPressureState != ECarbonatedPressureState::Stable)
	{
		const bool bCritical = CarbonatedPressureState == ECarbonatedPressureState::Critical;
		GEngine->AddOnScreenDebugMessage(
			-1,
			2.0f,
			bCritical ? FColor::Red : FColor::Yellow,
			bCritical ? TEXT("[DEBUG] 탄산 상자: 압력이 위험 수준입니다.") : TEXT("[DEBUG] 탄산 상자: 내부에서 흔들리는 소리가 납니다."));
	}
}

void ADeliveryPackage::DamagePackage(float DamageSourceStrength)
{
	if (!HasAuthority() || bIsDamaged || bIsDelivered || bIsDetonated || bIsLost)
	{
		return;
	}

	bIsDamaged = true;
	if (PackageMesh)
	{
		const FVector Up = PackageMesh->GetComponentTransform().InverseTransformVectorNoScale(FVector::UpVector);
		const int32 Axis = FMath::Abs(Up.Z) >= FMath::Max(FMath::Abs(Up.X), FMath::Abs(Up.Y)) ? 2 : (FMath::Abs(Up.X) >= FMath::Abs(Up.Y) ? 0 : 1);
		BrokenTopSide = uint8(Axis * 2 + (Up[Axis] < 0.0 ? 1 : 0));
	}
	RefreshDamageVisual();

	if (PackageDefinition && PackageDefinition->HandlingRule == EPackageHandlingRule::Carbonated)
	{
		Detonate();
	}
	else if (PackageDefinition && PackageDefinition->HandlingRule == EPackageHandlingRule::FragileGlass)
	{
		MulticastGlassBroken();
	}

	if (!bIsMirrorDecoy)
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
		{
			DeliveryGameState->ChangeTeamRating(DamageRatingPenalty);
			DeliveryGameState->SetPackageDamagedForManifest(this, true);
		}
	}

	MulticastPackageDamaged(DamageSourceStrength);
	ForceNetUpdate();
}

void ADeliveryPackage::UpdateFragileGlass(float DeltaSeconds)
{
	if (!PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::FragileGlass
		|| bIsDamaged
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost)
	{
		return;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld()
		? GetWorld()->GetGameState<AWeirdPackageGameState>()
		: nullptr;
	const bool bShouldAccumulate = DeliveryGameState
		&& DeliveryGameState->IsDeliveryPhaseActive()
		&& !IsValid(HoldingCharacter)
		&& IsRestingOnSupportingSurface();
	if (!bShouldAccumulate)
	{
		ResetFragileGlassExposure();
		return;
	}

	GlassFloorExposureTime += DeltaSeconds;
	const float BreakTime = FMath::Max(GlassFloorBreakTime, 0.0f);
	const float WarningTime = FMath::Clamp(GlassFloorWarningTime, 0.0f, BreakTime);
	SetGlassFloorExposureProgress(BreakTime > 0.0f ? GlassFloorExposureTime / BreakTime : 1.0f);

	if (!bGlassWarningTriggered && GlassFloorExposureTime >= WarningTime)
	{
		bGlassWarningTriggered = true;
		MulticastGlassWarning();
		ForceNetUpdate();
	}

	if (GlassFloorExposureTime >= BreakTime)
	{
		DamagePackage(0.0f);
		SetActorTickEnabled(false);
	}
}

void ADeliveryPackage::ResetFragileGlassExposure()
{
	if (GlassFloorExposureTime <= 0.0f && !bGlassWarningTriggered && GlassFloorExposureProgress <= 0.0f)
	{
		return;
	}

	GlassFloorExposureTime = 0.0f;
	bGlassWarningTriggered = false;
	SetGlassFloorExposureProgress(0.0f);
	ForceNetUpdate();
}

void ADeliveryPackage::SetGlassFloorExposureProgress(float NewProgress)
{
	const float ClampedProgress = FMath::Clamp(NewProgress, 0.0f, 1.0f);
	if (FMath::IsNearlyEqual(GlassFloorExposureProgress, ClampedProgress, 0.001f))
	{
		return;
	}

	GlassFloorExposureProgress = ClampedProgress;
	NotifyGlassFloorExposureProgressChanged();
}

void ADeliveryPackage::NotifyGlassFloorExposureProgressChanged()
{
	OnGlassFloorExposureChanged.Broadcast(this, GlassFloorExposureProgress);
	BP_OnGlassFloorExposureChanged(GlassFloorExposureProgress);
}

void ADeliveryPackage::UpdateVentilationSensitiveFlowers(float DeltaSeconds)
{
	if (!PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::VentilationSensitiveFlowers
		|| bFlowerOvergrown
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost)
	{
		return;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld()
		? GetWorld()->GetGameState<AWeirdPackageGameState>()
		: nullptr;
	if (!DeliveryGameState || !DeliveryGameState->IsDeliveryPhaseActive() || !IsInDarkEnclosedEnvironment())
	{
		return;
	}

	FlowerDangerExposureTime += DeltaSeconds;
	const float OvergrowthTime = FMath::Max(FlowerOvergrowthTime, 0.0f);
	const float WarningTime = FMath::Clamp(FlowerWarningTime, 0.0f, OvergrowthTime);
	SetFlowerDangerExposureProgress(OvergrowthTime > 0.0f ? FlowerDangerExposureTime / OvergrowthTime : 1.0f);

	if (!bFlowerWarningTriggered && FlowerDangerExposureTime >= WarningTime)
	{
		bFlowerWarningTriggered = true;
		NotifyFlowerWarning();
		ForceNetUpdate();
	}

	if (FlowerDangerExposureTime >= OvergrowthTime)
	{
		bFlowerOvergrown = true;
		NotifyFlowerOvergrown();
		SetActorTickEnabled(false);
		ForceNetUpdate();
	}
}

void ADeliveryPackage::SetFlowerDangerExposureProgress(float NewProgress)
{
	const float ClampedProgress = FMath::Clamp(NewProgress, 0.0f, 1.0f);
	if (FMath::IsNearlyEqual(FlowerDangerExposureProgress, ClampedProgress, 0.001f))
	{
		return;
	}

	FlowerDangerExposureProgress = ClampedProgress;
	NotifyFlowerDangerExposureProgressChanged();
}

void ADeliveryPackage::NotifyFlowerDangerExposureProgressChanged()
{
	OnFlowerDangerExposureChanged.Broadcast(this, FlowerDangerExposureProgress);
	BP_OnFlowerDangerExposureChanged(FlowerDangerExposureProgress);
}

void ADeliveryPackage::UpdateVintageMirror()
{
	if (!PackageDefinition
		|| PackageDefinition->HandlingRule != EPackageHandlingRule::VintageMirror
		|| bIsMirrorDecoy
		|| bMirrorDecoyCreated
		|| bIsDelivered
		|| bIsDetonated
		|| bIsLost
		|| !IsInReflectiveEnvironment())
	{
		return;
	}

	const AWeirdPackageGameState* DeliveryGameState = GetWorld()
		? GetWorld()->GetGameState<AWeirdPackageGameState>()
		: nullptr;
	if (DeliveryGameState && DeliveryGameState->IsDeliveryPhaseActive())
	{
		SpawnMirrorDecoy();
	}
}

void ADeliveryPackage::SpawnMirrorDecoy()
{
	if (!HasAuthority() || bIsMirrorDecoy || bMirrorDecoyCreated || !GetWorld())
	{
		return;
	}

	const FVector DecoyLocation = GetActorTransform().TransformPosition(MirrorDecoyOffset);
	FTransform DecoyTransform(GetActorQuat(), DecoyLocation, FVector::OneVector);
	ADeliveryPackage* DecoyPackage = GetWorld()->SpawnActorDeferred<ADeliveryPackage>(
		GetClass(),
		DecoyTransform,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!DecoyPackage)
	{
		return;
	}

	DecoyPackage->PackageDefinition = PackageDefinition;
	DecoyPackage->DeliveryAddressId = DeliveryAddressId;
	DecoyPackage->DeliveryOrderId = DeliveryOrderId;
	DecoyPackage->RecipientName = RecipientName;
	DecoyPackage->DisplayAddress = DisplayAddress;
	DecoyPackage->bRequiredForRound = false;
	DecoyPackage->DeliveryRatingReward = 0.0f;
	DecoyPackage->bIsMirrorDecoy = true;
	// Looks and behaves like the real box, cushioning and damage included.
	DecoyPackage->bIsDamaged = bIsDamaged;
	DecoyPackage->BrokenTopSide = BrokenTopSide;
	DecoyPackage->bCushioned = bCushioned;
	DecoyPackage->CushionImpactScale = CushionImpactScale;
	DecoyPackage->PackageSize = PackageSize;
	DecoyPackage->BaseMeshScale = GetBaseMeshScale();
	UGameplayStatics::FinishSpawningActor(DecoyPackage, DecoyTransform);
	if (DecoyPackage->PackageMesh && PackageMesh)
	{
		DecoyPackage->PackageMesh->SetWorldScale3D(PackageMesh->GetComponentScale());
	}

	bMirrorDecoyCreated = true;
	MirrorDecoyPackage = DecoyPackage;
	OnMirrorDuplicated.Broadcast(this, DecoyPackage);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback, DecoyPackage);
	}
	BP_OnMirrorDuplicatedEffect(DecoyPackage);
	NoteWitnessed(EPackageWitness::Outcome);
	ForceNetUpdate();
	DecoyPackage->ForceNetUpdate();

	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, TEXT("[DEBUG] 빈티지 거울 상자: 반사된 가짜 상자가 생성되었습니다."));
	}
}

bool ADeliveryPackage::IsRestingOnSupportingSurface() const
{
	if (!PackageMesh || !GetWorld())
	{
		return false;
	}

	const FBoxSphereBounds MeshBounds = PackageMesh->Bounds;
	const FVector TraceStart = MeshBounds.Origin;
	const FVector TraceEnd = TraceStart - FVector::UpVector * (MeshBounds.BoxExtent.Z + GlassGroundCheckDistance);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FragileGlassGroundCheck), false, this);
	QueryParams.AddIgnoredActor(this);

	FHitResult GroundHit;
	return GetWorld()->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_Visibility, QueryParams)
		&& GroundHit.ImpactNormal.Z >= 0.5f;
}

bool ADeliveryPackage::IsInDarkEnclosedEnvironment() const
{
	bool bHasDarkCondition = false;
	bool bHasEnclosedCondition = false;
	for (const TWeakObjectPtr<APackageEnvironmentVolume>& WeakVolume : ActiveEnvironmentVolumes)
	{
		const APackageEnvironmentVolume* EnvironmentVolume = WeakVolume.Get();
		if (!EnvironmentVolume)
		{
			continue;
		}

		bHasDarkCondition |= EnvironmentVolume->bDark;
		bHasEnclosedCondition |= EnvironmentVolume->bEnclosed;
		if (bHasDarkCondition && bHasEnclosedCondition)
		{
			return true;
		}
	}

	return false;
}

bool ADeliveryPackage::IsInReflectiveEnvironment() const
{
	for (const TWeakObjectPtr<APackageEnvironmentVolume>& WeakVolume : ActiveEnvironmentVolumes)
	{
		const APackageEnvironmentVolume* EnvironmentVolume = WeakVolume.Get();
		if (EnvironmentVolume && EnvironmentVolume->bReflective)
		{
			return true;
		}
	}

	return false;
}

bool ADeliveryPackage::UsesTimedPackageRule() const
{
	if (!PackageDefinition)
	{
		return false;
	}

	return PackageDefinition->HandlingRule == EPackageHandlingRule::Carbonated
		|| PackageDefinition->HandlingRule == EPackageHandlingRule::FragileGlass
		|| PackageDefinition->HandlingRule == EPackageHandlingRule::VentilationSensitiveFlowers
		|| PackageDefinition->HandlingRule == EPackageHandlingRule::VintageMirror;
}

void ADeliveryPackage::NotifyFlowerWarning()
{
	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Yellow, TEXT("[DEBUG] 생화 상자: 잎과 뿌리가 움직이기 시작합니다."));
	}

	OnFlowerWarning.Broadcast(this);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->WarningFeedback);
	}
	BP_OnFlowerWarningEffect();
	NoteWitnessed(EPackageWitness::Warning);
}

void ADeliveryPackage::NotifyFlowerOvergrown()
{
	if (bShowRuleStateDebug && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Red, TEXT("[DEBUG] 생화 상자: 덩굴이 과성장했습니다."));
	}

	OnFlowerOvergrown.Broadcast(this);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback);
	}
	BP_OnFlowerOvergrownEffect();
	NoteWitnessed(EPackageWitness::Outcome);
}

void ADeliveryPackage::OnRep_FlowerWarningTriggered()
{
	if (bFlowerWarningTriggered)
	{
		NotifyFlowerWarning();
	}
}

void ADeliveryPackage::OnRep_FlowerOvergrown()
{
	if (bFlowerOvergrown)
	{
		NotifyFlowerOvergrown();
	}
}

void ADeliveryPackage::OnRep_FlowerDangerExposureProgress()
{
	NotifyFlowerDangerExposureProgressChanged();
}

void ADeliveryPackage::OnRep_MirrorDecoyPackage()
{
	if (IsValid(MirrorDecoyPackage.Get()))
	{
		OnMirrorDuplicated.Broadcast(this, MirrorDecoyPackage.Get());
		if (PackageDefinition)
		{
			PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback, MirrorDecoyPackage.Get());
		}
		BP_OnMirrorDuplicatedEffect(MirrorDecoyPackage.Get());
		NoteWitnessed(EPackageWitness::Outcome);
	}
}

void ADeliveryPackage::OnRep_ToyAwakened()
{
	if (bToyAwakened)
	{
		OnToyAwakened.Broadcast(this);
		if (PackageDefinition)
		{
			PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback);
		}
		BP_OnToyAwakenedEffect();
		NoteWitnessed(EPackageWitness::Outcome);

		if (bShowRuleStateDebug && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Magenta, TEXT("[DEBUG] 장난감 상자: 수신인 이름을 듣고 깨어났습니다."));
		}
	}
}

void ADeliveryPackage::OnRep_IsLost()
{
	if (bIsLost)
	{
		ApplyLostState();
	}
}

void ADeliveryPackage::OnRep_CarbonatedPressure()
{
	NotifyCarbonatedPressureChanged();
}

void ADeliveryPackage::OnRep_CarbonatedPressureState(ECarbonatedPressureState PreviousState)
{
	NotifyCarbonatedPressureStateChanged(PreviousState);
}

void ADeliveryPackage::OnRep_GlassFloorExposureProgress()
{
	NotifyGlassFloorExposureProgressChanged();
}

void ADeliveryPackage::ApplyLostState()
{
	if (HasAuthority() && IsValid(HoldingCharacter))
	{
		HoldingCharacter->ForceReleasePackage(this);
	}

	GetWorldTimerManager().ClearTimer(DamageArmingTimerHandle);
	SetActorTickEnabled(false);
	if (PackageMesh)
	{
		PackageMesh->SetSimulatePhysics(false);
		PackageMesh->SetEnableGravity(false);
		PackageMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (!bLostPresentationApplied)
	{
		bLostPresentationApplied = true;
		OnPackageLost.Broadcast(this);
		if (PackageDefinition)
		{
			PlayConfiguredFeedback(PackageDefinition->LossFeedback);
		}
		BP_OnPackageLostEffect();
	}

	SetActorHiddenInGame(true);
}

void ADeliveryPackage::MulticastGlassWarning_Implementation()
{
	OnGlassWarning.Broadcast(this);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->WarningFeedback);
	}
	BP_OnGlassWarningEffect();
	NoteWitnessed(EPackageWitness::Warning);
}

void ADeliveryPackage::MulticastGlassBroken_Implementation()
{
	OnGlassBroken.Broadcast(this);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback);
	}
	BP_OnGlassBrokenEffect();
	NoteWitnessed(EPackageWitness::Outcome);
}

void ADeliveryPackage::MulticastCarbonatedDetonated_Implementation()
{
	OnPackageDetonated.Broadcast(this);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->OutcomeFeedback);
	}
	BP_OnCarbonatedDetonatedEffect();
	NoteWitnessed(EPackageWitness::Outcome);
}

void ADeliveryPackage::NoteWitnessed(uint8 EventBits)
{
	if (IsRunningDedicatedServer() || bIsMirrorDecoy || !PackageDefinition
		|| PackageDefinition->HandlingRule == EPackageHandlingRule::Standard || !GetWorld())
	{
		return;
	}
	PendingWitnessBits |= EventBits;
	WitnessChecksLeft = FMath::Max(1, FMath::CeilToInt(WitnessLingerSeconds / 0.5f));
	RecheckWitness();
	if (PendingWitnessBits != 0 && !GetWorldTimerManager().IsTimerActive(WitnessTimerHandle))
	{
		GetWorldTimerManager().SetTimer(WitnessTimerHandle, this, &ADeliveryPackage::RecheckWitness, 0.5f, true);
	}
}

void ADeliveryPackage::RecheckWitness()
{
	UWorld* World = GetWorld();
	UWeirdPackageGameInstance* GameInstance = World ? World->GetGameInstance<UWeirdPackageGameInstance>() : nullptr;
	const AWeirdPackageGameState* GameState = World ? World->GetGameState<AWeirdPackageGameState>() : nullptr;
	const bool bSeen = GameInstance && GameState && PackageDefinition
		&& (IsSeenByLocalPlayer(this) || IsSeenByLocalPlayer(MirrorDecoyPackage.Get()));
	if (bSeen)
	{
		GameInstance->NoteWitnessedPackage(GameState->RunId, PackageDefinition->HandlingRule, PendingWitnessBits);
	}
	if (bSeen || --WitnessChecksLeft <= 0 || !GameInstance)
	{
		PendingWitnessBits = 0;
		GetWorldTimerManager().ClearTimer(WitnessTimerHandle);
	}
}

bool ADeliveryPackage::IsSeenByLocalPlayer(const AActor* Target) const
{
	UWorld* World = GetWorld();
	APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
	if (!Pawn || !IsValid(Target))
	{
		return false;
	}
	if (Target == this && HoldingCharacter.Get() == Pawn)
	{
		return true;
	}
	FVector EyeLocation;
	FRotator EyeRotation;
	Controller->GetPlayerViewPoint(EyeLocation, EyeRotation);
	const FVector ToTarget = Target->GetActorLocation() - EyeLocation;
	if (ToTarget.SizeSquared() > FMath::Square(WitnessDistance)
		|| FVector::DotProduct(ToTarget.GetSafeNormal(), EyeRotation.Vector()) < FMath::Cos(FMath::DegreesToRadians(WitnessViewAngle)))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PackageWitness), false);
	Params.AddIgnoredActor(Pawn);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	return !World->LineTraceSingleByChannel(Hit, EyeLocation, Target->GetActorLocation(), ECC_Visibility, Params);
}

bool ADeliveryPackage::ApplyCushion(float ImpactScale)
{
	if (!HasAuthority() || bCushioned || bIsDetonated || bIsLost || bIsDelivered || bIsMirrorDecoy)
	{
		return false;
	}
	bCushioned = true;
	CushionImpactScale = FMath::Clamp(ImpactScale, 0.0f, 1.0f);
	RefreshCushionVisual();
	MulticastShopToolApplied(false);
	ForceNetUpdate();
	return true;
}

void ADeliveryPackage::OnRep_Cushioned()
{
	RefreshCushionVisual();
}

void ADeliveryPackage::RefreshCushionVisual()
{
	if (!bCushioned || CushionPads.Num() > 0 || GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay()
		|| !PackageMesh || !PackageMesh->GetStaticMesh() || !CushionPadMesh)
	{
		return;
	}

	// Everything is worked out in world centimetres, then turned into the mesh's local space (the pads are its children,
	// so they grow and shrink with the box afterwards).
	FVector Min, Max;
	PackageMesh->GetLocalBounds(Min, Max);
	const FVector Center = (Min + Max) * 0.5;
	const FVector Scale = PackageMesh->GetComponentScale().GetAbs().ComponentMax(FVector(UE_KINDA_SMALL_NUMBER));
	const FVector Size = (Max - Min) * Scale;
	const FVector PadSize = CushionPadMesh->GetBoundingBox().GetSize().ComponentMax(FVector(1.0));
	const FVector PadCenter = CushionPadMesh->GetBoundingBox().GetCenter();

	auto AddPad = [&](const FVector& Offset, const FVector& WorldSize, UMaterialInterface* Material)
	{
		UStaticMeshComponent* Pad = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Pad->SetStaticMesh(CushionPadMesh);
		if (Material)
		{
			Pad->SetMaterial(0, Material);
		}
		Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pad->SetGenerateOverlapEvents(false);
		Pad->SetCanEverAffectNavigation(false);
		Pad->SetupAttachment(PackageMesh);
		Pad->SetVisibility(!bIsDamaged);
		const FVector RelativeScale = WorldSize / (PadSize * Scale);
		Pad->SetRelativeScale3D(RelativeScale);
		Pad->SetRelativeLocation(Center + Offset / Scale - PadCenter * RelativeScale);
		Pad->RegisterComponent();
		CushionPads.Add(Pad);
	};

	const double Corner = Size.GetMin() * CushionCornerFraction;
	const FVector CornerOffset = Size * 0.5 - FVector(Corner * 0.5 - CushionCornerOutset);
	for (int32 SX = -1; SX <= 1; SX += 2)
	{
		for (int32 SY = -1; SY <= 1; SY += 2)
		{
			for (int32 SZ = -1; SZ <= 1; SZ += 2)
			{
				AddPad(CornerOffset * FVector(double(SX), double(SY), double(SZ)), FVector(Corner), CushionCornerMaterial);
			}
		}
	}

	// The strap: four bars lying on the side faces, round the middle.
	const double T = CushionStrapThickness;
	const double W = CushionStrapWidth;
	for (int32 S = -1; S <= 1; S += 2)
	{
		AddPad(FVector(S * (Size.X + T) * 0.5, 0.0, 0.0), FVector(T, Size.Y + 2.0 * T, W), CushionStrapMaterial);
		AddPad(FVector(0.0, S * (Size.Y + T) * 0.5, 0.0), FVector(Size.X + 2.0 * T, T, W), CushionStrapMaterial);
	}
}

void ADeliveryPackage::OnRep_Damaged()
{
	RefreshDamageVisual();
}

void ADeliveryPackage::RefreshDamageVisual()
{
	if (GetNetMode() == NM_DedicatedServer || !HasActorBegunPlay() || !PackageMesh || !BrokenBoxMesh || (!bIsDamaged && !BrokenBox))
	{
		return;
	}
	if (!BrokenBox)
	{
		BrokenBox = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		BrokenBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BrokenBox->SetGenerateOverlapEvents(false);
		BrokenBox->SetCanEverAffectNavigation(false);
		BrokenBox->SetupAttachment(PackageMesh);
		BrokenBox->RegisterComponent();
	}
	// A slot seats every box upright, whichever side was up when it broke.
	const bool bPressed = IsStoredInCargo() && PressedBoxMesh;
	BrokenBox->SetStaticMesh(bPressed ? PressedBoxMesh : BrokenBoxMesh);
	const uint8 TopSide = bPressed ? 4 : BrokenTopSide;
	FVector Top = FVector::ZeroVector;
	Top[FMath::Min(TopSide / 2, 2)] = TopSide % 2 ? -1.0 : 1.0;
	BrokenBox->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::UpVector, Top));

	// Only what is drawn changes: the children (cushion pads, broken box) are switched one by one.
	BrokenBox->SetVisibility(bIsDamaged);
	PackageMesh->SetVisibility(!bIsDamaged);
	for (UStaticMeshComponent* Pad : CushionPads)
	{
		if (Pad)
		{
			Pad->SetVisibility(!bIsDamaged);   // the box they were fitted to has lost its corners
		}
	}
}

bool ADeliveryPackage::CanBeRepaired() const
{
	return bIsDamaged && !bIsDetonated && !bIsLost && !bIsDelivered && !bIsMirrorDecoy;
}

bool ADeliveryPackage::RepairDamage()
{
	if (!HasAuthority() || !CanBeRepaired())
	{
		return false;
	}
	// The damage penalty comes back (it is still pending in this round's rating change) and the pay is full again.
	if (AWeirdPackageGameState* DeliveryGameState = GetWorld()->GetGameState<AWeirdPackageGameState>())
	{
		DeliveryGameState->ChangeTeamRating(-DamageRatingPenalty);
		DeliveryGameState->SetPackageDamagedForManifest(this, false);
	}
	ResetDamageState();
	MulticastShopToolApplied(true);
	ForceNetUpdate();
	return true;
}

void ADeliveryPackage::MulticastShopToolApplied_Implementation(bool bRepaired)
{
	BP_OnShopToolApplied(bRepaired);
}

void ADeliveryPackage::MulticastPackageDamaged_Implementation(float DamageSourceStrength)
{
	OnPackageDamaged.Broadcast(this, DamageSourceStrength);
	if (PackageDefinition)
	{
		PlayConfiguredFeedback(PackageDefinition->DamageFeedback);
	}
	BP_OnPackageDamagedEffect(DamageSourceStrength);
}

void ADeliveryPackage::Detonate()
{
	if (bIsDetonated)
	{
		return;
	}

	bIsDetonated = true;
	SetCarbonatedPressure(1.0f);
	UE_LOG(LogTemp, Log, TEXT("탄산 상자가 터졌어요"));
	if (!bIsMirrorDecoy)
	{
		if (AWeirdPackageGameState* DeliveryGameState = GetWorld() ? GetWorld()->GetGameState<AWeirdPackageGameState>() : nullptr)
		{
			DeliveryGameState->SetPackageDestroyedForManifest(this, true);
		}
	}

	const float ExplosionRadius = PackageDefinition ? PackageDefinition->ExplosionRadius : 450.0f;
	const float ExplosionImpulse = PackageDefinition ? PackageDefinition->ExplosionImpulse : 120000.0f;
	const float ExplosionDamage = PackageDefinition ? PackageDefinition->ExplosionPlayerDamage : 30.0f;
	if (ExplosionForce)
	{
		ExplosionForce->Radius = ExplosionRadius;
		ExplosionForce->ImpulseStrength = ExplosionImpulse;
		ExplosionForce->FireImpulse();
	}

	if (ExplosionDamage > 0.0f && ExplosionRadius > 0.0f)
	{
		TArray<AActor*> IgnoredActors;
		IgnoredActors.Add(this);
		UGameplayStatics::ApplyRadialDamage(
			this,
			ExplosionDamage,
			GetActorLocation(),
			ExplosionRadius,
			UDamageType::StaticClass(),
			IgnoredActors,
			this,
			nullptr,
			true);
	}

	MulticastCarbonatedDetonated();
	ForceNetUpdate();
}

void ADeliveryPackage::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADeliveryPackage, PackageDefinition);
	DOREPLIFETIME(ADeliveryPackage, ServerMeshScale);
	DOREPLIFETIME(ADeliveryPackage, DeliveryAddressId);
	DOREPLIFETIME(ADeliveryPackage, DeliveryOrderId);
	DOREPLIFETIME(ADeliveryPackage, RecipientName);
	DOREPLIFETIME(ADeliveryPackage, DisplayAddress);
	DOREPLIFETIME(ADeliveryPackage, bRequiredForRound);
	DOREPLIFETIME(ADeliveryPackage, DeliveryRatingReward);
	DOREPLIFETIME(ADeliveryPackage, LossRatingPenalty);
	DOREPLIFETIME(ADeliveryPackage, bIsDamaged);
	DOREPLIFETIME(ADeliveryPackage, BrokenTopSide);
	DOREPLIFETIME(ADeliveryPackage, bCushioned);
	DOREPLIFETIME(ADeliveryPackage, CushionImpactScale);
	DOREPLIFETIME(ADeliveryPackage, bIsDelivered);
	DOREPLIFETIME(ADeliveryPackage, bIsDetonated);
	DOREPLIFETIME(ADeliveryPackage, CarbonatedPressure);
	DOREPLIFETIME(ADeliveryPackage, CarbonatedPressureState);
	DOREPLIFETIME(ADeliveryPackage, bIsLost);
	DOREPLIFETIME(ADeliveryPackage, SwallowedBy);
	DOREPLIFETIME(ADeliveryPackage, Wetness);
	DOREPLIFETIME(ADeliveryPackage, bWetWarningTriggered);
	DOREPLIFETIME(ADeliveryPackage, bSoaked);
	DOREPLIFETIME(ADeliveryPackage, bGlassWarningTriggered);
	DOREPLIFETIME(ADeliveryPackage, GlassFloorExposureProgress);
	DOREPLIFETIME(ADeliveryPackage, bFlowerWarningTriggered);
	DOREPLIFETIME(ADeliveryPackage, bFlowerOvergrown);
	DOREPLIFETIME(ADeliveryPackage, FlowerDangerExposureProgress);
	DOREPLIFETIME(ADeliveryPackage, bIsMirrorDecoy);
	DOREPLIFETIME(ADeliveryPackage, bMirrorDecoyCreated);
	DOREPLIFETIME(ADeliveryPackage, MirrorDecoyPackage);
	DOREPLIFETIME(ADeliveryPackage, bToyAwakened);
	DOREPLIFETIME(ADeliveryPackage, HoldingCharacter);
	DOREPLIFETIME(ADeliveryPackage, bIsLoadedForDispatch);
	DOREPLIFETIME(ADeliveryPackage, StoredInTruck);
	DOREPLIFETIME(ADeliveryPackage, PackageSize);
	DOREPLIFETIME(ADeliveryPackage, BaseMeshScale);
}
