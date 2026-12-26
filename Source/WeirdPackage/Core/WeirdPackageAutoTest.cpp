// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeirdPackageAutoTest.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "ChaosVehicleMovementComponent.h"
#include "WeirdPackageGameInstance.h"
#include "WeirdPackageGameMode.h"
#include "WeirdPackageGameState.h"
#include "WeirdPackage/Gameplay/DeliveryDropoffZone.h"
#include "WeirdPackage/Gameplay/DeliveryPackage.h"
#include "WeirdPackage/Gameplay/Vehicles/DeliveryTruck.h"
#include "WeirdPackage/Gameplay/Villa/VillaModule.h"
#include "WeirdPackage/Player/PlayerHealthComponent.h"
#include "WeirdPackage/Player/WeirdPackageCharacter.h"
#include "WeirdPackage/Player/CourierAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "AnimationRuntime.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "UnrealClient.h"
#include "Misc/App.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"

namespace
{
	/** Warehouse visits in this process, so the second visit (after the return vote) ends the test. */
	int32 GAutoTestWarehouseVisits = 0;
	/** Hard stop for each process, in case a step never completes. */
	constexpr double AutoTestProcessTimeout = 420.0;
	double GAutoTestProcessStart = 0.0;

	FString Vec(const FVector& V)
	{
		return FString::Printf(TEXT("(%.1f,%.1f,%.1f)"), V.X, V.Y, V.Z);
	}

	const TCHAR* SizeName(EPackageSize Size)
	{
		switch (Size)
		{
		case EPackageSize::Medium: return TEXT("M");
		case EPackageSize::Large: return TEXT("L");
		default: return TEXT("S");
		}
	}
}

bool UWeirdPackageAutoTestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	// -WPCartShot runs its own hand cart scenario (WeirdPackagePlayerController::RunCartShotStep) instead.
	return World && World->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), TEXT("WPAutoTest"))
		&& !FParse::Param(FCommandLine::Get(), TEXT("WPCartShot"));
}

void UWeirdPackageAutoTestSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const ENetMode NetMode = InWorld.GetNetMode();
	const FString MapName = InWorld.GetMapName();
	if (MapName.Contains(TEXT("MainMenu")) && FParse::Param(FCommandLine::Get(), TEXT("WPFullLoop")))
	{
		bActive = true;
		MapKind = EMapKind::Menu;
		Log(TEXT("BEGIN main menu"));
		return;
	}
	if (NetMode != NM_ListenServer && NetMode != NM_Client)
	{
		return;
	}
	MapKind = MapName.Contains(TEXT("DeliveryTestMap")) ? EMapKind::Warehouse
		: (MapName.Contains(TEXT("Neighborhood")) || MapName.Contains(TEXT("Villa")) ? EMapKind::Delivery : EMapKind::Unknown);
	if (MapKind == EMapKind::Unknown)
	{
		return;
	}

	bActive = true;
	bServer = NetMode == NM_ListenServer;
	if (GAutoTestProcessStart <= 0.0)
	{
		GAutoTestProcessStart = FPlatformTime::Seconds();
	}
	if (MapKind == EMapKind::Warehouse)
	{
		++GAutoTestWarehouseVisits;
	}
	Log(FString::Printf(TEXT("BEGIN map=%s visit=%d"), *MapName, GAutoTestWarehouseVisits));
}

TStatId UWeirdPackageAutoTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWeirdPackageAutoTestSubsystem, STATGROUP_Tickables);
}

void UWeirdPackageAutoTestSubsystem::Tick(float DeltaTime)
{
	if (!bActive || !GetWorld() || !GetWorld()->HasBegunPlay())
	{
		return;
	}
	static const bool bFullLoop = FParse::Param(FCommandLine::Get(), TEXT("WPFullLoop"));
	if (FPlatformTime::Seconds() - GAutoTestProcessStart > (bFullLoop ? 600.0 : AutoTestProcessTimeout))
	{
		Log(TEXT("TIMEOUT process, exiting"));
		bActive = false;
		FPlatformMisc::RequestExit(false);
		return;
	}

	WorldTime += DeltaTime;
	StepTime += DeltaTime;
	SampleTimer += DeltaTime;

	// Nothing is rendered in these headless processes, so bones would never refresh and hand positions would be stale.
	for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
	{
		if (USkeletalMeshComponent* Mesh = It->GetMesh())
		{
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		if (USkeletalMeshComponent* Arms = It->FirstPersonArms)
		{
			Arms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
	}
	if (bFullLoop)
	{
		TickLoop(DeltaTime);
		return;
	}
	// "-WPAnimShowcase": instead of the test, the client walks, runs and carries in the warehouse while the host films it.
	static const bool bShowcase = FParse::Param(FCommandLine::Get(), TEXT("WPAnimShowcase"));
	if (bShowcase && MapKind == EMapKind::Warehouse)
	{
		bServer ? TickServerShowcase(DeltaTime) : TickClientShowcase(DeltaTime);
		return;
	}
	if (MapKind == EMapKind::Warehouse)
	{
		bServer ? TickServerWarehouse(DeltaTime) : TickClientWarehouse(DeltaTime);
	}
	else
	{
		bServer ? TickServerDelivery(DeltaTime) : TickClientDelivery(DeltaTime);
	}
	if (bServer)
	{
		TickRagdollVideo(DeltaTime);
	}
}

namespace
{
	/**
	 * Showcase carry measure (2026-12-09, 진우: walking and running, the box drifts away from the body and off the
	 * hands, worse running): per gait (stand / walk / run), how far each hand bone is from its grip on the box and
	 * how far the box centre is from the body (horizontal). Third person = the 3P mesh as others see it; first person
	 * = the camera arms on the carrier's own screen.
	 */
	struct FCarryHandStats
	{
		double Sum[3][4] = {};
		float Max[3][4] = {};
		int32 Count[3] = {};
	};

	/**
	 * How far an arm is stretched (2026-12-21, 진우: "팔은 많이 늘어나는거야?"): upper arm + forearm length now over
	 * their length in the reference pose (1 = not stretched; the hand IK may stretch up to MaxArmStretch).
	 */
	float ArmStretchRatio(const USkeletalMeshComponent* Mesh, FName HandBone)
	{
		const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		const FName Lower = Asset ? Mesh->GetParentBone(HandBone) : NAME_None;
		const FName Upper = Lower.IsNone() ? NAME_None : Mesh->GetParentBone(Lower);
		if (Upper.IsNone())
		{
			return 0.0f;
		}
		const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
		const FVector Scale = Mesh->GetComponentScale();
		auto RefPos = [&](FName Bone)
		{
			const int32 Index = Ref.FindBoneIndex(Bone);
			return Index == INDEX_NONE ? FVector::ZeroVector : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index).GetLocation() * Scale;
		};
		const double RefLength = FVector::Dist(RefPos(Upper), RefPos(Lower)) + FVector::Dist(RefPos(Lower), RefPos(HandBone));
		const double Length = FVector::Dist(Mesh->GetSocketLocation(Upper), Mesh->GetSocketLocation(Lower))
			+ FVector::Dist(Mesh->GetSocketLocation(Lower), Mesh->GetSocketLocation(HandBone));
		return RefLength > 1.0 ? static_cast<float>(Length / RefLength) : 0.0f;
	}

	// Held: the carrier's held box (NetworkHeldComponent is protected; the subsystem, a friend, passes it in).
	void MeasureCarryHands(const AWeirdPackageCharacter* Courier, const UPrimitiveComponent* Held, bool bFirstPerson, FCarryHandStats& Stats)
	{
		const USkeletalMeshComponent* Mesh = Courier ? (bFirstPerson ? Courier->FirstPersonArms.Get() : Courier->GetMesh()) : nullptr;
		if (!Mesh || !Courier->HasHeldPackage() || !IsValid(Held))
		{
			return;
		}
		FTransform GripL, GripR;
		if (bFirstPerson ? !Courier->GetFirstPersonGripWorldTransforms(GripL, GripR)
			: !Courier->GetHeldPackageHandIKTargetsInSpace(Mesh, GripL, GripR))
		{
			return;
		}
		if (!bFirstPerson)
		{
			GripL = GripL * Mesh->GetComponentTransform();
			GripR = GripR * Mesh->GetComponentTransform();
		}
		const float Speed = Courier->GetVelocity().Size2D();
		const int32 Gait = Speed < 50.0f ? 0 : Speed < 400.0f ? 1 : 2;
		FVector ToBox = Held->GetComponentLocation() - Courier->GetActorLocation();
		ToBox.Z = 0.0f;
		// The two grips are not ordered left / right: each hand against the nearer one (as fp_arms_ hand_to_grip does).
		auto HandGap = [&](const TCHAR* Bone)
		{
			const FVector Hand = Mesh->GetSocketLocation(Bone);
			return static_cast<float>(FMath::Min(FVector::Dist(Hand, GripL.GetLocation()), FVector::Dist(Hand, GripR.GetLocation())));
		};
		const float Stretch = 0.5f * (ArmStretchRatio(Mesh, TEXT("hand_L")) + ArmStretchRatio(Mesh, TEXT("hand_R")));
		const float Values[4] = { HandGap(TEXT("hand_L")), HandGap(TEXT("hand_R")), static_cast<float>(ToBox.Size()), Stretch };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Stats.Sum[Gait][Index] += Values[Index];
			Stats.Max[Gait][Index] = FMath::Max(Stats.Max[Gait][Index], Values[Index]);
		}
		++Stats.Count[Gait];
	}

	FString DescribeCarryHands(const FCarryHandStats& Stats)
	{
		static const TCHAR* Names[3] = { TEXT("stand"), TEXT("walk"), TEXT("run") };
		FString Out;
		for (int32 Gait = 0; Gait < 3; ++Gait)
		{
			const int32 N = FMath::Max(1, Stats.Count[Gait]);
			Out += FString::Printf(TEXT(" %s(n=%d hand_L %.1f/%.1f hand_R %.1f/%.1f box_from_body %.1f/%.1f arm_stretch %.2f/%.2f)"), Names[Gait], Stats.Count[Gait],
				Stats.Sum[Gait][0] / N, Stats.Max[Gait][0], Stats.Sum[Gait][1] / N, Stats.Max[Gait][1], Stats.Sum[Gait][2] / N, Stats.Max[Gait][2],
				Stats.Sum[Gait][3] / N, Stats.Max[Gait][3]);
		}
		return Out + TEXT(" (avg/max cm, arm_stretch x)");
	}
}

void UWeirdPackageAutoTestSubsystem::TickClientShowcase(float DeltaTime)
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!Me || !PlayerController)
	{
		return;
	}
	ShowcaseTime += DeltaTime;
	const float T = ShowcaseTime - 3.0f;
	if (T < 0.0f)
	{
		return;
	}
	// Empty-handed: stand, walk out, run out, run back. Then pick up the box the host laid at the start and walk and run
	// with it. Times are game seconds (the host slows the game to a quarter while it films).
	const bool bBack = T >= 7.0f && T < 11.0f;
	const bool bWalk = (T >= 2.0f && T < 4.5f) || (T >= 12.5f && T < 15.0f);
	const bool bRun = (T >= 4.5f && T < 7.0f) || bBack || (T >= 15.0f && T < 17.5f);
	PlayerController->SetControlRotation(FRotator(0.0f, bBack ? 180.0f : 0.0f, 0.0f));
	if (Me->bIsSprinting != bRun)
	{
		Me->SetSprinting(bRun);
	}
	if (bWalk || bRun)
	{
		Me->AddMovementInput(FRotator(0.0f, bBack ? 180.0f : 0.0f, 0.0f).Vector(), 1.0f);
	}
	ADeliveryPackage* Nearest = nullptr;
	if (T >= 11.5f && !bShowcaseGrabbed && !Me->HasHeldPackage())
	{
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && (!Nearest || FVector::Dist(It->GetActorLocation(), Me->GetActorLocation()) < FVector::Dist(Nearest->GetActorLocation(), Me->GetActorLocation())))
			{
				Nearest = *It;
			}
		}
	}
	// Reach once the host has laid the box in front (within 300 cm), or give up waiting at T 13.
	if (T >= 12.0f && !bShowcaseGrabbed && !Me->HasHeldPackage()
		&& ((Nearest && FVector::Dist(Nearest->GetActorLocation(), Me->GetActorLocation()) < 300.0f) || T >= 13.0f))
	{
		bShowcaseGrabbed = true;
		Log(FString::Printf(TEXT("SHOWCASE grab %s dist=%.0f"), *GetNameSafe(Nearest), Nearest ? FVector::Dist(Nearest->GetActorLocation(), Me->GetActorLocation()) : -1.0f));
		if (Nearest)
		{
			Me->ServerRequestGrabPackage(Nearest);
		}
	}
	static FCarryHandStats CarryHands;
	MeasureCarryHands(Me, Me->NetworkHeldComponent, true, CarryHands);
	// The carrier's own first-person view while it holds the box (only when this client renders: run_showcase.ps1 -Fp),
	// 10 frames a real second like the host's film (진우 2026-12-09: "1인칭일 때도 봐야지").
	static int32 FpFrame = 0;
	static double FpLastShot = 0.0;
	if (FApp::CanEverRender() && Me->HasHeldPackage() && FpFrame < 800 && FPlatformTime::Seconds() - FpLastShot >= 0.1)
	{
		FpLastShot = FPlatformTime::Seconds();
		Screenshot(*FString::Printf(TEXT("fpshow_%04d"), FpFrame++));
	}
	// Then throw the box (2026-12-15: couriers B/C/D in the game); the host knocks the body over a little later.
	if (T >= 18.0f && !bShowcaseThrown && Me->HasHeldPackage())
	{
		bShowcaseThrown = true;
		Log(TEXT("SHOWCASE throw"));
		Me->TryThrow();
	}
	if (T > 24.0f)
	{
		Log(TEXT("RESULT showcase_fp_hands") + DescribeCarryHands(CarryHands));
		Log(TEXT("SHOWCASE client done"));
		bActive = false;
		FPlatformMisc::RequestExit(false);
	}
}

void UWeirdPackageAutoTestSubsystem::TickServerShowcase(float DeltaTime)
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	APlayerController* HostController = GetWorld()->GetFirstPlayerController();
	ShowcaseTime += DeltaTime;
	static FCarryHandStats CarryHands;
	if (Client)
	{
		MeasureCarryHands(Client, Client->NetworkHeldComponent, false, CarryHands);
	}
	if (!Client || !HostController)
	{
		if (bShowcaseStarted || ShowcaseTime > 120.0f)
		{
			Log(TEXT("RESULT showcase_tp_hands") + DescribeCarryHands(CarryHands));
			Log(FString::Printf(TEXT("SHOWCASE host done frames=%d"), ShowcaseFrame));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (!bShowcaseStarted)
	{
		bShowcaseStarted = true;
		ShowcaseStart = Client->GetActorLocation();
		ShowcaseFacingYaw = Client->GetActorRotation().Yaw;
		GetWorld()->GetWorldSettings()->SetTimeDilation(ShowcaseTimeDilation);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ShowcaseCamera = GetWorld()->SpawnActor<ACameraActor>(ShowcaseStart, FRotator::ZeroRotator, Params);
		if (ShowcaseCamera.IsValid())
		{
			ShowcaseCamera->GetCameraComponent()->SetFieldOfView(40.0f);
			HostController->SetViewTarget(ShowcaseCamera.Get());
		}
		Log(FString::Printf(TEXT("SHOWCASE start client=%s dilation=%.2f"), *Vec(ShowcaseStart), ShowcaseTimeDilation));
	}
	// Once the client has run back and stopped (it reaches for the box a second later), lay the box 110 cm in front of it
	// wherever it stopped. Keyed to its motion, not a clock: the host's clock starts earlier than the client's
	// (11-24 second take laid it at the very start and the client walked past it).
	const float ClientT = ShowcaseTime - 3.0f;
	const FVector ClientVelocity = Client->GetVelocity();
	if (!bShowcaseSawRunBack && bShowcaseFacingFromMotion
		&& FVector::DotProduct(ClientVelocity.GetSafeNormal2D(), FRotator(0.0f, ShowcaseFacingYaw, 0.0f).Vector()) < -0.7f
		&& ClientVelocity.Size2D() > 300.0f)
	{
		bShowcaseSawRunBack = true;
		Log(TEXT("SHOWCASE client running back"));
	}
	if (bShowcaseSawRunBack && ClientVelocity.Size2D() < 10.0f && !bShowcaseBoxMoved && !Client->HasHeldPackage())
	{
		bShowcaseBoxMoved = true;
		ADeliveryPackage* Box = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && !IsValid(It->HoldingCharacter) && (!Box || It->PackageSize < Box->PackageSize))
			{
				Box = *It;
			}
		}
		// It faces the way it first walked out when it reaches for the box.
		const FVector Ahead = FRotator(0.0f, ShowcaseFacingYaw, 0.0f).Vector();
		PlacePackageOnFloor(Box, Client->GetActorLocation() + Ahead * 110.0f);
		Log(FString::Printf(TEXT("SHOWCASE box %s laid in front of the client at %s"), *GetNameSafe(Box), *Vec(Client->GetActorLocation())));
	}
	// After the client has carried the box and thrown it, knock it over (the stumble ragdoll on its own physics asset).
	if (Client->HasHeldPackage())
	{
		bShowcaseSawHold = true;
	}
	else if (bShowcaseSawHold && ShowcaseReleasedAt < 0.0f)
	{
		ShowcaseReleasedAt = ShowcaseTime;
		Log(TEXT("SHOWCASE client let go of the box"));
	}
	if (ShowcaseReleasedAt >= 0.0f && !bShowcaseRagdolled && ShowcaseTime - ShowcaseReleasedAt > 1.5f)
	{
		bShowcaseRagdolled = true;
		const FVector Ahead = FRotator(0.0f, ShowcaseFacingYaw, 0.0f).Vector();
		Client->PlayRagdoll(2.5f, Ahead * 350.0f + FVector(0.0f, 0.0f, 200.0f));
		Log(FString::Printf(TEXT("SHOWCASE ragdoll %s phys=%s"), *GetNameSafe(Client->GetMesh()->GetSkeletalMeshAsset()),
			*GetNameSafe(Client->GetMesh()->GetPhysicsAsset())));
	}
	if (bShowcaseRagdolled && ShowcaseRagdollLog < 6 && Client->IsRagdolling() && ShowcaseTime - ShowcaseLastLog >= 0.4f)
	{
		++ShowcaseRagdollLog;
		Log(FString::Printf(TEXT("SHOWCASE ragdoll pelvis=%s head=%s"), *Vec(Client->GetMesh()->GetBoneLocation(TEXT("pelvis"))),
			*Vec(Client->GetMesh()->GetBoneLocation(TEXT("head")))));
	}
	// Once it walks out, the camera sides with the way it actually goes (the first take filmed its back all along).
	if (!bShowcaseFacingFromMotion && ClientT > 2.5f && Client->GetVelocity().Size2D() > 50.0f)
	{
		bShowcaseFacingFromMotion = true;
		ShowcaseFacingYaw = Client->GetVelocity().Rotation().Yaw;
		Log(FString::Printf(TEXT("SHOWCASE walking out along yaw %.0f (actor yaw %.0f)"), ShowcaseFacingYaw, Client->GetActorRotation().Yaw));
	}
	if (ShowcaseCamera.IsValid())
	{
		// 600 cm off, 40 degrees right of the way the client faced at the start, following it (the front shows going
		// out and carrying; the back shows running back).
		// Limp, it looks at the body itself (the capsule only follows it on the owner).
		const FVector Target = Client->IsRagdolling()
			? Client->GetMesh()->GetBoneLocation(TEXT("pelvis")) + FVector(0.0f, 0.0f, 20.0f)
			: Client->GetActorLocation() + FVector(0.0f, 0.0f, 10.0f);
		// A wall in between (B/C/D run further and the camera ended up behind the warehouse wall, 2026-12-19): film from
		// another side that is clear (right, left, then behind), keeping a side as long as it stays clear.
		static float SideYaw = 40.0f;
		FCollisionQueryParams WallParams(SCENE_QUERY_STAT(ShowcaseCamera), false, Client);
		WallParams.AddIgnoredActor(ShowcaseCamera.Get());
		auto CameraAt = [&](float Side, float& OutClear)
		{
			const FVector Want = Target + FRotator(0.0f, ShowcaseFacingYaw + Side, 0.0f).Vector() * 600.0f + FVector(0.0f, 0.0f, 90.0f);
			FHitResult Wall;
			if (GetWorld()->LineTraceSingleByObjectType(Wall, Target, Want, FCollisionObjectQueryParams(ECC_WorldStatic), WallParams)
				&& Wall.bBlockingHit)
			{
				OutClear = Wall.Distance;
				return Wall.Location + (Target - Want).GetSafeNormal() * 30.0f;
			}
			OutClear = TNumericLimits<float>::Max();
			return Want;
		};
		float Clear = 0.0f;
		FVector CameraLocation = CameraAt(SideYaw, Clear);
		if (Clear < 400.0f)
		{
			float BestClear = Clear;
			for (const float Side : { 40.0f, -40.0f, 140.0f, -140.0f })
			{
				float SideClear = 0.0f;
				const FVector Location = CameraAt(Side, SideClear);
				if (SideClear > BestClear)
				{
					BestClear = SideClear;
					SideYaw = Side;
					CameraLocation = Location;
				}
			}
		}
		ShowcaseCamera->SetActorLocationAndRotation(CameraLocation, (Target - CameraLocation).Rotation());
	}
	if (ShowcaseTime - ShowcaseLastLog >= 1.0f)
	{
		ShowcaseLastLog = ShowcaseTime;
		Log(FString::Printf(TEXT("SHOWCASE t=%.1f client=%s yaw=%.0f speed=%.0f holds=%d"), ClientT, *Vec(Client->GetActorLocation()),
			Client->GetActorRotation().Yaw, Client->GetVelocity().Size2D(), Client->HasHeldPackage() ? 1 : 0));
	}
	// Frames on a real-time clock (the game runs at a quarter speed), numbered for ffmpeg.
	const double Now = FPlatformTime::Seconds();
	if (Now - ShowcaseLastShot >= 0.1 && ShowcaseFrame < 1500)
	{
		ShowcaseLastShot = Now;
		Screenshot(*FString::Printf(TEXT("show_%04d"), ShowcaseFrame++));
	}
}

void UWeirdPackageAutoTestSubsystem::TickRagdollVideo(float DeltaTime)
{
	// Rendering host only: the client's tumble out of the moving truck, as numbered frames (made into a video afterwards).
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	if (!FApp::CanEverRender() || !Client || !Client->GetMesh() || RagdollVideoFrame >= 200)
	{
		return;
	}
	APlayerController* HostController = GetWorld()->GetFirstPlayerController();
	if (!HostController)
	{
		return;
	}
	const bool bLimp = Client->IsRagdolling();
	if (!bRagdollVideoOn)
	{
		if (!bLimp || RagdollVideoFrame > 0)
		{
			return;
		}
		// Only the jump out of the moving truck (the box hit earlier in the warehouse is a ragdoll too).
		const ADeliveryTruck* Truck = FindTruck();
		if (!Truck || Truck->GetVelocity().Size2D() < 150.0f || FVector::Dist2D(Truck->GetActorLocation(), Client->GetActorLocation()) > 800.0f)
		{
			return;
		}
		// Start: a camera off to the side of the tumble, which stays put and turns to follow the body.
		bRagdollVideoOn = true;
		RagdollVideoAfter = 0.0f;
		const FVector Pelvis = Client->GetMesh()->GetBoneLocation(TEXT("pelvis"));
		FVector Along = Client->GetMesh()->GetPhysicsLinearVelocity(TEXT("pelvis"));
		Along.Z = 0.0f;
		const FVector Dir = Along.GetSafeNormal(UE_SMALL_NUMBER, Client->GetActorForwardVector());
		// On the side the body jumped out to, so the truck never stands between the camera and the body.
		FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
		if ((Side | (Pelvis - Truck->GetActorLocation())) < 0.0f)
		{
			Side = -Side;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		RagdollVideoCamera = GetWorld()->SpawnActor<ACameraActor>(
			Pelvis + Side * 650.0f + Dir * 350.0f + FVector(0.0f, 0.0f, 150.0f), FRotator::ZeroRotator, Params);
		if (RagdollVideoCamera.IsValid())
		{
			HostController->SetViewTarget(RagdollVideoCamera.Get());
		}
		Log(FString::Printf(TEXT("SRV ragdoll video start speed=%.0f"), Along.Size()));
	}
	if (!RagdollVideoCamera.IsValid())
	{
		bRagdollVideoOn = false;
		return;
	}
	const FVector Pelvis = Client->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	RagdollVideoCamera->SetActorRotation((Pelvis - RagdollVideoCamera->GetActorLocation()).Rotation());
	RagdollVideoTimer += DeltaTime;
	if (RagdollVideoTimer >= 0.05f)
	{
		RagdollVideoTimer = 0.0f;
		Screenshot(*FString::Printf(TEXT("rag_exit_%03d"), RagdollVideoFrame++));
	}
	// Keep filming a little after it got up.
	RagdollVideoAfter = bLimp ? 0.0f : RagdollVideoAfter + DeltaTime;
	if (RagdollVideoAfter > 1.5f || RagdollVideoFrame >= 200)
	{
		bRagdollVideoOn = false;
		RagdollVideoFrame = 200;
		HostController->SetViewTarget(HostController->GetPawn());
		RagdollVideoCamera->Destroy();
		Log(TEXT("SRV ragdoll video end"));
	}
}

void UWeirdPackageAutoTestSubsystem::LogFirstPersonArms(const TCHAR* Label) const
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	USkeletalMeshComponent* Arms = Me ? Me->FirstPersonArms.Get() : nullptr;
	if (!Arms)
	{
		Log(TEXT("FAIL fp_arms missing"));
		return;
	}
	const UCourierAnimInstance* Anim = Cast<UCourierAnimInstance>(Arms->GetAnimInstance());
	const FVector HandL = Arms->GetSocketLocation(TEXT("hand_L"));
	const FVector HandR = Arms->GetSocketLocation(TEXT("hand_R"));
	float Gap = -1.0f;
	FTransform GripA, GripB;
	const ADeliveryPackage* Box = Me->NetworkHeldComponent ? Cast<ADeliveryPackage>(Me->NetworkHeldComponent->GetOwner()) : nullptr;
	// The first-person arms grip near the box's top edge (expected gap: the palm and surface offsets, ~6-8 cm).
	if (Box && Me->GetFirstPersonGripWorldTransforms(GripA, GripB))
	{
		Gap = FMath::Max(FMath::Min(FVector::Dist(HandL, GripA.GetLocation()), FVector::Dist(HandL, GripB.GetLocation())),
			FMath::Min(FVector::Dist(HandR, GripA.GetLocation()), FVector::Dist(HandR, GripB.GetLocation())));
	}
	const USceneComponent* View = Arms->GetAttachParent();
	const FVector LocalL = View ? View->GetComponentTransform().InverseTransformPosition(HandL) : FVector::ZeroVector;
	const FVector LocalR = View ? View->GetComponentTransform().InverseTransformPosition(HandR) : FVector::ZeroVector;
	// The arm mesh is cut open at the shoulders: they must project outside the screen (1 = on screen, a failure).
	int32 ShoulderOnScreen = 0;
	FVector LocalShoulder = FVector::ZeroVector;
	if (const APlayerController* PC = Me->GetController<APlayerController>())
	{
		for (const TCHAR* Bone : { TEXT("upperarm_L"), TEXT("upperarm_R") })
		{
			const FVector Shoulder = Arms->GetSocketLocation(Bone);
			FVector2D Screen;
			int32 SizeX = 0, SizeY = 0;
			PC->GetViewportSize(SizeX, SizeY);
			if (PC->ProjectWorldLocationToScreen(Shoulder, Screen) && Screen.X >= 0 && Screen.Y >= 0 && Screen.X <= SizeX && Screen.Y <= SizeY)
			{
				ShoulderOnScreen = 1;
			}
			LocalShoulder = View ? View->GetComponentTransform().InverseTransformPosition(Shoulder) : FVector::ZeroVector;
		}
	}
	Log(FString::Printf(TEXT("RESULT fp_arms_%s visible=%d ticking=%d anim=%d ik=%.2f hand_to_grip=%.1f hand_L_cam=%s hand_R_cam=%s shoulder_R_cam=%s shoulder_on_screen=%d parent=%s"),
		Label, Arms->IsVisible() ? 1 : 0, Arms->IsComponentTickEnabled() ? 1 : 0, Anim ? 1 : 0, Anim ? Anim->HandIKWeight : -1.0f,
		Gap, *Vec(LocalL), *Vec(LocalR), *Vec(LocalShoulder), ShoulderOnScreen, View ? *View->GetName() : TEXT("none")));
}

void UWeirdPackageAutoTestSubsystem::LogFirstPersonHandsInBox(const TCHAR* Label) const
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	USkeletalMeshComponent* Arms = Me ? Me->FirstPersonArms.Get() : nullptr;
	const ADeliveryPackage* Box = Me && Me->NetworkHeldComponent ? Cast<ADeliveryPackage>(Me->NetworkHeldComponent->GetOwner()) : nullptr;
	if (!Arms || !Box || !Box->PackageMesh)
	{
		return;
	}
	FVector Min, Max;
	Box->PackageMesh->GetLocalBounds(Min, Max);
	const FTransform BoxWorld = Box->PackageMesh->GetComponentTransform();
	const FVector Scale = BoxWorld.GetScale3D().GetAbs();
	// Depth (cm) of a point inside the box: the smallest distance to a face, 0 when outside.
	auto Depth = [&](const FVector& World)
	{
		const FVector L = BoxWorld.InverseTransformPosition(World);
		const float DX = FMath::Min(L.X - Min.X, Max.X - L.X) * Scale.X;
		const float DY = FMath::Min(L.Y - Min.Y, Max.Y - L.Y) * Scale.Y;
		const float DZ = FMath::Min(L.Z - Min.Z, Max.Z - L.Z) * Scale.Z;
		return FMath::Max(0.0f, FMath::Min3(DX, DY, DZ));
	};
	// Distance (cm) of a point outside the box to its nearest face, 0 when inside: how far a hand floats off the box.
	auto Outside = [&](const FVector& World)
	{
		const FVector L = BoxWorld.InverseTransformPosition(World);
		const FVector Clamped(FMath::Clamp(L.X, Min.X, Max.X), FMath::Clamp(L.Y, Min.Y, Max.Y), FMath::Clamp(L.Z, Min.Z, Max.Z));
		return static_cast<float>(((L - Clamped) * Scale).Size());
	};
	FString Out;
	FString Gaps;
	for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
	{
		const FVector Elbow = Arms->GetSocketLocation(*FString::Printf(TEXT("forearm_%s"), Side));
		const FVector Wrist = Arms->GetSocketLocation(*FString::Printf(TEXT("hand_%s"), Side));
		const FVector Thumb = Arms->GetSocketLocation(*FString::Printf(TEXT("thumb_%s"), Side));
		const FVector Along = (Wrist - Elbow).GetSafeNormal();
		const float HandLength = 12.0f * Arms->GetComponentScale().X;
		float Worst = 0.0f;
		for (const FVector& P : { Wrist, Wrist + Along * HandLength * 0.5f, Wrist + Along * HandLength, Thumb })
		{
			Worst = FMath::Max(Worst, Depth(P));
		}
		Out += FString::Printf(TEXT(" %s=%.1f(wrist %.1f, mid %.1f, tip %.1f, thumb %.1f)"), Side, Worst, Depth(Wrist),
			Depth(Wrist + Along * HandLength * 0.5f), Depth(Wrist + Along * HandLength), Depth(Thumb));
		// Off the box: a hand resting on a side has its palm about half a hand's thickness (2-3 cm here) off the face.
		Gaps += FString::Printf(TEXT(" %s(wrist %.1f, palm %.1f, tip %.1f, thumb %.1f)"), Side, Outside(Wrist),
			Outside(Wrist + Along * HandLength * 0.5f), Outside(Wrist + Along * HandLength), Outside(Thumb));
	}
	Log(FString::Printf(TEXT("RESULT fp_hand_in_box_%s%s"), Label, *Out));
	Log(FString::Printf(TEXT("RESULT fp_hand_off_box_%s%s"), Label, *Gaps));

	// The arms on the way to the hands (large boxes are wider than the shoulders): how deep the upper arm and forearm
	// centre lines go into the box, and how close they come to it from outside (arm radius about 2-3 cm here).
	FString ArmOut;
	for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
	{
		const FVector Shoulder = Arms->GetSocketLocation(*FString::Printf(TEXT("upperarm_%s"), Side));
		const FVector Elbow = Arms->GetSocketLocation(*FString::Printf(TEXT("forearm_%s"), Side));
		const FVector Wrist = Arms->GetSocketLocation(*FString::Printf(TEXT("hand_%s"), Side));
		float UpperIn = 0.0f, ForeIn = 0.0f, UpperNear = 1000.0f, ForeNear = 1000.0f;
		for (int32 Sample = 0; Sample <= 20; ++Sample)
		{
			const float T = Sample / 20.0f;
			const FVector U = FMath::Lerp(Shoulder, Elbow, T);
			const FVector F = FMath::Lerp(Elbow, Wrist, FMath::Min(T, 0.85f));
			UpperIn = FMath::Max(UpperIn, Depth(U));
			ForeIn = FMath::Max(ForeIn, Depth(F));
			UpperNear = FMath::Min(UpperNear, Outside(U));
			ForeNear = FMath::Min(ForeNear, Outside(F));
		}
		ArmOut += FString::Printf(TEXT(" %s(upper_in %.1f near %.1f, fore_in %.1f near %.1f)"), Side, UpperIn, UpperNear, ForeIn, ForeNear);
	}
	Log(FString::Printf(TEXT("RESULT fp_arm_in_box_%s%s box_cm=%s grip_top=%s grip_near=%s"), Label, *ArmOut, *Vec((Max - Min) * Scale),
		*Vec(Me->FirstPersonGripTopInsetBySize), *Vec(Me->FirstPersonGripNearInsetBySize))
		+ FString::Printf(TEXT(" below_eye=%s"), *Vec(Me->FirstPersonGripBelowEyeBySize)));

	// Where the hands land on screen (0..1 across and down; outside that range = off screen): a hand half on the edge
	// looked cut off by the screen and the box (large box, 진우 2026-11-24).
	if (const APlayerController* PC = Me->GetController<APlayerController>())
	{
		int32 SizeX = 0, SizeY = 0;
		PC->GetViewportSize(SizeX, SizeY);
		FString Screen;
		for (const TCHAR* Side : { TEXT("L"), TEXT("R") })
		{
			const FVector Elbow = Arms->GetSocketLocation(*FString::Printf(TEXT("forearm_%s"), Side));
			const FVector Wrist = Arms->GetSocketLocation(*FString::Printf(TEXT("hand_%s"), Side));
			const FVector Along = (Wrist - Elbow).GetSafeNormal();
			const float HandLength = 12.0f * Arms->GetComponentScale().X;
			Screen += FString::Printf(TEXT(" %s"), Side);
			for (const FVector& P : { Wrist, Wrist + Along * HandLength })
			{
				FVector2D At;
				const bool bFront = PC->ProjectWorldLocationToScreen(P, At);
				Screen += FString::Printf(TEXT("(%.2f,%.2f)%s"), SizeX > 0 ? At.X / SizeX : -1.0f, SizeY > 0 ? At.Y / SizeY : -1.0f, bFront ? TEXT("") : TEXT("behind"));
			}
		}
		Log(FString::Printf(TEXT("RESULT fp_hand_screen_%s wrist,tip%s"), Label, *Screen));
	}
}

void UWeirdPackageAutoTestSubsystem::Screenshot(const TCHAR* Name) const
{
	// Only when this process renders (run_autotest.ps1 -RenderClient / -RenderServer).
	if (!FApp::CanEverRender())
	{
		return;
	}
	FString SizeArg;
	FParse::Value(FCommandLine::Get(), TEXT("WPCarrySize="), SizeArg);
	const FString Path = FString::Printf(TEXT("E:/unreal/.wp-claude/scratch/fpshots/%s_%s.png"), Name, SizeArg.IsEmpty() ? TEXT("L") : *SizeArg.Left(1));
	// -WPShotUI: keep the HUD (and on-screen debug text) in the shot, for UI work.
	FScreenshotRequest::RequestScreenshot(Path, FParse::Param(FCommandLine::Get(), TEXT("WPShotUI")), false);
	Log(FString::Printf(TEXT("SHOT %s"), *Path));
}

bool UWeirdPackageAutoTestSubsystem::PlaceShotCamera(AWeirdPackageCharacter* Client, float YawOffset)
{
	APlayerController* HostController = GetWorld()->GetFirstPlayerController();
	if (!HostController || !Client)
	{
		return false;
	}
	if (!ShotCamera.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ShotCamera = GetWorld()->SpawnActor<ACameraActor>(Client->GetActorLocation(), FRotator::ZeroRotator, Params);
	}
	if (!ShotCamera.IsValid())
	{
		return false;
	}
	// 300 cm away at YawOffset from the client's facing, 60 cm up, looking at its chest. The facing is the way it looks
	// (where it holds the box): the capsule's own yaw on the host did not follow the client's turns while it stood still,
	// so a shot meant to be from the front-left came out from behind.
	const float FacingYaw = Client->GetBaseAimRotation().Yaw;
	const FVector Target = Client->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	const FVector CameraLocation = Client->GetActorLocation() + FRotator(0.0f, FacingYaw + YawOffset, 0.0f).Vector() * 300.0f
		+ FVector(0.0f, 0.0f, 60.0f);
	if (FMath::Abs(FRotator::NormalizeAxis(FacingYaw - LastShotFacingYaw)) > 1.0f)
	{
		// Each new facing once: view yaw vs the capsule's and the mesh's own yaw (were these apart?).
		LastShotFacingYaw = FacingYaw;
		Log(FString::Printf(TEXT("SRV shot facing view_yaw=%.0f actor_yaw=%.0f mesh_yaw=%.0f box_yaw=%s"), FacingYaw, Client->GetActorRotation().Yaw,
			Client->GetMesh() ? Client->GetMesh()->GetComponentRotation().Yaw : 0.0f,
			Client->NetworkHeldComponent ? *FString::Printf(TEXT("%.0f"), (Client->NetworkHeldComponent->GetComponentLocation() - Client->GetActorLocation()).Rotation().Yaw) : TEXT("-")));
	}
	ShotCamera->SetActorLocationAndRotation(CameraLocation, (Target - CameraLocation).Rotation());
	if (HostController->GetViewTarget() != ShotCamera.Get())
	{
		HostController->SetViewTarget(ShotCamera.Get());
	}
	return true;
}

void UWeirdPackageAutoTestSubsystem::TickThirdPersonCarryShots(AWeirdPackageCharacter* Client, float DeltaTime)
{
	if (!bServer || !FApp::CanEverRender() || !Client || bTpWallShotTaken)
	{
		return;
	}
	if (TpShotsTaken == 0x7)
	{
		// Then the client walks the box into the truck (TickClientWarehouse step 4): side view once it has stopped there.
		if (!PlaceShotCamera(Client, 90.0f))
		{
			return;
		}
		// Once the box has been held against the truck for a second (not "standing still": before the fix the body
		// kept sliding along the truck, and the first still moment was after turning away from it).
		const bool bMovedOn = FVector::Dist2D(Client->GetActorLocation(), TpWallStart) > 50.0f;
		TpWallStillTime = (bMovedOn && Client->bHeldPackagePressing) ? TpWallStillTime + DeltaTime : 0.0f;
		if (TpWallStillTime > 1.0f)
		{
			bTpWallShotTaken = true;
			Screenshot(TEXT("tp_wall"));
		}
		return;
	}
	// 70 degrees off the front, to the carrier's right (UE yaw turns toward +Y, the right): nearly a side view of the round
	// body, which read as "from behind" but shows the arms and the hands on the box best. 35 was tried: the box in front
	// then hid the face and the hands (진우 kept 70, 2026-11-24). -WPTpYaw= tries another angle.
	static const float CarryShotYaw = []() { float Value = 70.0f; FParse::Value(FCommandLine::Get(), TEXT("WPTpYaw="), Value); return Value; }();
	if (!PlaceShotCamera(Client, CarryShotYaw))
	{
		return;
	}

	// The client looks level, then down 35, then up 25 while standing still (TickClientWarehouse step 3).
	const float Pitch = FRotator::NormalizeAxis(Client->GetBaseAimRotation().Pitch);
	const int32 Phase = FMath::Abs(Pitch + 35.0f) < 3.0f ? 0 : FMath::Abs(Pitch) < 3.0f ? 1 : FMath::Abs(Pitch - 25.0f) < 3.0f ? 2 : -1;
	// Still, and the box has reached the hands (right after the grab it is still being lifted off the floor).
	const bool bStill = Client->GetVelocity().Size2D() < 5.0f && Client->NetworkHeldComponent
		&& FVector::Dist(Client->NetworkHeldComponent->GetComponentLocation(), Client->HeldTargetLocation) < 8.0f;
	TpPhaseTime = (Phase == TpPhase && bStill) ? TpPhaseTime + DeltaTime : 0.0f;
	TpPhase = Phase;
	if (Phase >= 0 && TpPhaseTime > 0.7f && !(TpShotsTaken & (1 << Phase)))
	{
		TpShotsTaken |= 1 << Phase;
		static const TCHAR* Names[] = { TEXT("tp_carry_down35"), TEXT("tp_carry_level"), TEXT("tp_carry_up25") };
		Screenshot(Names[Phase]);
		TpWallStart = Client->GetActorLocation();
	}
}

void UWeirdPackageAutoTestSubsystem::EndThirdPersonCarryShots()
{
	if (ShotCamera.IsValid())
	{
		if (APlayerController* HostController = GetWorld()->GetFirstPlayerController())
		{
			HostController->SetViewTarget(HostController->GetPawn());
		}
		ShotCamera->Destroy();
		ShotCamera = nullptr;
	}
	if (bServer && FApp::CanEverRender())
	{
		Log(FString::Printf(TEXT("RESULT tp_carry_shots taken=%d/3 wall=%d"), FMath::CountBits(TpShotsTaken), bTpWallShotTaken ? 1 : 0));
	}
}

void UWeirdPackageAutoTestSubsystem::SetStep(int32 NewStep)
{
	Step = NewStep;
	StepTime = 0.0f;
	SampleTimer = 0.0f;
}

void UWeirdPackageAutoTestSubsystem::Log(const FString& Message) const
{
	UE_LOG(LogTemp, Display, TEXT("[WPAutoTest][%s][%s] st=%.2f %s"),
		bServer ? TEXT("SRV") : TEXT("CLI"),
		MapKind == EMapKind::Warehouse ? TEXT("WAREHOUSE") : MapKind == EMapKind::Menu ? TEXT("MENU") : TEXT("DELIVERY"),
		ServerTime(), *Message);
}

float UWeirdPackageAutoTestSubsystem::ServerTime() const
{
	const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : -1.0f;
}

AWeirdPackageCharacter* UWeirdPackageAutoTestSubsystem::GetLocalCharacter() const
{
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	return PlayerController ? Cast<AWeirdPackageCharacter>(PlayerController->GetPawn()) : nullptr;
}

AWeirdPackageCharacter* UWeirdPackageAutoTestSubsystem::GetRemoteCharacter() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (PlayerController && !PlayerController->IsLocalController())
		{
			return Cast<AWeirdPackageCharacter>(PlayerController->GetPawn());
		}
	}
	return nullptr;
}

ADeliveryTruck* UWeirdPackageAutoTestSubsystem::FindTruck() const
{
	for (TActorIterator<ADeliveryTruck> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ADeliveryPackage* UWeirdPackageAutoTestSubsystem::FindNearestFreePackage(const FVector& Location, float MaxDistance) const
{
	ADeliveryPackage* Best = nullptr;
	float BestDistance = MaxDistance;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		ADeliveryPackage* Package = *It;
		if (!IsValid(Package) || Package->IsStoredInCargo() || IsValid(Package->HoldingCharacter) || Package->bIsLost
			|| Package->bIsDelivered || Package->bIsDetonated)
		{
			continue;
		}
		const float Distance = FVector::Dist(Package->GetActorLocation(), Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Package;
		}
	}
	return Best;
}

void UWeirdPackageAutoTestSubsystem::LogSpawnOverlaps() const
{
	TArray<ADeliveryPackage*> Packages;
	for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
	{
		Packages.Add(*It);
	}
	int32 PackageOverlaps = 0;
	for (int32 A = 0; A < Packages.Num(); ++A)
	{
		const FBox BoxA = Packages[A]->PackageMesh->Bounds.GetBox().ExpandBy(-2.0f);
		Log(FString::Printf(TEXT("PACKAGE %s size=%s required=%d addr=%s loc=%s"), *Packages[A]->GetName(),
			SizeName(Packages[A]->PackageSize), Packages[A]->bRequiredForRound ? 1 : 0,
			*Packages[A]->DeliveryAddressId.ToString(), *Vec(Packages[A]->GetActorLocation())));
		for (int32 B = A + 1; B < Packages.Num(); ++B)
		{
			if (BoxA.Intersect(Packages[B]->PackageMesh->Bounds.GetBox().ExpandBy(-2.0f)))
			{
				++PackageOverlaps;
				Log(FString::Printf(TEXT("OVERLAP package %s <-> %s"), *Packages[A]->GetName(), *Packages[B]->GetName()));
			}
		}
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (Pawn && BoxA.Intersect(Pawn->GetComponentsBoundingBox()))
			{
				++PackageOverlaps;
				Log(FString::Printf(TEXT("OVERLAP package %s <-> pawn %s"), *Packages[A]->GetName(), *Pawn->GetName()));
			}
		}
	}
	Log(FString::Printf(TEXT("RESULT spawn_overlaps=%d packages=%d"), PackageOverlaps, Packages.Num()));
}

void UWeirdPackageAutoTestSubsystem::LogWorldFingerprint() const
{
	TArray<FString> Modules;
	for (TActorIterator<AVillaModule> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		const int32 Yaw = (FMath::RoundToInt(FRotator::ClampAxis(It->GetActorRotation().Yaw)) % 360);
		Modules.Add(FString::Printf(TEXT("%s@%d,%d,%d/%d"), *It->GetClass()->GetName(),
			FMath::RoundToInt(L.X), FMath::RoundToInt(L.Y), FMath::RoundToInt(L.Z), Yaw));
	}
	TArray<FString> Zones;
	for (TActorIterator<ADeliveryDropoffZone> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		Zones.Add(FString::Printf(TEXT("%s|%s@%d,%d,%d"), *It->DeliveryAddressId.ToString(), *It->PlateLabel.ToString(),
			FMath::RoundToInt(L.X), FMath::RoundToInt(L.Y), FMath::RoundToInt(L.Z)));
	}
	Modules.Sort();
	Zones.Sort();
	const FString ModuleText = FString::Join(Modules, TEXT(";"));
	const FString ZoneText = FString::Join(Zones, TEXT(";"));
	Log(FString::Printf(TEXT("FINGERPRINT modules=%d module_crc=%08x zones=%d zone_crc=%08x"),
		Modules.Num(), FCrc::StrCrc32(*ModuleText), Zones.Num(), FCrc::StrCrc32(*ZoneText)));
	for (const FString& Module : Modules)
	{
		Log(TEXT("MODULE ") + Module);
	}
	for (const FString& Zone : Zones)
	{
		Log(TEXT("ZONE ") + Zone);
	}
}

void UWeirdPackageAutoTestSubsystem::LogRoundState(const TCHAR* Label) const
{
	const AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
	if (!GameState)
	{
		Log(FString::Printf(TEXT("STATE %s no game state"), Label));
		return;
	}
	Log(FString::Printf(TEXT("STATE %s phase=%d rating=%.2f delta=%.2f delivered=%d/%d failed=%d succeeded=%d manifest=%d vote=%d/%d players=%d"),
		Label, static_cast<int32>(GameState->DeliveryPhase), GameState->TeamRating, GameState->RoundRatingDelta,
		GameState->DeliveredPackageCount, GameState->RequiredPackageCount, GameState->bDeliveryFailed ? 1 : 0,
		GameState->bDeliverySucceeded ? 1 : 0, GameState->DeliveryManifest.Num(),
		GameState->WarehouseReturnVoteState.VoteCount, GameState->WarehouseReturnVoteState.TotalPlayerCount,
		GameState->PlayerArray.Num()));
}

bool UWeirdPackageAutoTestSubsystem::PlacePackageOnFloor(ADeliveryPackage* Package, const FVector& Location) const
{
	if (!IsValid(Package) || !Package->PackageMesh)
	{
		return false;
	}
	const float HalfHeight = Package->PackageMesh->Bounds.BoxExtent.Z;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestFloor), false);
	Params.AddIgnoredActor(Package);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		Params.AddIgnoredActor(It->Get() ? It->Get()->GetPawn() : nullptr);
	}
	FVector Target = Location;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.0f, 0.0f, 150.0f), Location - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
	{
		Target.Z = Hit.ImpactPoint.Z + HalfHeight + 3.0f;
	}
	Package->SetActorLocationAndRotation(Target, FRotator(0.0f, Package->GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	Package->PackageMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Package->PackageMesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	Package->ForceNetUpdate();
	return true;
}

void UWeirdPackageAutoTestSubsystem::TeleportCharacter(AWeirdPackageCharacter* Character, const FVector& Location, const FRotator& Rotation) const
{
	if (!Character)
	{
		return;
	}
	Character->TeleportWithHeldPackage(FTransform(Rotation, Location));
	if (APlayerController* PlayerController = Cast<APlayerController>(Character->GetController()))
	{
		PlayerController->ClientSetLocation(Location, Rotation);
		PlayerController->ClientSetRotation(Rotation, true);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Warehouse, server: spawn check, hand the client a box, watch the carry, set up the truck test, then dispatch.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickServerWarehouse(float DeltaTime)
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	// Server view of the client's throw wind-up: how high the box rises before it leaves the hands.
	if (Client && Client->ThrowWindupTime >= 0.0f && Client->NetworkHeldComponent)
	{
		const float Z = Client->NetworkHeldComponent->GetComponentLocation().Z;
		if (!bSrvThrowTracking)
		{
			bSrvThrowTracking = true;
			SrvThrowStartZ = Z;
			SrvThrowPeakZ = Z;
		}
		SrvThrowPeakZ = FMath::Max(SrvThrowPeakZ, Z);
		if (Client->ThrowWindupTime > 0.17f && !bSrvThrowLogged)
		{
			bSrvThrowLogged = true;
			const FVector Goal = Client->HeldTargetLocation + Client->GetThrowWindupOffset();
			Log(FString::Printf(TEXT("SRV_THROW t=%.2f box=%s target=%s offset=%s goal=%s vel=%s sim=%d"), Client->ThrowWindupTime,
				*Vec(Client->NetworkHeldComponent->GetComponentLocation()), *Vec(Client->HeldTargetLocation), *Vec(Client->GetThrowWindupOffset()),
				*Vec(Goal), *Vec(Client->NetworkHeldComponent->GetPhysicsLinearVelocity()), Client->NetworkHeldComponent->IsSimulatingPhysics() ? 1 : 0));
		}
	}
	else if (bSrvThrowTracking)
	{
		bSrvThrowTracking = false;
		bSrvThrowLogged = false;
		Log(FString::Printf(TEXT("RESULT srv_throw_windup rise=%.0f"), SrvThrowPeakZ - SrvThrowStartZ));
	}
	if (GAutoTestWarehouseVisits >= 2)
	{
		if (Step == 0 && StepTime > 5.0f)
		{
			LogRoundState(TEXT("return"));
			if (const UWeirdPackageGameInstance* GameInstance = GetWorld()->GetGameInstance<UWeirdPackageGameInstance>())
			{
				Log(FString::Printf(TEXT("RESULT returned_round=%d"), GameInstance->GetDeliveryRoundNumber()));
			}
			SetStep(1);
		}
		else if (Step == 1 && StepTime > 8.0f)
		{
			Log(TEXT("DONE server exiting"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	switch (Step)
	{
	case 0: // Wait for the client.
		// Rendering host: the client standing empty-handed (idle pose), seen from in front.
		if (Client && bServer && FApp::CanEverRender() && !bIdleShotTaken && StepTime > 2.0f && PlaceShotCamera(Client, 20.0f) && StepTime > 3.5f)
		{
			bIdleShotTaken = true;
			Screenshot(TEXT("tp_idle"));
		}
		if (Client && StepTime > 4.0f)
		{
			LogSpawnOverlaps();
			LogRoundState(TEXT("warehouse_start"));
			SetStep(1);
		}
		else if (StepTime > 90.0f)
		{
			Log(TEXT("FAIL no client joined"));
			FPlatformMisc::RequestExit(false);
			bActive = false;
		}
		break;

	case 1: // Put the biggest free box in front of the client.
	{
		if (!Client)
		{
			break;
		}
		ADeliveryPackage* Best = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && (!Best || It->PackageSize > Best->PackageSize))
			{
				Best = *It;
			}
		}
		const FVector Forward = FRotator(0.0f, Client->GetControlRotation().Yaw, 0.0f).Vector();
		// The players start 68 cm apart: turning with a large box snagged on the host and it slipped out of the hands
		// (as in play, by design). Stand the host on open floor, away from the client's way to the truck.
		if (AWeirdPackageCharacter* Host = GetLocalCharacter())
		{
			TeleportCharacter(Host, FVector(-650.0f, -400.0f, Client->GetActorLocation().Z), Host->GetActorRotation());
		}
		// The carry test is about the heaviest case unless -WPCarrySize=S|M picks another size.
		EPackageSize CarrySize = EPackageSize::Large;
		FString SizeArg;
		if (FParse::Value(FCommandLine::Get(), TEXT("WPCarrySize="), SizeArg))
		{
			CarrySize = SizeArg.StartsWith(TEXT("S")) ? EPackageSize::Small : SizeArg.StartsWith(TEXT("M")) ? EPackageSize::Medium : EPackageSize::Large;
		}
		if (Best && Best->PackageSize != CarrySize)
		{
			Best->PackageSize = CarrySize;
			Best->PackageMesh->SetWorldScale3D(Best->GetFullSizeMeshScale());
			Best->ForceNetUpdate();
		}
		if (Best && PlacePackageOnFloor(Best, Client->GetActorLocation() + Forward * 140.0f))
		{
			TrackedPackage = Best;
			Log(FString::Printf(TEXT("PLACED carry box %s size=%s mass=%.1f at %s"), *Best->GetName(), SizeName(Best->PackageSize),
				Best->PackageMesh->GetMass(), *Vec(Best->GetActorLocation())));
		}
		SetStep(2);
		break;
	}

	case 2: // Watch whatever the client carries.
	{
		UPrimitiveComponent* Held = Client ? Client->NetworkHeldComponent.Get() : nullptr;
		if (Held)
		{
			bTrackedWasHeld = true;
			TrackedPackage = Cast<ADeliveryPackage>(Held->GetOwner());
			// "-WPFlickFrames": the client films its flick slowed down (see the client carry step).
			static const bool bFlickFrames = FParse::Param(FCommandLine::Get(), TEXT("WPFlickFrames"));
			if (bFlickFrames && !bFlickSlowed)
			{
				bFlickSlowed = true;
				GetWorld()->GetWorldSettings()->SetTimeDilation(0.25f);
				Log(TEXT("SRV flick video: game slowed to 0.25 while the client carries"));
			}
			TickThirdPersonCarryShots(Client, DeltaTime);
			// While the client flicks its view (over 300 deg/s): how far the real (server) box trails the hold point. Other
			// players see this copy, and the carrier's arms reach for it (진우's PIE shot of an arm stuck out sideways).
			const float ClientYaw = Client->GetBaseAimRotation().Yaw;
			if (SrvLastClientYaw < 999.0f && DeltaTime > 0.0f
				&& FMath::Abs(FRotator::NormalizeAxis(ClientYaw - SrvLastClientYaw)) / DeltaTime > 300.0f)
			{
				SrvFlickMaxGap = FMath::Max(SrvFlickMaxGap, static_cast<float>(FVector::Dist(Held->GetComponentLocation(), Client->HeldTargetLocation)));
				SrvFlickMaxAngle = FMath::Max(SrvFlickMaxAngle, FMath::RadiansToDegrees(static_cast<float>(Held->GetComponentQuat().AngularDistance(Client->HeldTargetRotation.Quaternion()))));
			}
			SrvLastClientYaw = ClientYaw;
			// Server's own view of how far the client's box comes into its body while pressing into something (the wall step).
			float SrvDepth;
			FVector SrvDirection;
			if (Client->bHeldPackagePressing && Client->GetHeldPackageBodyDepth(SrvDepth, SrvDirection) && SrvDepth > SrvWallMaxBodyDepth)
			{
				SrvWallMaxBodyDepth = SrvDepth;
				SrvWallMaxDepthInfo = FString::Printf(TEXT("t=%.2f speed=%.0f blocked=%d"), StepTime, Client->GetVelocity().Size2D(),
					Client->IsHeldPackageBlockingWalk(SrvDirection) ? 1 : 0);
			}
			if (SampleTimer >= 0.25f)
			{
				SampleTimer = 0.0f;
				const ADeliveryTruck* Truck = FindTruck();
				const UCourierAnimInstance* ClientAnim = Client->GetMesh() ? Cast<UCourierAnimInstance>(Client->GetMesh()->GetAnimInstance()) : nullptr;
				// How close the client's hands get to the box grips (hand IK) as the server sees it.
				float HandGap = -1.0f;
				if (const ADeliveryPackage* HeldPackage = Cast<ADeliveryPackage>(Held->GetOwner()))
				{
					FTransform GripA, GripB;
					if (Client->GetCarryGripWorldTransforms(GripA, GripB) && Client->GetMesh())
					{
						const FVector HandL = Client->GetMesh()->GetSocketLocation(TEXT("hand_L"));
						const FVector HandR = Client->GetMesh()->GetSocketLocation(TEXT("hand_R"));
						HandGap = FMath::Max(FMath::Min(FVector::Dist(HandL, GripA.GetLocation()), FVector::Dist(HandL, GripB.GetLocation())),
							FMath::Min(FVector::Dist(HandR, GripA.GetLocation()), FVector::Dist(HandR, GripB.GetLocation())));
						if (!bLoggedGrips && ClientAnim && ClientAnim->HandIKWeight > 0.99f && SampleTimer >= 0.0f && StepTime > 2.0f)
						{
							bLoggedGrips = true;
							FTransform MeshL, MeshR;
							Client->GetHeldPackageHandIKTargets(MeshL, MeshR);
							Log(FString::Printf(TEXT("GRIPS hand_L=%s hand_R=%s gripA=%s gripB=%s box=%s mesh=%s ik_targets_mesh=%s %s shoulder_L=%s"),
								*Vec(HandL), *Vec(HandR), *Vec(GripA.GetLocation()), *Vec(GripB.GetLocation()), *Vec(Held->GetComponentLocation()),
								*Vec(Client->GetMesh()->GetComponentLocation()), *Vec(MeshL.GetLocation()), *Vec(MeshR.GetLocation()),
								*Vec(Client->GetMesh()->GetSocketLocation(TEXT("upperarm_L")))));
						}
					}
				}
				Log(FString::Printf(TEXT("SRV_ANIM aim=%.2f dir=%.0f client_anim=%s ground_speed=%.0f carry=%.2f under=%.2f ik=%.2f fall=%.2f hand_gap=%.1f pitch=%.0f mesh=%s"),
					ClientAnim ? ClientAnim->AimPitchWeight : -1.0f, ClientAnim ? ClientAnim->MoveDirection : 0.0f, ClientAnim ? TEXT("courier") : TEXT("none"), ClientAnim ? ClientAnim->GroundSpeed : -1.0f,
					ClientAnim ? ClientAnim->CarryWeight : -1.0f, ClientAnim ? ClientAnim->CarryUnderWeight : -1.0f,
					ClientAnim ? ClientAnim->HandIKWeight : -1.0f,
					ClientAnim ? ClientAnim->FallWeight : -1.0f, HandGap, Client->GetBaseAimRotation().Pitch,
					Client->GetMesh() && Client->GetMesh()->GetSkeletalMeshAsset() ? *Client->GetMesh()->GetSkeletalMeshAsset()->GetName() : TEXT("-")));
				Log(FString::Printf(TEXT("SRV_HOLD box=%s target_err=%.1f vel=%.0f sim=%d grav=%d truck=%s truck_v=%.1f"), *Vec(Held->GetComponentLocation()),
					FVector::Dist(Held->GetComponentLocation(), Client->HeldTargetLocation), Held->GetPhysicsLinearVelocity().Size(),
					Held->IsSimulatingPhysics() ? 1 : 0, Held->IsGravityEnabled() ? 1 : 0,
					Truck ? *Vec(Truck->GetActorLocation()) : TEXT("-"), Truck ? Truck->GetVelocity().Size() : -1.0f));
			}
		}
		else if (bTrackedWasHeld)
		{
			Log(TEXT("SRV client released the box"));
			if (bFlickSlowed)
			{
				GetWorld()->GetWorldSettings()->SetTimeDilation(1.0f);
			}
			Log(FString::Printf(TEXT("RESULT srv_wall_body_depth max=%.1f at_max(%s)"), SrvWallMaxBodyDepth, *SrvWallMaxDepthInfo));
			Log(FString::Printf(TEXT("RESULT srv_carry_flick max_gap=%.1f max_turn_behind=%.0f (server box vs carry pose while the client turns fast)"), SrvFlickMaxGap, SrvFlickMaxAngle));
			EndThirdPersonCarryShots();
			SetStep(3);
		}
		else if (StepTime > 60.0f)
		{
			Log(TEXT("FAIL client never picked up a box"));
			SetStep(4);
		}
		break;
	}

	case 3: // Let the thrown box land.
		if (StepTime > 4.0f)
		{
			if (const UCourierAnimInstance* ClientAnim = Client && Client->GetMesh() ? Cast<UCourierAnimInstance>(Client->GetMesh()->GetAnimInstance()) : nullptr)
			{
				Log(FString::Printf(TEXT("RESULT srv_anim_after_throw last_action=%d carry=%.2f"), static_cast<int32>(ClientAnim->LastAction), ClientAnim->CarryWeight));
			}
			if (TrackedPackage.IsValid())
			{
				Log(FString::Printf(TEXT("SRV_THROWN_REST box=%s at %s"), *TrackedPackage->GetName(), *Vec(TrackedPackage->GetActorLocation())));
			}
			SetStep(4);
		}
		break;

	case 4: // Put the client in the cargo bay with one box.
	{
		ADeliveryTruck* Truck = FindTruck();
		if (!Truck || !Client || Truck->GetCargoSlotCount() <= 0)
		{
			Log(TEXT("FAIL no truck for the cargo test"));
			SetStep(6);
			break;
		}
		FVector SlotCentre = FVector::ZeroVector;
		float MinSlotZ = TNumericLimits<float>::Max();
		for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount(); ++Slot)
		{
			const FVector SlotLocation = Truck->GetCargoSlotTransform(Slot).GetLocation();
			SlotCentre += SlotLocation;
			MinSlotZ = FMath::Min(MinSlotZ, SlotLocation.Z);
		}
		SlotCentre /= Truck->GetCargoSlotCount();
		const float DeckZ = MinSlotZ - 30.0f;
		const FVector Forward = Truck->GetActorForwardVector().GetSafeNormal2D();
		const float HalfHeight = Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector PawnLocation = FVector(SlotCentre.X, SlotCentre.Y, DeckZ + HalfHeight + 5.0f) - Forward * 70.0f;
		TeleportCharacter(Client, PawnLocation, Forward.Rotation());

		ADeliveryPackage* Box = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && *It != TrackedPackage.Get() && !IsValid(It->HoldingCharacter)
				&& (!Box || It->PackageSize < Box->PackageSize))
			{
				Box = *It;
			}
		}
		if (Box)
		{
			PlacePackageOnFloor(Box, FVector(SlotCentre.X, SlotCentre.Y, DeckZ + 40.0f) + Forward * 40.0f);
			TruckTestPackage = Box;
			Log(FString::Printf(TEXT("PLACED cargo box %s at %s pawn=%s deck=%.1f"), *Box->GetName(), *Vec(Box->GetActorLocation()), *Vec(PawnLocation), DeckZ));
		}
		SetStep(5);
		break;
	}

	case 5: // Watch the client store, take back and store again.
	{
		// Meanwhile the idle host jumps once: jump / air / landing animation on the authority side.
		if (AWeirdPackageCharacter* Host = GetLocalCharacter())
		{
			const UCourierAnimInstance* HostAnim = Host->GetMesh() ? Cast<UCourierAnimInstance>(Host->GetMesh()->GetAnimInstance()) : nullptr;
			if (StepTime > 1.0f && !bHostJumped)
			{
				bHostJumped = true;
				HostJumpStartZ = Host->GetActorLocation().Z;
				Host->Jump();
			}
			else if (bHostJumped && StepTime > 1.3f && Host->bPressedJump)
			{
				Host->StopJumping();
			}
			if (bHostJumped && HostAnim)
			{
				HostJumpPeakZ = FMath::Max(HostJumpPeakZ, Host->GetActorLocation().Z - HostJumpStartZ);
				HostJumpMaxAir = FMath::Max(HostJumpMaxAir, HostAnim->AirWeight);
				HostJumpMaxLand = FMath::Max(HostJumpMaxLand, HostAnim->LandWeight);
				if (!bLoggedHostJump && StepTime > 3.5f)
				{
					bLoggedHostJump = true;
					Log(FString::Printf(TEXT("RESULT host_jump height=%.0f jumps=%d lands=%d max_air=%.2f max_land=%.2f"),
						HostJumpPeakZ, HostAnim->JumpCount, HostAnim->LandCount, HostJumpMaxAir, HostJumpMaxLand));
				}
			}
		}
		ADeliveryPackage* Box = TruckTestPackage.Get();
		if (Box)
		{
			const bool bStored = Box->IsStoredInCargo();
			const bool bHeld = IsValid(Box->HoldingCharacter);
			if (bStored && !bTruckTestWasStored)
			{
				++TruckTestStoreCount;
				Log(FString::Printf(TEXT("SRV cargo box stored (%d)"), TruckTestStoreCount));
			}
			if (bHeld && !bTruckTestWasHeld)
			{
				++TruckTestHoldCount;
				Log(FString::Printf(TEXT("SRV cargo box held (%d)"), TruckTestHoldCount));
			}
			bTruckTestWasStored = bStored;
			bTruckTestWasHeld = bHeld;
		}
		if (TruckTestStoreCount >= 2 && StepTime > 3.0f)
		{
			Log(FString::Printf(TEXT("RESULT cargo store=%d hold=%d"), TruckTestStoreCount, TruckTestHoldCount));
			SetStep(6);
		}
		else if (StepTime > 45.0f)
		{
			Log(FString::Printf(TEXT("FAIL cargo test timed out store=%d hold=%d"), TruckTestStoreCount, TruckTestHoldCount));
			SetStep(6);
		}
		break;
	}

	case 6: // Contest: the host and the client grab the same box in the same server frame, twice.
	{
		if (StepTime < 4.0f)
		{
			break; // let the client finish its cargo step first
		}
		AWeirdPackageCharacter* Host = GetLocalCharacter();
		if (!Host || !Client)
		{
			Log(TEXT("FAIL contest test has no host or client"));
			SetStep(8);
			break;
		}
		ADeliveryPackage* Box = nullptr;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			if (!It->IsStoredInCargo() && !IsValid(It->HoldingCharacter) && (!Box || It->PackageSize < Box->PackageSize))
			{
				Box = *It;
			}
		}
		if (!Box)
		{
			Log(TEXT("FAIL contest test has no free box"));
			SetStep(8);
			break;
		}
		ContestPackage = Box;
		const float FloorZ = Client->GetActorLocation().Z;
		TeleportCharacter(Client, FVector(ContestSpot.X, ContestSpot.Y, FloorZ), FRotator::ZeroRotator);
		// Cosmetic action replication check (after the teleport, as in play): the client logs what its anim instance got.
		Client->PlayCourierAction(ECourierAction::Stumble);
		TeleportCharacter(Host, FVector(ContestSpot.X + 160.0f, ContestSpot.Y, FloorZ), FRotator(0.0f, 180.0f, 0.0f));
		PlacePackageOnFloor(Box, FVector(ContestSpot.X + 80.0f, ContestSpot.Y, FloorZ));
		Log(FString::Printf(TEXT("CONTEST setup box=%s"), *Box->GetName()));
		SetStep(7);
		break;
	}

	case 7:
	{
		AWeirdPackageCharacter* Host = GetLocalCharacter();
		ADeliveryPackage* Box = ContestPackage.Get();
		// The stumble sent in step 6 ragdolls the client body here too; it must come back attached to the capsule.
		if (Client && Client->GetMesh())
		{
			const UCourierAnimInstance* ClientAnim = Cast<UCourierAnimInstance>(Client->GetMesh()->GetAnimInstance());
			const bool bEarly = !bLoggedRagdollEarly && StepTime > 0.4f;
			const bool bLate = !bLoggedRagdollLate && StepTime > 2.6f;
			if (bEarly || bLate)
			{
				(bEarly ? bLoggedRagdollEarly : bLoggedRagdollLate) = true;
				Log(FString::Printf(TEXT("RESULT srv_ragdoll_%s ragdolling=%d simulating=%d attached=%d mesh_rel=%s recover=%.2f pelvis_to_capsule=%.0f phys=%s"),
					bEarly ? TEXT("early") : TEXT("late"), Client->IsRagdolling() ? 1 : 0, Client->GetMesh()->IsSimulatingPhysics() ? 1 : 0,
					Client->GetMesh()->GetAttachParent() == Client->GetCapsuleComponent() ? 1 : 0, *Vec(Client->GetMesh()->GetRelativeLocation()),
					ClientAnim ? ClientAnim->RecoverWeight : -1.0f,
					FVector::Dist2D(Client->GetMesh()->GetSocketLocation(TEXT("pelvis")), Client->GetActorLocation()),
					Client->GetMesh()->GetPhysicsAsset() ? *Client->GetMesh()->GetPhysicsAsset()->GetName() : TEXT("none")));
			}
		}
		auto Report = [&](int32 Round)
		{
			const bool bHostHolds = Host && Host->NetworkHeldComponent && Host->NetworkHeldComponent->GetOwner() == Box;
			const bool bClientHolds = Client && Client->NetworkHeldComponent && Client->NetworkHeldComponent->GetOwner() == Box;
			// The one who asked first in that frame must get it (round 1 the host, round 2 the client). "Exactly one" alone
			// passed for days while the client, out of reach, could never win.
			const bool bFirstWins = Round == 1 ? (bHostHolds && !bClientHolds) : (bClientHolds && !bHostHolds);
			Log(FString::Printf(TEXT("RESULT contest_round=%d host_holds=%d client_holds=%d holder=%s exactly_one=%d first_asker_wins=%d"), Round,
				bHostHolds ? 1 : 0, bClientHolds ? 1 : 0, Box && Box->HoldingCharacter ? *Box->HoldingCharacter->GetName() : TEXT("-"),
				(bHostHolds != bClientHolds) ? 1 : 0, bFirstWins ? 1 : 0));
			if (!bFirstWins)
			{
				Log(FString::Printf(TEXT("FAIL contest round %d: the first to ask did not get the box"), Round));
			}
		};
		// Right before each round: everything the server checks before it lets a player grab (since about 11-19 the
		// client never won round 2, where it asks first).
		auto LogGrabChecks = [&](int32 Round)
		{
			for (AWeirdPackageCharacter* Who : { Client, Host })
			{
				if (!Who || !Box)
				{
					continue;
				}
				Log(FString::Printf(TEXT("CONTEST_CHECK round=%d who=%s holds=%d can_grab=%d dist=%.0f max=%.0f box_sim=%d box_holder=%s ragdoll=%d pawn=%s box=%s"),
					Round, Who == Client ? TEXT("client") : TEXT("host"), Who->HasHeldPackage() ? 1 : 0, Who->CanServerGrabPackage(Box) ? 1 : 0,
					FVector::Dist(Who->GetActorLocation(), Box->GetActorLocation()), Who->PackageFocusDistance + 75.0f,
					Box->PackageMesh && Box->PackageMesh->IsSimulatingPhysics() ? 1 : 0, *GetNameSafe(Box->HoldingCharacter),
					Who->IsRagdolling() ? 1 : 0, *Vec(Who->GetActorLocation()), *Vec(Box->GetActorLocation())));
			}
		};
		auto ReleaseAll = [&]()
		{
			if (Host && Host->HasHeldPackage()) { Host->ReleaseHeldPackage(); }
			if (Client && Box && Client->NetworkHeldComponent && Client->NetworkHeldComponent->GetOwner() == Box) { Client->ForceReleasePackage(Box); }
		};
		// The stumble check above throws the client's body down, and since the livelier ragdoll (11-21/22) it rolls about
		// 1.8 m away and gets up there, out of grab reach (225 cm): from then on the client never won round 2. Once it
		// is up, put it back on its spot, then start the rounds (all 2 s later than before; the client side matches).
		if (!bContestRespot && StepTime > 3.0f && Client && !Client->IsRagdolling())
		{
			bContestRespot = true;
			Log(FString::Printf(TEXT("CONTEST client back to its spot from %s (%.0f cm off)"), *Vec(Client->GetActorLocation()),
				FVector::Dist2D(Client->GetActorLocation(), FVector(ContestSpot.X, ContestSpot.Y, 0.0f))));
			TeleportCharacter(Client, FVector(ContestSpot.X, ContestSpot.Y, Client->GetActorLocation().Z), FRotator::ZeroRotator);
		}
		// Both requests are handled in the same server frame, which is what "at the same time" means to the server:
		// round 1 host first, round 2 client first. The client process only watches what replicates to it.
		if (!bContestHostGrab1 && bContestRespot && StepTime > 4.0f && Host && Box && Client)
		{
			bContestHostGrab1 = true;
			Log(TEXT("CONTEST round 1: host then client, same frame"));
			LogGrabChecks(1);
			Host->ServerRequestGrabPackage_Implementation(Box);
			Client->ServerRequestGrabPackage_Implementation(Box);
		}
		if (!bContestReport1 && StepTime > 5.0f)
		{
			bContestReport1 = true;
			Report(1);
		}
		if (!bContestReset && StepTime > 6.0f)
		{
			bContestReset = true;
			ReleaseAll();
			if (Box && Client)
			{
				PlacePackageOnFloor(Box, FVector(ContestSpot.X + 80.0f, ContestSpot.Y, Client->GetActorLocation().Z));
			}
		}
		if (!bContestHostGrab2 && StepTime > 8.0f && Host && Box && Client)
		{
			bContestHostGrab2 = true;
			Log(TEXT("CONTEST round 2: client then host, same frame"));
			LogGrabChecks(2);
			Client->ServerRequestGrabPackage_Implementation(Box);
			Log(FString::Printf(TEXT("CONTEST round 2 client got it right after its own request=%d"), Client->HasHeldPackage() ? 1 : 0));
			Host->ServerRequestGrabPackage_Implementation(Box);
		}
		if (!bContestReport2 && StepTime > 9.0f)
		{
			bContestReport2 = true;
			Report(2);
		}
		// Trolling: the host throws the box at the client standing 160 cm away; it should knock the client over.
		if (!bThrowHitGrab && StepTime > 10.0f && Host && Box && Client)
		{
			bThrowHitGrab = true;
			ReleaseAll();
			Host->ServerRequestGrabPackage_Implementation(Box);
			ThrowHitHealthBefore = Client->HealthComponent ? Client->HealthComponent->CurrentHealth : 0.0f;
		}
		if (!bThrowHitThrow && StepTime > 10.8f && Host && Client)
		{
			bThrowHitThrow = true;
			const FVector ToClient = (Client->GetActorLocation() - Host->GetActorLocation()).GetSafeNormal2D();
			Log(FString::Printf(TEXT("THROWHIT host holds=%d"), Host->HasHeldPackage() ? 1 : 0));
			ThrowHitDir = ToClient;
			// Standing on something (a prop placed on the spot later) sends the box over the other's head: say so.
			if (FMath::Abs(Host->GetActorLocation().Z - Client->GetActorLocation().Z) > 20.0f)
			{
				Log(FString::Printf(TEXT("FAIL THROWHIT spot is not level: host z=%.0f client z=%.0f (something stands on ContestSpot)"),
					Host->GetActorLocation().Z, Client->GetActorLocation().Z));
			}
			Host->ThrowHeldPackage((ToClient + FVector(0.0f, 0.0f, 0.1f)).GetSafeNormal());
		}
		if (bThrowHitThrow && Client && Client->IsRagdolling())
		{
			if (!bThrowHitRagdollSeen)
			{
				ThrowHitStart = Client->GetActorLocation();
			}
			bThrowHitRagdollSeen = true;
			// The server's own copy of the limp body vs. the capsule the owner moves: they should end up together.
			ThrowHitLastGap = FVector::Dist2D(Client->GetMesh()->GetBoneLocation(TEXT("pelvis")), Client->GetActorLocation());
			// How the limp body moves on this (non-owner) screen: back-and-forth reversals and spin.
			const FVector PelvisVel = Client->GetMesh()->GetPhysicsLinearVelocity(TEXT("pelvis")) * FVector(1, 1, 0);
			if (PelvisVel.Size() > 40.0f && LastPelvisVel.Size() > 40.0f && FVector::DotProduct(PelvisVel, LastPelvisVel) < 0.0f)
			{
				++RagdollReversals;
			}
			if (PelvisVel.Size() > 40.0f)
			{
				LastPelvisVel = PelvisVel;
			}
			RagdollMaxSpin = FMath::Max(RagdollMaxSpin, FMath::RadiansToDegrees(Client->GetMesh()->GetPhysicsAngularVelocityInRadians(TEXT("pelvis")).Size()));
			ThrowHitRolled = FVector::Dist2D(Client->GetActorLocation(), ThrowHitStart);
		}
		if (!bThrowHitReport && StepTime > 13.0f)
		{
			bThrowHitReport = true;
			Log(FString::Printf(TEXT("RESULT throw_hit_motion reversals=%d max_spin_deg_s=%.0f"), RagdollReversals, RagdollMaxSpin));
			// along_throw: how much of the travel went the way the box was thrown (1 = straight that way).
			const FVector Travel = Client ? (Client->GetActorLocation() - ThrowHitStart) * FVector(1, 1, 0) : FVector::ZeroVector;
			Log(FString::Printf(TEXT("RESULT throw_hit client_ragdolled=%d damage=%.0f capsule_followed=%.0f along_throw=%.2f body_to_capsule_at_end=%.0f"),
				bThrowHitRagdollSeen ? 1 : 0,
				ThrowHitHealthBefore - (Client && Client->HealthComponent ? Client->HealthComponent->CurrentHealth : 0.0f),
				ThrowHitRolled, Travel.IsNearlyZero() ? 0.0f : FVector::DotProduct(Travel.GetSafeNormal(), ThrowHitDir), ThrowHitLastGap));
			if (!bThrowHitRagdollSeen)
			{
				Log(TEXT("FAIL the thrown box did not knock the client over"));
			}
		}
		// The other way round: the client's own process throws (its real server request) and the host should go down.
		if (!bThrowBackSetup && StepTime > 16.0f && Host && Client && Box)
		{
			bThrowBackSetup = true;
			ReleaseAll();
			const float FloorZ = Host->GetActorLocation().Z;
			TeleportCharacter(Client, FVector(ContestSpot.X, ContestSpot.Y, FloorZ), FRotator::ZeroRotator);
			TeleportCharacter(Host, FVector(ContestSpot.X + 160.0f, ContestSpot.Y, FloorZ), FRotator(0.0f, 180.0f, 0.0f));
			PlacePackageOnFloor(Box, FVector(ContestSpot.X + 80.0f, ContestSpot.Y, FloorZ));
			ThrowBackHealthBefore = Host->HealthComponent ? Host->HealthComponent->CurrentHealth : 0.0f;
		}
		if (!bThrowBackGrab && StepTime > 17.0f && Client && Box)
		{
			bThrowBackGrab = true;
			Client->ServerRequestGrabPackage_Implementation(Box);
			Log(FString::Printf(TEXT("THROWBACK client holds=%d"), Client->HasHeldPackage() ? 1 : 0));
		}
		bThrowBackRagdollSeen |= bThrowBackGrab && Host && Host->IsRagdolling();
		if (!bThrowBackReport && StepTime > 20.5f)
		{
			bThrowBackReport = true;
			Log(FString::Printf(TEXT("RESULT throw_back host_ragdolled=%d damage=%.0f"), bThrowBackRagdollSeen ? 1 : 0,
				ThrowBackHealthBefore - (Host && Host->HealthComponent ? Host->HealthComponent->CurrentHealth : 0.0f)));
			if (!bThrowBackRagdollSeen)
			{
				Log(TEXT("FAIL the box the client threw did not knock the host over"));
			}
		}
		if (StepTime > 23.5f)
		{
			ReleaseAll();
			SetStep(8);
		}
		break;
	}

	case 8: // Driving test: put the client at the driver's door.
	{
		ADeliveryTruck* Truck = FindTruck();
		if (!Truck || !Client)
		{
			SetStep(10);
			break;
		}
		const FVector Entry = Truck->EntryPoint ? Truck->EntryPoint->GetComponentLocation() : Truck->GetActorLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestEntryFloor), false, Client);
		Params.AddIgnoredActor(Truck);
		float FloorZ = Client->GetActorLocation().Z;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Entry + FVector(0.0f, 0.0f, 200.0f), Entry - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
		{
			FloorZ = Hit.ImpactPoint.Z + Client->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0f;
		}
		TeleportCharacter(Client, FVector(Entry.X, Entry.Y, FloorZ), Client->GetActorRotation());
		Log(FString::Printf(TEXT("DRIVE setup client at entry %s parked_damping=%d"), *Vec(FVector(Entry.X, Entry.Y, FloorZ)), Truck->bParkedDampingApplied ? 1 : 0));
		bClientWasDriver = false;
		SetStep(9);
		break;
	}

	case 9: // Watch the drive: speed with and without throttle, then parking after the client leaves.
	{
		ADeliveryTruck* Truck = FindTruck();
		const bool bDriven = Truck && Truck->GetController() != nullptr;
		if (bDriven && !bClientWasDriver)
		{
			bClientWasDriver = true;
			Log(TEXT("DRIVE client is driving"));
		}
		if (bClientWasDriver && !bDriven && DriveExitTime < 0.0f)
		{
			DriveExitTime = StepTime;
			Log(TEXT("DRIVE client left the truck"));
		}
		if (Truck && SampleTimer >= 0.5f)
		{
			SampleTimer = 0.0f;
			UPrimitiveComponent* Body = Truck->GetMesh();
			Log(FString::Printf(TEXT("SRV_DRIVE driven=%d fwd=%.0f speed=%.0f parked_damping=%d lin_damp=%.1f at=%s"), bDriven ? 1 : 0,
				Truck->GetVehicleMovementComponent()->GetForwardSpeed(), Truck->GetVelocity().Size(), Truck->bParkedDampingApplied ? 1 : 0,
				Body ? Body->GetLinearDamping() : -1.0f, *Vec(Truck->GetActorLocation())));
		}
		if ((DriveExitTime >= 0.0f && StepTime > DriveExitTime + 8.0f) || StepTime > 45.0f)
		{
			Log(FString::Printf(TEXT("RESULT drive driver_seen=%d exited=%d parked_damping=%d final_speed=%.1f"), bClientWasDriver ? 1 : 0,
				DriveExitTime >= 0.0f ? 1 : 0, Truck && Truck->bParkedDampingApplied ? 1 : 0, Truck ? Truck->GetVelocity().Size() : -1.0f));
			SetStep(10);
		}
		break;
	}

	case 10: // Load every remaining box and dispatch.
		if (StepTime > 2.0f)
		{
			ADeliveryTruck* Truck = FindTruck();
			int32 Loaded = 0;
			int32 NoRoom = 0;
			if (Truck)
			{
				for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
				{
					ADeliveryPackage* Package = *It;
					if (Package->IsStoredInCargo() || !Package->bRequiredForRound)
					{
						continue;
					}
					if (IsValid(Package->HoldingCharacter))
					{
						Package->HoldingCharacter->ForceReleasePackage(Package);
					}
					bool bStored = false;
					for (int32 Slot = 0; Slot < Truck->GetCargoSlotCount() && !bStored; ++Slot)
					{
						bStored = Truck->IsCargoSlotFree(Slot) && Truck->StorePackageInCargoSlot(Package, Slot, false);
					}
					bStored ? ++Loaded : ++NoRoom;
				}
			}
			LogRoundState(TEXT("before_dispatch"));
			AWeirdPackageGameMode* GameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
			const bool bDispatched = GameMode && Truck && GameMode->BeginDispatchFromTruck(Truck);
			Log(FString::Printf(TEXT("RESULT dispatch=%d loaded_now=%d no_room=%d required_loaded=%d"),
				bDispatched ? 1 : 0, Loaded, NoRoom, Truck && Truck->AreRequiredPackagesLoaded() ? 1 : 0));
			SetStep(11);
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Warehouse, client: pick up the box, hold still, walk it into a wall, throw it, then store one in the truck.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickClientWarehouse(float DeltaTime)
{
	if (GAutoTestWarehouseVisits >= 2)
	{
		if (Step == 0 && StepTime > 5.0f)
		{
			LogRoundState(TEXT("return"));
			Log(TEXT("DONE client exiting"));
			bActive = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	if (Step >= 31 && Step <= 35)
	{
		// While driving the pawn is the truck, not the character.
		TickClientDriving(DeltaTime);
		return;
	}

	AWeirdPackageCharacter* Me = GetLocalCharacter();
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!Me || !PlayerController)
	{
		return;
	}
	UPrimitiveComponent* Held = Me->NetworkHeldComponent.Get();

	// The owner's own limp body (no sync pull here): back-and-forth and spin, logged when it gets up.
	if (Me->IsRagdolling())
	{
		const FVector Vel = Me->GetMesh()->GetPhysicsLinearVelocity(TEXT("pelvis")) * FVector(1, 1, 0);
		if (Vel.Size() > 40.0f && CliLastPelvisVel.Size() > 40.0f && FVector::DotProduct(Vel, CliLastPelvisVel) < 0.0f)
		{
			++CliReversals;
		}
		if (Vel.Size() > 40.0f)
		{
			CliLastPelvisVel = Vel;
		}
		CliMaxSpin = FMath::Max(CliMaxSpin, FMath::RadiansToDegrees(Me->GetMesh()->GetPhysicsAngularVelocityInRadians(TEXT("pelvis")).Size()));
		bCliWasRagdolling = true;
	}
	else if (bCliWasRagdolling)
	{
		bCliWasRagdolling = false;
		Log(FString::Printf(TEXT("RESULT cli_own_ragdoll_motion reversals=%d max_spin_deg_s=%.0f"), CliReversals, CliMaxSpin));
		CliReversals = 0;
		CliMaxSpin = 0.0f;
		CliLastPelvisVel = FVector::ZeroVector;
	}

	auto HoldPoint = [Me, PlayerController]()
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		float HoldDistance, DownOffset;
		Me->GetEffectiveCarryOffsets(HoldDistance, DownOffset);
		return Me->KeepHoldPointClearOfBody(ViewLocation + Me->GetCarryAimRotation(ViewRotation).Vector() * HoldDistance - FVector::UpVector * DownOffset);
	};

	switch (Step)
	{
	case 0:
		if (StepTime > 3.0f)
		{
			Log(FString::Printf(TEXT("CLI ready pawn=%s"), *Vec(Me->GetActorLocation())));
			LogRoundState(TEXT("warehouse_start"));
			SetStep(1);
		}
		break;

	case 1: // Grab the box the server put in front of us.
	{
		ADeliveryPackage* Package = FindNearestFreePackage(Me->GetActorLocation(), 200.0f);
		if (Package && StepTime > 2.0f)
		{
			ClientPackage = Package;
			Log(FString::Printf(TEXT("CLI grab %s size=%s dist=%.0f"), *Package->GetName(), SizeName(Package->PackageSize),
				FVector::Dist(Package->GetActorLocation(), Me->GetActorLocation())));
			Me->ServerRequestGrabPackage(Package);
			SetStep(2);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI no box within reach"));
			SetStep(10);
		}
		break;
	}

	case 2: // Wait for the replicated hold.
		if (Held)
		{
			Log(FString::Printf(TEXT("CLI holding after %.2fs"), StepTime));
			StillSamples.Reset();
			SagSamples.Reset();
			SetStep(3);
		}
		else if (StepTime > 5.0f)
		{
			Log(TEXT("FAIL CLI grab never replicated"));
			SetStep(10);
		}
		break;

	case 3: // Stand still: the box should rest at the hold point without sag or shake.
		if (!Held)
		{
			Log(TEXT("FAIL CLI dropped the box while standing still"));
			SetStep(10);
			break;
		}
		if (StepTime > 3.0f && StepTime - DeltaTime <= 3.0f)
		{
			Screenshot(TEXT("fp_carry_level"));
			LogFirstPersonHandsInBox(TEXT("level"));
		}
		if (StepTime > 5.0f && StepTime - DeltaTime <= 5.0f)
		{
			Screenshot(TEXT("fp_carry_down35"));
			LogFirstPersonHandsInBox(TEXT("down35"));
			LogFirstPersonArms(TEXT("carry_down35"));
		}
		if (StepTime > 6.5f && StepTime - DeltaTime <= 6.5f)
		{
			Screenshot(TEXT("fp_carry_up25"));
			LogFirstPersonHandsInBox(TEXT("up25"));
		}
		if (StepTime > 1.0f && StepTime <= 4.0f)
		{
			StillSamples.Add(Held->GetComponentLocation());
			SagSamples.Add(HoldPoint().Z - Held->GetComponentLocation().Z);
		}
		// Then look down and up while holding: the server logs whether the hands still reach the box (SRV_ANIM pitch).
		if (StepTime > 4.0f && StepTime <= 8.5f)
		{
			FRotator Look = PlayerController->GetControlRotation();
			Look.Pitch = StepTime <= 5.5f ? -35.0f : (StepTime <= 7.0f ? 25.0f : 60.0f);
			PlayerController->SetControlRotation(Look);
		}
		// Debug: where things are while looking up steeply.
		if (StepTime > 8.3f && StepTime - DeltaTime <= 8.3f)
		{
			const FTransform& MeshWorld = Me->GetMesh()->GetComponentTransform();
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			float HoldDistance, DownOffset;
			Me->GetEffectiveCarryOffsets(HoldDistance, DownOffset);
			const FRotator CarryRotation(0.0f, ViewRotation.Yaw, 0.0f);
			const FVector Raw = ViewLocation + Me->GetCarryAimRotation(ViewRotation).Vector() * HoldDistance - FVector::UpVector * DownOffset;
			const FVector Reached = Me->KeepHoldPointInReach(Raw, CarryRotation);
			const FVector Cleared = Me->KeepHoldPointClearOfBody(Reached);
			FTransform GripA, GripB;
			const ADeliveryPackage* Box = Cast<ADeliveryPackage>(Held->GetOwner());
			if (Box)
			{
				Me->GetCarryGripWorldTransforms(GripA, GripB);
			}
			auto M = [&MeshWorld](const FVector& W) { return Vec(MeshWorld.InverseTransformPosition(W)); };
			Log(FString::Printf(TEXT("DEBUG_UP raw=%s reached=%s cleared=%s box=%s shoulderL=%s shoulderR=%s gripA=%s gripB=%s handL=%s handR=%s"),
				*M(Raw), *M(Reached), *M(Cleared), *M(Held->GetComponentLocation()),
				*M(Me->GetMesh()->GetBoneLocation(TEXT("upperarm_L"))), *M(Me->GetMesh()->GetBoneLocation(TEXT("upperarm_R"))),
				*M(GripA.GetLocation()), *M(GripB.GetLocation()),
				*M(Me->GetMesh()->GetBoneLocation(TEXT("hand_L"))), *M(Me->GetMesh()->GetBoneLocation(TEXT("hand_R")))));
		}
		// Fast mouse flick (진우 PIE 11-24: "마우스를 빠르게 흔들면 상자가 잘 못 따라온다"): 720 deg/s of yaw for 0.5 s
		// each way. How far the box trails the hold point here (the owner's own predicted copy); the host measures its copy.
		if (StepTime > 8.5f && StepTime <= 9.8f)
		{
			FRotator Look = PlayerController->GetControlRotation();
			Look.Pitch = 0.0f;
			if (StepTime > 8.7f && StepTime <= 9.7f)
			{
				Look.Yaw += (StepTime <= 9.2f ? 720.0f : -720.0f) * DeltaTime;
				FlickMaxGap = FMath::Max(FlickMaxGap, static_cast<float>(FVector::Dist(Held->GetComponentLocation(), Me->HeldTargetLocation)));
				// The box's facing against the carry rotation it is driven to (not the view yaw: they differ by the carry offset).
				FlickMaxAngle = FMath::Max(FlickMaxAngle, FMath::RadiansToDegrees(static_cast<float>(Held->GetComponentQuat().AngularDistance(Me->HeldTargetRotation.Quaternion()))));
			}
			else if (StepTime > 9.7f && FlickStopAngle < 0.0f)
			{
				// The view has stopped: what is still off now, the box turns afterwards on its own (진우 PIE 11-25).
				FlickStopAngle = FMath::RadiansToDegrees(static_cast<float>(Held->GetComponentQuat().AngularDistance(Me->HeldTargetRotation.Quaternion())));
			}
			PlayerController->SetControlRotation(Look);
			// "-WPFlickFrames" with -RenderClient: the flick from the carrier's eyes. The host slows the game to a quarter
			// while the client carries, and a shot every 0.1 real s is 40 game frames a second (a shot every frame made the
			// client run at 5 fps, which changed the very result being filmed).
			static const bool bFlickFrames = FParse::Param(FCommandLine::Get(), TEXT("WPFlickFrames"));
			const double Now = FPlatformTime::Seconds();
			if (bFlickFrames && FlickFrame < 400 && Now - FlickLastShot >= 0.1)
			{
				FlickLastShot = Now;
				Screenshot(*FString::Printf(TEXT("flick_%03d"), FlickFrame++));
			}
		}
		if (StepTime > 9.9f)
		{
			Log(FString::Printf(TEXT("RESULT carry_flick max_gap=%.1f max_turn_behind=%.0f turn_left_at_stop=%.0f (box vs carry pose while turning 720 deg/s, client copy)"),
				FlickMaxGap, FlickMaxAngle, FlickStopAngle));
			FVector Mean = FVector::ZeroVector;
			for (const FVector& Sample : StillSamples) { Mean += Sample; }
			Mean /= FMath::Max(StillSamples.Num(), 1);
			float MaxDeviation = 0.0f;
			float FrameJitter = 0.0f;
			for (int32 Index = 0; Index < StillSamples.Num(); ++Index)
			{
				MaxDeviation = FMath::Max(MaxDeviation, FVector::Dist(StillSamples[Index], Mean));
				if (Index > 0)
				{
					FrameJitter = FMath::Max(FrameJitter, FVector::Dist(StillSamples[Index], StillSamples[Index - 1]));
				}
			}
			float MeanSag = 0.0f;
			for (float Sag : SagSamples) { MeanSag += Sag; }
			MeanSag /= FMath::Max(SagSamples.Num(), 1);
			Log(FString::Printf(TEXT("RESULT still samples=%d mean_sag=%.1f max_dev=%.2f max_frame_step=%.2f box=%s grav=%d"),
				StillSamples.Num(), MeanSag, MaxDeviation, FrameJitter, *Vec(Mean), Held->IsGravityEnabled() ? 1 : 0));
			LogFirstPersonArms(TEXT("carry"));

			// The warehouse is open, so the "wall" is the truck's side: the box must stop there and the truck must not move.
			ADeliveryTruck* Truck = FindTruck();
			const FVector ToTruck = Truck ? (Truck->GetActorLocation() - Me->GetActorLocation()) : FVector::ForwardVector;
			WallYaw = FRotator(0.0f, ToTruck.GetSafeNormal2D().Rotation().Yaw, 0.0f);
			WallStartDistance = ToTruck.Size2D();
			TruckStartLocation = Truck ? Truck->GetActorLocation() : FVector::ZeroVector;
			PlayerController->SetControlRotation(WallYaw);
			Log(FString::Printf(TEXT("CLI walking into truck yaw=%.0f dist=%.0f truck=%s"), WallYaw.Yaw, WallStartDistance, *Vec(TruckStartLocation)));
			WallFrames = WallPenetrationFrames = BodyOverlapFrames = 0;
			WallMaxBodyDepth = WallEndBodyDepth = -1000.0f;
			WallInsideFrames = 0;
			WallMaxDepthInfo.Reset();
			SetStep(4);
		}
		break;

	case 4: // Walk into the wall carrying the box.
	{
		// First-person hand shake while walking: how far the hand moves on screen (camera space) frame to frame. Starts after
		// the box has settled from the look-up step before (its descent read as shake).
		if (Held && Me->FirstPersonArms && Me->FirstPersonArms->GetAttachParent() && StepTime > 1.5f && StepTime < 3.5f)
		{
			const FVector Hand = Me->FirstPersonArms->GetAttachParent()->GetComponentTransform().InverseTransformPosition(
				Me->FirstPersonArms->GetSocketLocation(TEXT("hand_L")));
			const FVector BoxCam = Me->FirstPersonArms->GetAttachParent()->GetComponentTransform().InverseTransformPosition(Held->GetComponentLocation());
			if (bHaveLastFpHand)
			{
				FpHandStepMax = FMath::Max(FpHandStepMax, FVector::Dist(Hand, LastFpHand));
				FpHandStepSum += FVector::Dist(Hand, LastFpHand);
				FpBoxStepSum += FVector::Dist(BoxCam, LastFpBox);
				FpBoxStepMax = FMath::Max(FpBoxStepMax, FVector::Dist(BoxCam, LastFpBox));
				// Shake = how much the per-frame motion changes (a box that trails at a steady offset scores 0).
				const FVector BoxStep = BoxCam - LastFpBox;
				if (FpHandSteps > 0)
				{
					FpBoxJerkSum += FVector::Dist(BoxStep, LastFpBoxStep);
				}
				LastFpBoxStep = BoxStep;
				// The camera's own world motion: steady walking gives the same step every frame (per second).
				const FVector CamVel = (Me->FirstPersonArms->GetAttachParent()->GetComponentLocation() - LastFpCam) / FMath::Max(DeltaTime, 0.001f);
				const FVector BoxVel = (Held->GetComponentLocation() - LastFpBoxWorld) / FMath::Max(DeltaTime, 0.001f);
				if (FpHandSteps > 0)
				{
					FpCamJerkSum += FVector::Dist(CamVel, LastFpCamVel);
					FpBoxVelJerkSum += FVector::Dist(BoxVel, LastFpBoxVel);
				}
				LastFpCamVel = CamVel;
				LastFpBoxVel = BoxVel;
				FpDtMin = FMath::Min(FpDtMin, DeltaTime);
				FpDtMax = FMath::Max(FpDtMax, DeltaTime);
				++FpHandSteps;
			}
			LastFpHand = Hand;
			LastFpBox = BoxCam;
			LastFpCam = Me->FirstPersonArms->GetAttachParent()->GetComponentLocation();
			LastFpBoxWorld = Held->GetComponentLocation();
			bHaveLastFpHand = true;
		}
		if (!Held)
		{
			Log(FString::Printf(TEXT("FAIL CLI lost the box while walking after %.2fs"), StepTime));
			StepTime = 100.0f;
		}
		PlayerController->SetControlRotation(WallYaw);
		Me->AddMovementInput(WallYaw.Vector(), 1.0f);
		if (Held)
		{
			++WallFrames;
			const FVector Extent = Held->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Held->GetComponentScale())).BoxExtent * 0.85f;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestPenetration), false, Held->GetOwner());
			FCollisionObjectQueryParams StaticTypes;
			StaticTypes.AddObjectTypesToQuery(ECC_WorldStatic);
			StaticTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
			StaticTypes.AddObjectTypesToQuery(ECC_Vehicle);
			Params.AddIgnoredActor(Me);
			if (GetWorld()->OverlapAnyTestByObjectType(Held->GetComponentLocation(), Held->GetComponentQuat(), StaticTypes, FCollisionShape::MakeBox(Extent), Params))
			{
				++WallPenetrationFrames;
			}
			FCollisionObjectQueryParams PawnTypes;
			PawnTypes.AddObjectTypesToQuery(ECC_Pawn);
			FCollisionQueryParams PawnParams(SCENE_QUERY_STAT(AutoTestBody), false, Held->GetOwner());
			// The box no longer collides with its own carrier's capsule (it stays out of the visible body instead).
			PawnParams.AddIgnoredActor(Me);
			if (GetWorld()->OverlapAnyTestByObjectType(Held->GetComponentLocation(), Held->GetComponentQuat(), PawnTypes, FCollisionShape::MakeBox(Extent), PawnParams))
			{
				++BodyOverlapFrames;
			}
			// ...so how far it comes into its own carrier's body front instead (> 0 = inside the body).
			float Depth;
			FVector DepthDirection;
			if (Me->GetHeldPackageBodyDepth(Depth, DepthDirection))
			{
				if (Depth > WallMaxBodyDepth)
				{
					// When and how it got there: still walking (stop too late) or already stopped (box knocked back).
					WallMaxBodyDepth = Depth;
					WallMaxDepthInfo = FString::Printf(TEXT("t=%.2f speed=%.0f pressing=%d blocked=%d box_z=%.0f"), StepTime,
						Me->GetVelocity().Size2D(), Me->bHeldPackagePressing ? 1 : 0, Me->IsHeldPackageBlockingWalk(DepthDirection) ? 1 : 0,
						Held->GetComponentLocation().Z - Me->GetActorLocation().Z);
				}
				WallEndBodyDepth = Depth;
				if (Depth > 0.0f)
				{
					++WallInsideFrames;
				}
			}
		}
		// The end of the push, seen from the eyes (the host takes the side view: TickThirdPersonCarryShots).
		if (Held && !bWallShotTaken && StepTime > 6.0f)
		{
			bWallShotTaken = true;
			Screenshot(TEXT("fp_wall"));
		}
		if (SampleTimer >= 0.25f && Held)
		{
			SampleTimer = 0.0f;
			const UCourierAnimInstance* Anim = Me->GetMesh() ? Cast<UCourierAnimInstance>(Me->GetMesh()->GetAnimInstance()) : nullptr;
			Log(FString::Printf(TEXT("CLI_WALL pawn=%s box=%s box_from_pawn=%.1f anim=%s ground_speed=%.0f"), *Vec(Me->GetActorLocation()), *Vec(Held->GetComponentLocation()),
				FVector::Dist2D(Me->GetActorLocation(), Held->GetComponentLocation()), Anim ? TEXT("courier") : TEXT("none"), Anim ? Anim->GroundSpeed : -1.0f));
		}
		if (StepTime > 7.0f)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestWallEnd), false, Me);
			if (Held) { Params.AddIgnoredActor(Held->GetOwner()); }
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Me->GetActorLocation(), Me->GetActorLocation() + WallYaw.Vector() * 900.0f, ECC_Visibility, Params);
			const ADeliveryTruck* Truck = FindTruck();
			const ADeliveryPackage* Carried = Held ? Cast<ADeliveryPackage>(Held->GetOwner()) : nullptr;
			Log(FString::Printf(TEXT("RESULT fp_carry_predicted=%d box_jerk_mean=%.2f dt=[%.4f,%.4f] world_velocity_change_per_frame cam=%.0f box=%.0f"),
				Carried && Carried->IsLocalCarryPredicted() ? 1 : 0, FpHandSteps > 1 ? FpBoxJerkSum / (FpHandSteps - 1) : -1.0f, FpDtMin, FpDtMax,
				FpHandSteps > 1 ? FpCamJerkSum / (FpHandSteps - 1) : -1.0f, FpHandSteps > 1 ? FpBoxVelJerkSum / (FpHandSteps - 1) : -1.0f));
			Log(FString::Printf(TEXT("RESULT fp_hand_shake_walking max_step=%.2f mean_step=%.2f box_max_step=%.2f box_mean_step=%.2f frames=%d"),
				FpHandStepMax, FpHandSteps > 0 ? FpHandStepSum / FpHandSteps : -1.0f, FpBoxStepMax,
				FpHandSteps > 0 ? FpBoxStepSum / FpHandSteps : -1.0f, FpHandSteps));
			Log(FString::Printf(TEXT("RESULT wall frames=%d penetration_frames=%d body_overlap_frames=%d still_holding=%d pawn_to_wall=%.0f start=%.0f box_from_pawn=%.1f truck_moved=%.1f"),
				WallFrames, WallPenetrationFrames, BodyOverlapFrames, Held ? 1 : 0, bHit ? Hit.Distance : -1.0f, WallStartDistance,
				Held ? FVector::Dist2D(Me->GetActorLocation(), Held->GetComponentLocation()) : -1.0f,
				Truck ? FVector::Dist(Truck->GetActorLocation(), TruckStartLocation) : -1.0f));
			Log(FString::Printf(TEXT("RESULT wall_body_depth max=%.1f end=%.1f inside_frames=%d/%d stop=%d at_max(%s) (cm into the body front, <=0 = in front of it)"),
				WallMaxBodyDepth, WallEndBodyDepth, WallInsideFrames, WallFrames, Me->bStopWalkingIntoHeldBox ? 1 : 0, *WallMaxDepthInfo));
			SetStep(Held ? 5 : 10);
		}
		break;
	}

	case 5: // Turn away from the truck and walk off, then stop and throw (turning in the same frame as the throw swung the
		// box around the body and hid the wind-up).
		PlayerController->SetControlRotation((-WallYaw.Vector()).Rotation());
		if (StepTime <= 1.5f)
		{
			Me->AddMovementInput(-WallYaw.Vector(), 1.0f);
		}
		if (StepTime > 2.3f && Held)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			const FVector Direction = -WallYaw.Vector() + FVector(0.0f, 0.0f, 0.3f);
			PlayerController->SetControlRotation((-WallYaw.Vector()).Rotation());
			Log(FString::Printf(TEXT("CLI throw from %s"), *Vec(Held->GetComponentLocation())));
			Me->ServerThrowHeldPackage(Direction.GetSafeNormal());
			ThrowStartZ = Held->GetComponentLocation().Z;
			ThrowPeakZ = ThrowStartZ;
			bLoggedThrowWindup = false;
			SetStep(6);
		}
		else if (StepTime > 3.8f)
		{
			SetStep(10);
		}
		break;

	case 6:
		if (StepTime > 3.0f && StepTime - DeltaTime <= 3.0f)
		{
			LogFirstPersonArms(TEXT("ready"));
			Screenshot(TEXT("fp_ready"));
		}
		// The throw winds up first: the box rises over the head before it flies.
		if (ClientPackage.IsValid() && StepTime < 0.45f)
		{
			ThrowPeakZ = FMath::Max(ThrowPeakZ, ClientPackage->GetActorLocation().Z);
		}
		else if (!bLoggedThrowWindup)
		{
			bLoggedThrowWindup = true;
			Log(FString::Printf(TEXT("RESULT throw_windup rise=%.0f"), ThrowPeakZ - ThrowStartZ));
		}
		if (StepTime > 4.0f)
		{
			if (ClientPackage.IsValid())
			{
				Log(FString::Printf(TEXT("CLI_THROWN_REST box=%s at %s"), *ClientPackage->GetName(), *Vec(ClientPackage->GetActorLocation())));
			}
			SetStep(10);
		}
		break;

	case 10: // Cargo test: wait to be put into the truck next to a box.
	{
		ADeliveryTruck* Truck = FindTruck();
		ADeliveryPackage* Package = FindNearestFreePackage(Me->GetActorLocation(), 200.0f);
		if (Truck && Package && FVector::Dist(Me->GetActorLocation(), Truck->GetActorLocation()) < 600.0f && StepTime > 2.0f && !Held)
		{
			ClientPackage = Package;
			Log(FString::Printf(TEXT("CLI cargo grab %s pawn=%s"), *Package->GetName(), *Vec(Me->GetActorLocation())));
			Me->ServerRequestGrabPackage(Package);
			SetStep(11);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI never got the cargo box"));
			SetStep(20);
		}
		break;
	}

	case 11: // Store the held box in the nearest free slot.
		if (Held && StepTime > 1.0f)
		{
			ADeliveryTruck* Truck = FindTruck();
			FVector ViewLocation;
			FRotator ViewRotation;
			PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
			float Best = TNumericLimits<float>::Max();
			ClientSlot = INDEX_NONE;
			for (int32 Slot = 0; Truck && Slot < Truck->GetCargoSlotCount(); ++Slot)
			{
				const float Distance = FVector::Dist(ViewLocation, Truck->GetCargoSlotTransform(Slot).GetLocation());
				if (Truck->IsCargoSlotFree(Slot) && Distance < Best)
				{
					Best = Distance;
					ClientSlot = Slot;
				}
			}
			Log(FString::Printf(TEXT("CLI store into slot %d dist=%.0f"), ClientSlot, Best));
			Me->ServerStoreHeldPackageInCargo(Truck, ClientSlot);
			SetStep(12);
		}
		else if (StepTime > 6.0f)
		{
			Log(TEXT("FAIL CLI cargo grab never replicated"));
			SetStep(20);
		}
		break;

	case 12: // Check the stored state replicated, then take it back out (once).
		if (StepTime > 2.5f)
		{
			ADeliveryPackage* Package = ClientPackage.Get();
			const bool bStored = Package && Package->IsStoredInCargo();
			++ClientStoreCount;
			Log(FString::Printf(TEXT("RESULT cli_store_%d stored=%d held=%d box=%s"), ClientStoreCount, bStored ? 1 : 0, Held ? 1 : 0,
				Package ? *Vec(Package->GetActorLocation()) : TEXT("-")));
			if (bStored && ClientStoreCount < 2)
			{
				Me->ServerRequestGrabPackage(Package);
				Log(TEXT("CLI take back from slot"));
				SetStep(11);
			}
			else
			{
				SetStep(20);
			}
		}
		break;

	case 20: // Contest: wait to be put at the contest spot, opposite the host.
		if (FVector2D::Distance(FVector2D(Me->GetActorLocation()), ContestSpot) < 50.0f && !Held && StepTime > 0.5f)
		{
			const UCourierAnimInstance* MyAnim = Me->GetMesh() ? Cast<UCourierAnimInstance>(Me->GetMesh()->GetAnimInstance()) : nullptr;
			Log(FString::Printf(TEXT("RESULT cli_anim_actions last_action=%d (4=stumble from server, 2=interact from cargo store) ragdolling=%d"),
				MyAnim ? static_cast<int32>(MyAnim->LastAction) : -1, Me->IsRagdolling() ? 1 : 0));
			// The host jumped during the cargo test; this machine sees it as a simulated proxy.
			const AWeirdPackageCharacter* Remote = nullptr;
			for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
			{
				if (*It != Me)
				{
					Remote = *It;
				}
			}
			const UCourierAnimInstance* RemoteAnim = Remote && Remote->GetMesh() ? Cast<UCourierAnimInstance>(Remote->GetMesh()->GetAnimInstance()) : nullptr;
			Log(FString::Printf(TEXT("RESULT cli_sees_host_jump jumps=%d lands=%d"), RemoteAnim ? RemoteAnim->JumpCount : -1, RemoteAnim ? RemoteAnim->LandCount : -1));
			Log(TEXT("CLI at contest spot"));
			SetStep(21);
		}
		else if (StepTime > 60.0f)
		{
			Log(TEXT("FAIL CLI never reached the contest spot"));
			SetStep(30);
		}
		break;

	case 21:
	{
		// The box may already be claimed by the host, so look for it regardless of its holder.
		auto ContestBox = [this, Me]() -> ADeliveryPackage*
		{
			ADeliveryPackage* Best = nullptr;
			float BestDistance = 220.0f;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				const float Distance = FVector::Dist(It->GetActorLocation(), Me->GetActorLocation());
				if (!It->IsStoredInCargo() && Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = *It;
				}
			}
			return Best;
		};
		// The server decides both requests in one frame; here only the replicated outcome is checked.
		// Expected: round 1 the host holds it, round 2 this client holds it.
		auto ReportView = [&](int32 Round)
		{
			const ADeliveryPackage* Box = ContestBox();
			const AWeirdPackageCharacter* Holder = Box ? Box->HoldingCharacter.Get() : nullptr;
			Log(FString::Printf(TEXT("RESULT cli_contest_view round=%d i_hold=%d holder=%s"), Round, Held ? 1 : 0,
				!Holder ? TEXT("none") : (Holder == Me ? TEXT("me") : TEXT("other"))));
		};
		if (ClientMark < 1.0f && StepTime > 4.8f)
		{
			ClientMark = 1.0f;
			ReportView(1);
		}
		if (ClientMark < 2.0f && StepTime > 8.8f)
		{
			ClientMark = 2.0f;
			ReportView(2);
		}
		if (StepTime > 10.5f)
		{
			ClientMark = 0.0f;
			SetStep(22);
		}
		break;
	}

	case 22: // Throw back: the server puts the box in this client's hands; throw it at the other player.
		if (Held && ClientMark <= 0.0f)
		{
			ClientMark = StepTime;
		}
		if (Held && ClientMark > 0.0f && StepTime > ClientMark + 0.8f)
		{
			for (TActorIterator<AWeirdPackageCharacter> It(GetWorld()); It; ++It)
			{
				if (*It != Me)
				{
					const FVector ToOther = (It->GetActorLocation() - Me->GetActorLocation()).GetSafeNormal2D();
					Me->ServerThrowHeldPackage((ToOther + FVector(0.0f, 0.0f, 0.1f)).GetSafeNormal());
					Log(TEXT("CLI throws at the host"));
					break;
				}
			}
			ClientMark = 0.0f;
			SetStep(30);
		}
		else if (StepTime > 20.0f)
		{
			Log(TEXT("FAIL CLI was never given the box to throw back"));
			ClientMark = 0.0f;
			SetStep(30);
		}
		break;

	case 30: // Driving: wait to be put at the driver's door, then get in.
	{
		ADeliveryTruck* Truck = FindTruck();
		const FVector Entry = Truck && Truck->EntryPoint ? Truck->EntryPoint->GetComponentLocation() : FVector::ZeroVector;
		if (Truck && !Held && StepTime > 1.0f && FVector::Dist2D(Me->GetActorLocation(), Entry) < 120.0f)
		{
			Log(TEXT("CLI enter truck"));
			Me->ServerInteractWithActor(Truck);
			SetStep(31);
		}
		else if (StepTime > 40.0f)
		{
			Log(TEXT("FAIL CLI never reached the truck door"));
			SetStep(40);
		}
		break;
	}

	default:
		break;
	}
}

void UWeirdPackageAutoTestSubsystem::TickClientDriving(float DeltaTime)
{
	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	ADeliveryTruck* Truck = FindTruck();
	if (!PlayerController || !Truck)
	{
		return;
	}
	UChaosVehicleMovementComponent* Movement = Truck->GetVehicleMovementComponent();
	const bool bDriving = PlayerController->GetPawn() == Truck;

	switch (Step)
	{
	case 31:
		if (bDriving)
		{
			Log(FString::Printf(TEXT("CLI driving after %.2fs"), StepTime));
			SetStep(32);
		}
		else if (StepTime > 5.0f)
		{
			Log(TEXT("FAIL CLI could not get into the truck"));
			SetStep(40);
		}
		break;

	case 32: // Full throttle up to a set speed (a fixed 1.5 s gave anything from 133 to 454 cm/s, so the jump out was
		// sometimes under the safe exit speed and no ragdoll was tested at all).
		Movement->SetSteeringInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		Movement->SetThrottleInput(1.0f);
		if (Movement->GetForwardSpeed() >= DriveTargetSpeed || StepTime > 8.0f)
		{
			if (Movement->GetForwardSpeed() < DriveTargetSpeed)
			{
				Log(FString::Printf(TEXT("FAIL CLI truck only reached %.0f cm/s in 8 s"), Movement->GetForwardSpeed()));
			}
			Log(FString::Printf(TEXT("CLI throttle end fwd=%.0f after %.2fs"), Movement->GetForwardSpeed(), StepTime));
			CoastSpeeds.Reset();
			SetStep(33);
		}
		break;

	case 33: // Let go of W: the truck should coast, not brake.
		Movement->SetThrottleInput(0.0f);
		Movement->SetBrakeInput(0.0f);
		if (CoastSpeeds.Num() == 0 || SampleTimer >= 0.5f)
		{
			SampleTimer = 0.0f;
			CoastSpeeds.Add(Movement->GetForwardSpeed());
		}
		// 1 s: with 3 s the truck reached the wall of the new warehouse and nobody jumped out of a moving truck (2026-12-24).
		if (StepTime > 1.0f)
		{
			FString Speeds;
			for (float Speed : CoastSpeeds) { Speeds += FString::Printf(TEXT(" %.0f"), Speed); }
			const float Start = CoastSpeeds.Num() > 0 ? CoastSpeeds[0] : 0.0f;
			const float End = Movement->GetForwardSpeed();
			Log(FString::Printf(TEXT("RESULT coast start=%.0f end=%.0f decel_per_s=%.0f samples:%s"), Start, End, (Start - End) / StepTime, *Speeds));
			SetStep(34);
		}
		break;

	case 34: // Jump out while still rolling (about 400 cm/s, above the safe exit speed): the body should tumble away.
		Movement->SetBrakeInput(0.0f);
		// Coasting may have slowed it below the jump speed: speed up again first (at most 4 s).
		if (Movement->GetForwardSpeed() < ExitTargetSpeed && StepTime < 4.0f)
		{
			Movement->SetThrottleInput(1.0f);
			break;
		}
		Movement->SetThrottleInput(0.0f);
		Truck->ServerRequestExitVehicle();
		Log(FString::Printf(TEXT("CLI exit truck fwd=%.0f (rolling) after %.2fs of speeding up again"), Movement->GetForwardSpeed(), StepTime));
		bExitRagdollSeen = false;
		ExitRagdollTravel = ExitRagdollMaxSpin = ExitRagdollTime = 0.0f;
		ExitRollEndTime = ExitRollEndTravel = -1.0f;
		ExitLaunchSpeed = Truck->GetVelocity().Size2D();
		SetStep(35);
		break;

	case 35:
		if (AWeirdPackageCharacter* Me = GetLocalCharacter(); Me && Me->IsRagdolling() && Me->GetMesh())
		{
			const FVector Pelvis = Me->GetMesh()->GetBoneLocation(TEXT("pelvis"));
			if (!bExitRagdollSeen)
			{
				bExitRagdollSeen = true;
				ExitRagdollStart = Pelvis;
			}
			ExitRagdollTravel = FMath::Max(ExitRagdollTravel, static_cast<float>(FVector::Dist2D(Pelvis, ExitRagdollStart)));
			ExitRagdollTime += DeltaTime;
			if (!Me->bRagdollRolling && ExitRollEndTime < 0.0f)
			{
				ExitRollEndTime = ExitRagdollTime;
				ExitRollEndTravel = ExitRagdollTravel;
			}
			ExitRagdollMaxSpin = FMath::Max(ExitRagdollMaxSpin, FMath::RadiansToDegrees(Me->GetMesh()->GetPhysicsAngularVelocityInRadians(TEXT("pelvis")).Size()));
		}
		if (!bDriving && ClientMark < 1.0f)
		{
			ClientMark = 1.0f;
			Log(FString::Printf(TEXT("CLI back on foot after %.2fs truck_speed=%.0f"), StepTime, Truck->GetVelocity().Size()));
		}
		if (StepTime > 8.0f)
		{
			Log(FString::Printf(TEXT("RESULT cli_after_exit on_foot=%d truck_speed=%.1f"), bDriving ? 0 : 1, Truck->GetVelocity().Size()));
			Log(FString::Printf(TEXT("RESULT cli_exit_ragdoll ragdolled=%d travel=%.0f max_spin_deg_s=%.0f truck_speed=%.0f limp_time=%.2f roll_end(t=%.2f travel=%.0f)"),
				bExitRagdollSeen ? 1 : 0, ExitRagdollTravel, ExitRagdollMaxSpin, ExitLaunchSpeed, ExitRagdollTime, ExitRollEndTime, ExitRollEndTravel));
			ClientMark = 0.0f;
			SetStep(40);
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Delivery map, server: watch the arrival, compare the world, deliver, end the round and vote to return.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickServerDelivery(float DeltaTime)
{
	AWeirdPackageCharacter* Client = GetRemoteCharacter();
	if (SampleTimer >= 0.5f && WorldTime < 15.0f)
	{
		SampleTimer = 0.0f;
		Log(FString::Printf(TEXT("SRV_ARRIVE client_pawn=%s"), Client ? *Vec(Client->GetActorLocation()) : TEXT("-")));
	}

	switch (Step)
	{
	case 0:
		if (StepTime > 8.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("arrival"));
			int32 Packages = 0, Stored = 0;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				++Packages;
				Stored += It->IsStoredInCargo() ? 1 : 0;
			}
			Log(FString::Printf(TEXT("RESULT srv_packages=%d stored=%d"), Packages, Stored));

			// Far drop-off zones are not network-relevant to the client yet; walk the client to the villa so it
			// receives them, and compare again later.
			for (TActorIterator<ADeliveryDropoffZone> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Client ? Client->GetActorLocation() : FVector::ZeroVector) > 50000.0f)
				{
					const FVector Destination = It->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f);
					TeleportCharacter(Client, Destination, Client ? Client->GetActorRotation() : FRotator::ZeroRotator);
					Log(FString::Printf(TEXT("SRV moved client to villa zone %s at %s"), *It->DeliveryAddressId.ToString(), *Vec(Destination)));
					break;
				}
			}
			SetStep(1);
		}
		break;

	case 1: // Put every required box into its own drop-off zone.
		if (StepTime > 4.0f)
		{
			int32 Moved = 0, NoZone = 0;
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				ADeliveryPackage* Package = *It;
				if (!Package->bRequiredForRound || Package->bIsDelivered || Package->bIsLost)
				{
					continue;
				}
				ADeliveryDropoffZone* Zone = nullptr;
				for (TActorIterator<ADeliveryDropoffZone> ZoneIt(GetWorld()); ZoneIt; ++ZoneIt)
				{
					if (ZoneIt->DeliveryAddressId == Package->DeliveryAddressId)
					{
						Zone = *ZoneIt;
						break;
					}
				}
				if (!Zone)
				{
					++NoZone;
					Log(FString::Printf(TEXT("NOZONE %s addr=%s"), *Package->GetName(), *Package->DeliveryAddressId.ToString()));
					continue;
				}
				if (ADeliveryTruck* Truck = Package->StoredInTruck)
				{
					Truck->RemovePackageFromCargo(Package);
				}
				Package->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
				PlacePackageOnFloor(Package, Zone->AcceptanceVolume->GetComponentLocation());
				++Moved;
			}
			Log(FString::Printf(TEXT("RESULT deliver_moved=%d no_zone=%d"), Moved, NoZone));
			SetStep(2);
		}
		break;

	case 2:
		if (StepTime > 6.0f)
		{
			LogRoundState(TEXT("after_delivery"));
			for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
			{
				FString ZoneText = TEXT("-");
				for (TActorIterator<ADeliveryDropoffZone> ZoneIt(GetWorld()); ZoneIt; ++ZoneIt)
				{
					if (ZoneIt->DeliveryAddressId == It->DeliveryAddressId)
					{
						ZoneText = FString::Printf(TEXT("%s vol=%s ext=%s"), *ZoneIt->PlateLabel.ToString(),
							*Vec(ZoneIt->AcceptanceVolume->GetComponentLocation()), *Vec(ZoneIt->AcceptanceVolume->GetScaledBoxExtent()));
						break;
					}
				}
				Log(FString::Printf(TEXT("DELIVERY %s addr=%s required=%d delivered=%d lost=%d damaged=%d sim=%d at=%s v=%.0f zone=%s"),
					*It->GetName(), *It->DeliveryAddressId.ToString(), It->bRequiredForRound ? 1 : 0, It->bIsDelivered ? 1 : 0,
					It->bIsLost ? 1 : 0, It->bIsDamaged ? 1 : 0, It->PackageMesh->IsSimulatingPhysics() ? 1 : 0,
					*Vec(It->GetActorLocation()), It->PackageMesh->GetPhysicsLinearVelocity().Size(), *ZoneText));
			}
			AWeirdPackageGameState* GameState = GetWorld()->GetGameState<AWeirdPackageGameState>();
			const bool bEnded = GameState && GameState->TryEndDeliveryRound();
			Log(FString::Printf(TEXT("RESULT round_end=%d"), bEnded ? 1 : 0));
			SetStep(3);
		}
		break;

	case 3:
		if (StepTime > 4.0f)
		{
			LogRoundState(TEXT("resolved"));
			AWeirdPackageGameMode* GameMode = GetWorld()->GetAuthGameMode<AWeirdPackageGameMode>();
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (GameMode && It->Get())
				{
					GameMode->RegisterReturnToWarehouseVote(It->Get());
				}
			}
			Log(TEXT("SRV voted to return"));
			SetStep(4);
		}
		break;

	case 4:
		if (StepTime > 30.0f)
		{
			Log(TEXT("FAIL return travel did not happen"));
			LogRoundState(TEXT("stuck"));
			FPlatformMisc::RequestExit(false);
			bActive = false;
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Delivery map, client: does the pawn land on a floor, is the world identical, do the results replicate.
// ---------------------------------------------------------------------------------------------------------------
void UWeirdPackageAutoTestSubsystem::TickClientDelivery(float DeltaTime)
{
	AWeirdPackageCharacter* Me = GetLocalCharacter();
	if (Me)
	{
		if (ArrivalZ == 0.0f)
		{
			ArrivalZ = Me->GetActorLocation().Z;
			Log(FString::Printf(TEXT("CLI first pawn at %s after %.2fs"), *Vec(Me->GetActorLocation()), WorldTime));
		}
		MinPawnZ = FMath::Min(MinPawnZ, Me->GetActorLocation().Z);
		// Shots for look/UI checks (with -RenderClient, -WPShotUI for the HUD): the street on arrival, the result receipt.
		static bool bArrivalShot = false;
		if (!bArrivalShot && WorldTime >= 6.0f)
		{
			bArrivalShot = true;
			Screenshot(TEXT("delivery_arrival"));
		}
		// "-WPExposureSweep": the same view again with the exposure 1, 2 and 3 stops lower (manual exposure, so it
		// changes at once), to pick the neighbourhood exposure from one layout.
		static const bool bExposureSweep = FParse::Param(FCommandLine::Get(), TEXT("WPExposureSweep"));
		// Each step sets the offset, then shoots 0.3 s later (a shot in the same frame could still use the old value).
		static int32 SweepSet = 0;
		static int32 SweepShot = 0;
		if (bExposureSweep && bArrivalShot && GEngine)
		{
			if (SweepSet < 3 && SweepSet == SweepShot && WorldTime >= 6.6f + SweepSet * 0.8f)
			{
				++SweepSet;
				GEngine->Exec(GetWorld(), *FString::Printf(TEXT("r.ExposureOffset %d"), -SweepSet));
			}
			else if (SweepShot < SweepSet && WorldTime >= 6.9f + (SweepSet - 1) * 0.8f)
			{
				++SweepShot;
				Screenshot(*FString::Printf(TEXT("delivery_arrival_ev%d"), -SweepShot));
				if (SweepShot == 3)
				{
					GEngine->Exec(GetWorld(), TEXT("r.ExposureOffset 0"));
				}
			}
		}
		static float ResolvedAt = -1.0f;
		const AWeirdPackageGameState* DeliveryState = GetWorld()->GetGameState<AWeirdPackageGameState>();
		if (ResolvedAt < 0.0f && DeliveryState && (DeliveryState->bDeliverySucceeded || DeliveryState->bDeliveryFailed))
		{
			ResolvedAt = WorldTime;
		}
		static bool bResultShot = false;
		if (!bResultShot && ResolvedAt >= 0.0f && WorldTime >= ResolvedAt + 1.0f)
		{
			// A second after the result, so the receipt is up.
			bResultShot = true;
			Screenshot(TEXT("delivery_result"));
		}
		// Frame time in the neighbourhood (grass, fog, lights): 4-12 s after arrival. Meaningful with -RenderClient;
		// "-WPGrassPerf" also turns the view slowly all the way round so every direction is sampled.
		if (WorldTime >= 4.0f && WorldTime < 12.0f)
		{
			DeliveryFrameMs.Add(FApp::GetDeltaTime() * 1000.0f);
			if (FApp::GetDeltaTime() > 0.04)
			{
				// Hitches: when (to match against other log lines) and which thread.
				Log(FString::Printf(TEXT("HITCH t=%.2f frame_ms=%.0f game_ms=%.1f render_ms=%.1f gpu_ms=%.1f"), WorldTime,
					FApp::GetDeltaTime() * 1000.0, FPlatformTime::ToMilliseconds(GGameThreadTime),
					FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0))));
			}
			DeliveryGameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
			DeliveryRenderMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
			DeliveryGpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
			static const bool bSweep = FParse::Param(FCommandLine::Get(), TEXT("WPGrassPerf"));
			if (bSweep)
			{
				// Uncapped while measuring (the test runs at t.MaxFPS 60, which would hide the headroom).
				static bool bUncapped = false;
				if (!bUncapped && GEngine)
				{
					bUncapped = true;
					GEngine->Exec(GetWorld(), TEXT("t.MaxFPS 0"));
					// "-WPNoVolFog": the same without volumetric fog (its cost with many lights).
					if (FParse::Param(FCommandLine::Get(), TEXT("WPNoVolFog")))
					{
						GEngine->Exec(GetWorld(), TEXT("r.VolumetricFog 0"));
					}
				}
				if (APlayerController* Controller = Cast<APlayerController>(Me->GetController()))
				{
					Controller->SetControlRotation(FRotator(-5.0f, (WorldTime - 4.0f) * 45.0f, 0.0f));
				}
				// "-WPPerfShot": pictures at three headings of the sweep (looks before / after a grass change).
				static int32 PerfShots = 0;
				if (PerfShots < 3 && WorldTime >= 4.5f + PerfShots * 2.0f && FParse::Param(FCommandLine::Get(), TEXT("WPPerfShot")))
				{
					Screenshot(*FString::Printf(TEXT("grass_look_%d"), PerfShots));
					++PerfShots;
				}
				// "-WPPerfDump": one frame's stat tree (> 0.2 ms) into the log, 8 s in.
				static bool bDumped = false;
				if (!bDumped && WorldTime >= 8.0f && GEngine && FParse::Param(FCommandLine::Get(), TEXT("WPPerfDump")))
				{
					bDumped = true;
					GEngine->Exec(GetWorld(), TEXT("stat dumpframe -ms=0.2"));
				}
			}
		}
		else if (WorldTime >= 12.0f && !bDeliveryPerfLogged && DeliveryFrameMs.Num() > 10)
		{
			bDeliveryPerfLogged = true;
			TArray<float> Sorted = DeliveryFrameMs;
			Sorted.Sort();
			float Sum = 0.0f;
			for (const float Ms : Sorted) { Sum += Ms; }
			Log(FString::Printf(TEXT("RESULT cli_delivery_frame avg_ms=%.1f p95_ms=%.1f max_ms=%.1f frames=%d (rendering=%d)"),
				Sum / Sorted.Num(), Sorted[FMath::Min(Sorted.Num() - 1, FMath::FloorToInt(Sorted.Num() * 0.95f))], Sorted.Last(),
				Sorted.Num(), FApp::CanEverRender() ? 1 : 0));
			auto Average = [](const TArray<float>& Values)
			{
				float Total = 0.0f;
				for (const float Value : Values) { Total += Value; }
				return Values.IsEmpty() ? 0.0f : Total / Values.Num();
			};
			Log(FString::Printf(TEXT("RESULT cli_delivery_threads game_ms=%.1f render_ms=%.1f gpu_ms=%.1f"),
				Average(DeliveryGameMs), Average(DeliveryRenderMs), Average(DeliveryGpuMs)));
		}
		if (!bReportedFall && Me->GetActorLocation().Z < ArrivalZ - 400.0f)
		{
			bReportedFall = true;
			Log(FString::Printf(TEXT("FAIL CLI pawn fell from z=%.0f to %.0f"), ArrivalZ, Me->GetActorLocation().Z));
		}
	}
	if (SampleTimer >= 0.5f && WorldTime < 15.0f)
	{
		SampleTimer = 0.0f;
		int32 Modules = 0;
		for (TActorIterator<AVillaModule> It(GetWorld()); It; ++It) { ++Modules; }
		int32 Packages = 0, Stored = 0, BelowWorld = 0;
		for (TActorIterator<ADeliveryPackage> It(GetWorld()); It; ++It)
		{
			++Packages;
			Stored += It->IsStoredInCargo() ? 1 : 0;
			BelowWorld += It->GetActorLocation().Z < -2000.0f ? 1 : 0;
		}
		bool bFloor = false;
		if (Me)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AutoTestFloorCheck), false, Me);
			bFloor = GetWorld()->LineTraceSingleByChannel(Hit, Me->GetActorLocation(), Me->GetActorLocation() - FVector(0.0f, 0.0f, 300.0f), ECC_Visibility, Params);
		}
		Log(FString::Printf(TEXT("CLI_ARRIVE pawn=%s floor=%d vz=%.0f modules=%d packages=%d stored=%d below_world=%d"),
			Me ? *Vec(Me->GetActorLocation()) : TEXT("-"), bFloor ? 1 : 0, Me ? Me->GetVelocity().Z : 0.0f, Modules, Packages, Stored, BelowWorld));
	}

	switch (Step)
	{
	case 0:
		if (StepTime > 8.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("arrival"));
			Log(FString::Printf(TEXT("RESULT cli_arrival fell=%d min_z=%.0f arrival_z=%.0f"), bReportedFall ? 1 : 0, MinPawnZ, ArrivalZ));
			SetStep(1);
		}
		break;
	case 1:
		if (StepTime > 9.0f)
		{
			LogWorldFingerprint();
			LogRoundState(TEXT("after_delivery"));
			SetStep(2);
		}
		break;
	case 2:
		if (StepTime > 5.0f)
		{
			LogRoundState(TEXT("resolved"));
			SetStep(3);
		}
		break;
	default:
		break;
	}
}
