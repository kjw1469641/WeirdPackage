// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WeirdPackageAutoTest.generated.h"

class ADeliveryPackage;
class ADeliveryTruck;
class AWeirdPackageCharacter;

/**
 * Two-process multiplayer smoke test. Exists only when the command line has -WPAutoTest.
 * The listen server drives the round (dispatch, delivery, round end, return vote); the client drives its own
 * character through real server RPCs (grab, carry into a wall, throw, store in a cargo slot). Both sides log
 * "[WPAutoTest]" lines that are compared afterwards. Never active in normal play or PIE.
 */
UCLASS()
class WEIRDPACKAGE_API UWeirdPackageAutoTestSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	enum class EMapKind : uint8 { Unknown, Warehouse, Delivery, Menu };

	void TickServerWarehouse(float DeltaTime);
	void TickClientWarehouse(float DeltaTime);
	void TickClientDriving(float DeltaTime);
	void TickServerDelivery(float DeltaTime);
	void TickClientDelivery(float DeltaTime);

	/** "-WPFullLoop" (WeirdPackageAutoTestLoop.cpp): several rounds in a row instead of the single-round test:
	 *  everything delivered by the client's own hands, nothing delivered (game over, new run), everybody down,
	 *  and the last one standing leaves. */
	void TickLoop(float DeltaTime);
	void TickLoopServerWarehouse();
	void TickLoopServerDelivery();
	void TickLoopClient();
	void TickLoopMenu();
	bool TickLoopArrival();
	/** "-WPStallHost=8" / "-WPStallGuest=10" (seconds, both on both machines): freezes that machine during the first
	 *  departure; the test ends as soon as it is clear whether the guest came along. */
	bool TickLoopStall();
	bool bLoopStalled = false;
	/** Shop goods and hand carts on this machine, as one line (compared between the two machines and over the rounds). */
	FString DescribeLoopGoods() const;
	void Check(const TCHAR* What, bool bPassed, const FString& Detail = FString()) const;
	int32 LoopVisit = 0;
	int32 LoopDelivery = 0;
	bool bLoopArrivalDone = false;
	FVector LoopWalkStart = FVector::ZeroVector;
	float LoopWalkBest = 0.0f;
	float LoopArrivalTime = 0.0f;
	float LoopTimer = 0.0f;
	float LoopHostDownTime = 0.0f;
	bool bLoopVoted = false;
	TWeakObjectPtr<ADeliveryPackage> LoopPackage;
	TSet<TWeakObjectPtr<ADeliveryPackage>> LoopTried;

	void Log(const FString& Message) const;
	float ServerTime() const;
	AWeirdPackageCharacter* GetLocalCharacter() const;
	AWeirdPackageCharacter* GetRemoteCharacter() const;
	ADeliveryTruck* FindTruck() const;
	ADeliveryPackage* FindNearestFreePackage(const FVector& Location, float MaxDistance) const;
	void LogSpawnOverlaps() const;
	void LogWorldFingerprint() const;
	void LogRoundState(const TCHAR* Label) const;
	bool PlacePackageOnFloor(ADeliveryPackage* Package, const FVector& Location) const;
	void TeleportCharacter(AWeirdPackageCharacter* Character, const FVector& Location, const FRotator& Rotation) const;
	void SetStep(int32 NewStep);
	void LogFirstPersonArms(const TCHAR* Label) const;
	void Screenshot(const TCHAR* Name) const;
	void LogFirstPersonHandsInBox(const TCHAR* Label) const;
	/** Server (rendering, run_autotest.ps1 -RenderServer): the host's view of the client holding the box at each look pitch. */
	void TickThirdPersonCarryShots(AWeirdPackageCharacter* Client, float DeltaTime);
	void EndThirdPersonCarryShots();
	/** "-WPAnimShowcase": the client stands, walks, runs, then carries a box walking and running; the host films it
	 *  slowed down (show_####, about 40 game frames per second). Replaces the test. */
	void TickClientShowcase(float DeltaTime);
	void TickServerShowcase(float DeltaTime);
	float ShowcaseTime = 0.0f;
	bool bShowcaseStarted = false;
	bool bShowcaseGrabbed = false;
	FVector ShowcaseStart = FVector::ZeroVector;
	int32 ShowcaseFrame = 0;
	double ShowcaseLastShot = 0.0;
	float ShowcaseTimeDilation = 0.25f;
	float ShowcaseFacingYaw = 0.0f;
	float ShowcaseLastLog = 0.0f;
	bool bShowcaseBoxMoved = false;
	bool bShowcaseFacingFromMotion = false;
	bool bShowcaseSawRunBack = false;
	/** Throw and ragdoll at the end of the showcase (2026-12-15, couriers B/C/D in the game). */
	bool bShowcaseThrown = false;
	bool bShowcaseSawHold = false;
	float ShowcaseReleasedAt = -1.0f;
	bool bShowcaseRagdolled = false;
	int32 ShowcaseRagdollLog = 0;
	TWeakObjectPtr<class ACameraActor> ShowcaseCamera;
	/** Rendering host: films the client's tumble out of the moving truck as rag_exit_### (made into a video afterwards). */
	void TickRagdollVideo(float DeltaTime);
	TWeakObjectPtr<class ACameraActor> RagdollVideoCamera;
	bool bRagdollVideoOn = false;
	int32 RagdollVideoFrame = 0;
	float RagdollVideoTimer = 0.0f;
	float RagdollVideoAfter = 0.0f;
	/** Server: puts the host's view on a camera looking at the client from YawOffset degrees off its facing. */
	bool PlaceShotCamera(AWeirdPackageCharacter* Client, float YawOffset);
	float LastShotFacingYaw = 1000.0f;

	bool bActive = false;
	TWeakObjectPtr<class ACameraActor> ShotCamera;
	/** Third-person shots taken (bit per look pitch) and how long the client has held the current pitch. */
	int32 TpShotsTaken = 0;
	int32 TpPhase = -1;
	float TpPhaseTime = 0.0f;
	bool bServer = false;
	EMapKind MapKind = EMapKind::Unknown;
	float WorldTime = 0.0f;
	float StepTime = 0.0f;
	float SampleTimer = 0.0f;
	int32 Step = 0;

	// Client carry measurements.
	TArray<FVector> StillSamples;
	TArray<float> SagSamples;
	int32 WallFrames = 0;
	int32 WallPenetrationFrames = 0;
	int32 BodyOverlapFrames = 0;
	float WallStartDistance = 0.0f;
	FRotator WallYaw = FRotator::ZeroRotator;
	FVector TruckStartLocation = FVector::ZeroVector;
	TWeakObjectPtr<ADeliveryPackage> ClientPackage;
	int32 ClientStoreCount = 0;
	int32 ClientSlot = INDEX_NONE;

	// Contest (two players grab one box) and driving tests.
	// Open floor of the middle aisle, 140 cm clear of the package zone (its boxes reach y -309). (300, 400) ended up under the conveyor, and the throw went overhead.
	const FVector2D ContestSpot = FVector2D(0.0f, -450.0f);
	TWeakObjectPtr<ADeliveryPackage> ContestPackage;
	bool bContestHostGrab1 = false;
	bool bContestReport1 = false;
	bool bContestReset = false;
	/** The client was put back on its contest spot after the stumble ragdoll rolled it away. */
	bool bContestRespot = false;
	bool bContestHostGrab2 = false;
	bool bContestReport2 = false;
	bool bClientWasDriver = false;
	float DriveExitTime = -1.0f;
	float ClientMark = 0.0f;
	TArray<float> CoastSpeeds;
	float ThrowStartZ = 0.0f;
	float ThrowPeakZ = 0.0f;
	bool bLoggedThrowWindup = false;
	bool bThrowHitGrab = false;
	bool bThrowHitThrow = false;
	bool bThrowHitReport = false;
	bool bThrowHitRagdollSeen = false;
	bool bThrowBackSetup = false;
	bool bThrowBackGrab = false;
	bool bThrowBackReport = false;
	bool bThrowBackRagdollSeen = false;
	float ThrowBackHealthBefore = 0.0f;
	float ThrowHitHealthBefore = 0.0f;
	FVector ThrowHitStart = FVector::ZeroVector;
	float ThrowHitRolled = 0.0f;
	/** Throw direction of the throw-hit test and the exit point / travel / spin of the client's ragdoll out of the moving truck. */
	FVector ThrowHitDir = FVector::ZeroVector;
	FVector ExitRagdollStart = FVector::ZeroVector;
	bool bExitRagdollSeen = false;
	float ExitRagdollTravel = 0.0f;
	float ExitRagdollMaxSpin = 0.0f;
	/** Driving test: throttle up to this forward speed (cm/s) before coasting, and be at least this fast at the jump out
	 *  (above the truck's safe exit speed of 300, so the tumble out is always tested). */
	float DriveTargetSpeed = 480.0f;
	float ExitTargetSpeed = 400.0f;
	/** Truck speed at the jump, time limp, and when (s, travel cm) the roll handed over to the plain limp body. */
	float ExitLaunchSpeed = 0.0f;
	float ExitRagdollTime = 0.0f;
	float ExitRollEndTime = -1.0f;
	float ExitRollEndTravel = -1.0f;
	bool bIdleShotTaken = false;
	/** Fast mouse flick while carrying: largest gap (cm) / yaw lag (deg) of the box behind its hold point, client and host. */
	float FlickMaxGap = 0.0f;
	float FlickMaxAngle = 0.0f;
	float SrvFlickMaxGap = 0.0f;
	float SrvFlickMaxAngle = 0.0f;
	/** Box facing still off its carry pose (deg) the moment the flick stops: it turns that much afterwards by itself. */
	float FlickStopAngle = -1.0f;
	int32 FlickFrame = 0;
	double FlickLastShot = 0.0;
	/** Host: slowed the game for the client's flick video (-WPFlickFrames). */
	bool bFlickSlowed = false;
	float SrvLastClientYaw = 1000.0f;
	/** Wall step: deepest / last reach of the held box into its carrier's body front (cm), and the shots of it. */
	float WallMaxBodyDepth = -1000.0f;
	float WallEndBodyDepth = -1000.0f;
	int32 WallInsideFrames = 0;
	FString WallMaxDepthInfo;
	bool bWallShotTaken = false;
	/** Host: the same depth measured on the server's copy of the client's box while it presses into the truck. */
	float SrvWallMaxBodyDepth = -1000.0f;
	FString SrvWallMaxDepthInfo;
	/** Host: where the client was when the three carry shots were done, and how long it has stood still since moving on. */
	FVector TpWallStart = FVector::ZeroVector;
	float TpWallStillTime = 0.0f;
	bool bTpWallShotTaken = false;
	float ThrowHitLastGap = -1.0f;
	FVector LastPelvisVel = FVector::ZeroVector;
	int32 RagdollReversals = 0;
	float RagdollMaxSpin = 0.0f;
	bool bCliWasRagdolling = false;
	int32 CliReversals = 0;
	float CliMaxSpin = 0.0f;
	FVector CliLastPelvisVel = FVector::ZeroVector;
	FVector LastFpHand = FVector::ZeroVector;
	bool bHaveLastFpHand = false;
	float FpHandStepMax = 0.0f;
	float FpHandStepSum = 0.0f;
	int32 FpHandSteps = 0;
	FVector LastFpBox = FVector::ZeroVector;
	float FpBoxStepSum = 0.0f;
	float FpBoxStepMax = 0.0f;
	FVector LastFpBoxStep = FVector::ZeroVector;
	float FpBoxJerkSum = 0.0f;
	float FpDtMin = 1.0f;
	float FpDtMax = 0.0f;
	bool bSrvThrowTracking = false;
	bool bSrvThrowLogged = false;
	float SrvThrowStartZ = 0.0f;
	float SrvThrowPeakZ = 0.0f;
	FVector LastFpCam = FVector::ZeroVector;
	FVector LastFpBoxWorld = FVector::ZeroVector;
	FVector LastFpCamVel = FVector::ZeroVector;
	FVector LastFpBoxVel = FVector::ZeroVector;
	float FpCamJerkSum = 0.0f;
	float FpBoxVelJerkSum = 0.0f;

	// Server tracking.
	TWeakObjectPtr<ADeliveryPackage> TrackedPackage;
	TWeakObjectPtr<ADeliveryPackage> TruckTestPackage;
	bool bTrackedWasHeld = false;
	bool bLoggedGrips = false;
	bool bHostJumped = false;
	bool bLoggedHostJump = false;
	float HostJumpStartZ = 0.0f;
	float HostJumpPeakZ = 0.0f;
	float HostJumpMaxAir = 0.0f;
	float HostJumpMaxLand = 0.0f;
	bool bLoggedRagdollEarly = false;
	bool bLoggedRagdollLate = false;
	int32 TruckTestStoreCount = 0;
	int32 TruckTestHoldCount = 0;
	bool bTruckTestWasStored = false;
	bool bTruckTestWasHeld = false;
	float ArrivalZ = 0.0f;
	bool bReportedFall = false;
	/** Client frame times (ms) 4-12 s into the delivery map, logged once as RESULT cli_delivery_frame. */
	TArray<float> DeliveryFrameMs;
	/** The same frames split like "stat unit": game thread, render thread, GPU (ms). */
	TArray<float> DeliveryGameMs;
	TArray<float> DeliveryRenderMs;
	TArray<float> DeliveryGpuMs;
	bool bDeliveryPerfLogged = false;
	float MinPawnZ = TNumericLimits<float>::Max();
};
