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
	enum class EMapKind : uint8 { Unknown, Warehouse, Delivery };

	void TickServerWarehouse(float DeltaTime);
	void TickClientWarehouse(float DeltaTime);
	void TickClientDriving(float DeltaTime);
	void TickServerDelivery(float DeltaTime);
	void TickClientDelivery(float DeltaTime);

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

	bool bActive = false;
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
	const FVector2D ContestSpot = FVector2D(300.0f, 400.0f);
	TWeakObjectPtr<ADeliveryPackage> ContestPackage;
	bool bContestHostGrab1 = false;
	bool bContestReport1 = false;
	bool bContestReset = false;
	bool bContestHostGrab2 = false;
	bool bContestReport2 = false;
	bool bClientWasDriver = false;
	float DriveExitTime = -1.0f;
	float ClientMark = 0.0f;
	TArray<float> CoastSpeeds;

	// Server tracking.
	TWeakObjectPtr<ADeliveryPackage> TrackedPackage;
	TWeakObjectPtr<ADeliveryPackage> TruckTestPackage;
	bool bTrackedWasHeld = false;
	int32 TruckTestStoreCount = 0;
	int32 TruckTestHoldCount = 0;
	bool bTruckTestWasStored = false;
	bool bTruckTestWasHeld = false;
	float ArrivalZ = 0.0f;
	bool bReportedFall = false;
	float MinPawnZ = TNumericLimits<float>::Max();
};
