// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "WheeledVehiclePawn.h"
#include "DeliveryTruck.generated.h"

class ADeliveryPackage;
class AWeirdPackageCharacter;
class UBoxComponent;
class UMaterialInterface;
class UCameraComponent;
class UStaticMeshComponent;
class UInputAction;
class USceneComponent;
class USpringArmComponent;
struct FDispatchPackageSnapshot;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTruckCargoLoadChanged, int32, LoadedPackageCount, int32, LoadedRequiredPackageCount);

/**
 * Networked delivery-truck foundation. A Blueprint child supplies the skeletal
 * vehicle mesh, physics asset, wheel classes, and final camera/cargo offsets.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryTruck : public AWheeledVehiclePawn, public IInteractable
{
	GENERATED_BODY()

	/** -WPAutoTest only: drives the truck through its server RPCs and reads the parked state. */
	friend class UWeirdPackageAutoTestSubsystem;

public:
	ADeliveryTruck(const FObjectInitializer& ObjectInitializer);

	/** Parent for the truck cargo zone and later package-securing components. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<USceneComponent> CargoRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Camera")
	TObjectPtr<UCameraComponent> VehicleCamera;

	/** Hidden character location while that player possesses the truck. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Driver")
	TObjectPtr<USceneComponent> DriverSeat;

	/** General interaction point placed beside the vehicle door. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Occupants")
	TObjectPtr<USceneComponent> EntryPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TObjectPtr<USceneComponent> PassengerSeat1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TObjectPtr<USceneComponent> PassengerSeat2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TObjectPtr<USceneComponent> PassengerSeat3;

	/** Driver-side capsule centre used when the driver leaves the truck. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Driver")
	TObjectPtr<USceneComponent> ExitPoint;

	/** Capsule centre beside the front passenger door (PassengerSeat1). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TObjectPtr<USceneComponent> PassengerExitPoint;

	/** Capsule centre behind the truck, used by the cargo-area seats (PassengerSeat2, PassengerSeat3). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TObjectPtr<USceneComponent> CargoExitPoint;

	/** Rear overhead door. Pivot is the top hinge edge; positive pitch folds it in under the cargo roof. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UStaticMeshComponent> CargoDoorMesh;

	/** Blocks the door opening while the door is fully closed. Not welded to the vehicle body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UBoxComponent> CargoDoorCollision;

	/** Flat deck at floor height that carries the ramp out past the rear bumper. Ramp mesh scaled along X. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UStaticMeshComponent> CargoDeckMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UBoxComponent> CargoDeckCollision;

	/** Loading ramp hinged on the deck's outer edge. Pivot is its truck-side top edge; it extends towards -X. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UStaticMeshComponent> CargoRampMesh;

	/** Walkable ramp surface, enabled only while the ramp is fully deployed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	TObjectPtr<UBoxComponent> CargoRampCollision;

	/** Cargo shelf on the left wall. Pivot is the bottom of its wall side; it extends +X (centred) and +Y. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TObjectPtr<UStaticMeshComponent> CargoShelfLeft;

	/** Cargo shelf on the right wall (yaw 180). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TObjectPtr<UStaticMeshComponent> CargoShelfRight;

	/** Cab seats (SM_DeliveryTruck_Seat, faces +X). Decorative, no collision: nobody walks in the cab. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CabSeatDriver;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CabSeatPassenger;

	/** Cab dressing seen through the windows. Pivot: centre of its windshield-side top edge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CabDashboard;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CabSteeringWheel;

	/** Cargo seats deep inside the cargo area, facing each other across the aisle. They collide. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CargoSeatLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Seats")
	TObjectPtr<UStaticMeshComponent> CargoSeatRight;

	/** Local-only translucent copy of the held package shown in the slot it would go into. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TObjectPtr<UStaticMeshComponent> CargoSlotPreview;

	/** Package in each cargo slot: left shelf slots first, then right. Index = shelf * 9 + level * 3 + column. */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TArray<TObjectPtr<ADeliveryPackage>> CargoSlotPackages;

	UFUNCTION(BlueprintPure, Category = "Delivery Truck|Cargo Slots")
	int32 GetCargoSlotCount() const;

	/** World transform of a slot's package centre. */
	UFUNCTION(BlueprintPure, Category = "Delivery Truck|Cargo Slots")
	FTransform GetCargoSlotTransform(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Delivery Truck|Cargo Slots")
	bool IsCargoSlotFree(int32 SlotIndex) const;

	/**
	 * Free slot the view ray points at, or INDEX_NONE. The slot centre must lie within CargoSlotFocusRadius of the
	 * ray and be visible (truck walls block it; the shelves, stored packages, Viewer and HeldActor do not).
	 */
	int32 FindFreeCargoSlotInView(const FVector& ViewLocation, const FVector& ViewDirection, float MaxDistance, const AActor* Viewer, const AActor* HeldActor) const;

	/** Server-only. Seats the package in the slot: physics off, attached to the shelf, rules paused. */
	/** bAnimate: slide in (bigger boxes shrink to the slot) instead of snapping, e.g. not when restoring after travel. */
	bool StorePackageInCargoSlot(ADeliveryPackage* Package, int32 SlotIndex, bool bAnimate = true);

	/** Server-only. Frees the package's slot and restores physics. Returns false if it was not stored here. */
	bool RemovePackageFromCargo(ADeliveryPackage* Package);

	/** Local presentation only. */
	void ShowCargoSlotPreview(int32 SlotIndex, const ADeliveryPackage* Package);
	void HideCargoSlotPreview();

	/** Packages seated in the cargo slots. Before dispatch these are the packages loaded for the round. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CargoCounts, Category = "Delivery Truck|Dispatch")
	int32 LoadedPackageCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CargoCounts, Category = "Delivery Truck|Dispatch")
	int32 LoadedRequiredPackageCount = 0;

	UPROPERTY(BlueprintAssignable, Category = "Delivery Truck|Dispatch")
	FTruckCargoLoadChanged OnCargoLoadChanged;

	/** True while loading (PreDispatch) once every required package of the round sits in a cargo slot. */
	UFUNCTION(BlueprintPure, Category = "Delivery Truck|Dispatch")
	bool AreRequiredPackagesLoaded() const;

	/** Server-only. Starts the delivery phase / travel with the packages in the cargo slots. */
	UFUNCTION(BlueprintCallable, Category = "Delivery Truck|Dispatch")
	bool TryBeginDelivery();

	/** Server-only. One snapshot per seated package, keeping its slot index for the delivery map. */
	void BuildLoadedPackageSnapshots(TArray<FDispatchPackageSnapshot>& OutSnapshots) const;

	/** Whether a point (a hand cart's ground point) lies on the cargo floor, between the rear door and the seats. */
	bool IsInCargoArea(const FVector& WorldLocation) const;

	/** Character currently driving this truck. One truck accepts only one driver. */
	UPROPERTY(ReplicatedUsing = OnRep_DriverCharacter, VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Driver")
	TObjectPtr<AWeirdPackageCharacter> DriverCharacter;

	/** Fixed three-slot replicated array. MaximumPassengerCount selects how many slots are usable. */
	UPROPERTY(ReplicatedUsing = OnRep_PassengerCharacters, VisibleAnywhere, BlueprintReadOnly, Category = "Delivery Truck|Passengers")
	TArray<TObjectPtr<AWeirdPackageCharacter>> PassengerCharacters;

	/** Releases all driving input when possession changes or a menu takes control. */
	UFUNCTION(BlueprintCallable, Category = "Delivery Truck|Input")
	void ClearDrivingInput();

	/**
	 * Server-only. Frees the seat owned by a disconnecting controller so the truck itself
	 * is not destroyed with the leaving player's possessed pawn. Returns the released character.
	 */
	AWeirdPackageCharacter* ReleaseOccupantForLeavingController(AController* LeavingController);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void PawnClientRestart() override;
	virtual void UnPossessed() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual bool CanInteract_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual FText GetInteractionPrompt_Implementation(AWeirdPackageCharacter* InteractingCharacter) const override;
	virtual void Interact_Implementation(AWeirdPackageCharacter* InteractingCharacter) override;

	void Drive(const FInputActionValue& Value);
	void StopDriving(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartHandbrake(const FInputActionValue& Value);
	void StopHandbrake(const FInputActionValue& Value);
	void ApplyUnoccupiedBrake();
	void RequestExitVehicle(const FInputActionValue& Value);
	void EnterVehicle(AWeirdPackageCharacter* InteractingCharacter);
	void EnterPassenger(AWeirdPackageCharacter* InteractingCharacter);
	bool ExitVehicle();
	bool ExitPassenger(AWeirdPackageCharacter* PassengerCharacter);
	/** Tries the preferred exit point first, then the other exit points. */
	bool FindExitLocation(const AWeirdPackageCharacter* ExitingCharacter, const USceneComponent* PreferredExitPoint, FVector& OutExitLocation) const;
	USceneComponent* GetPassengerExitPoint(int32 PassengerIndex) const;
	void RestoreCharacterAtExit(AWeirdPackageCharacter* ExitingCharacter, const FVector& ExitLocation);
	void ApplyUnsafeExit(AWeirdPackageCharacter* ExitingCharacter, AController* ExitingController, const FVector& ExitLocation);
	void SetOccupantPresentation(AWeirdPackageCharacter* Character, bool bRiding) const;
	int32 FindPassengerIndex(const AWeirdPackageCharacter* Character) const;
	int32 FindAvailablePassengerSeatIndex() const;
	USceneComponent* GetPassengerSeat(int32 PassengerIndex) const;

	UFUNCTION(Server, Reliable)
	void ServerRequestExitVehicle();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastSetOccupantPresentation(AWeirdPackageCharacter* Character, bool bRiding);

	UFUNCTION()
	void OnRep_DriverCharacter();

	UFUNCTION()
	void OnRep_PassengerCharacters();

	UFUNCTION()
	void OnRep_CargoCounts();

	/** Uses the existing player movement action: X steers, positive Y accelerates, negative Y brakes/reverses. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Input")
	TObjectPtr<UInputAction> DriveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Input")
	TObjectPtr<UInputAction> LookAction;

	/** Uses the normal jump/space action as the vehicle handbrake. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Input")
	TObjectPtr<UInputAction> HandbrakeAction;

	/** Uses the normal interaction action to leave a possessed truck. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Input")
	TObjectPtr<UInputAction> ExitAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "1.0"))
	float EnterDistance = 300.0f;

	/** Number of passenger seats enabled in addition to the driver. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Passengers", meta = (ClampMin = "0", ClampMax = "3"))
	int32 MaximumPassengerCount = 3;

	/** Exiting at or below this speed is safe. Value is cm/s. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float SafeExitSpeed = 300.0f;

	/** Damage added for each 100 cm/s above SafeExitSpeed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float ExitDamagePer100Speed = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float MaximumExitDamage = 100.0f;

	/** Fraction of the truck velocity inherited by a character leaving at unsafe speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float ExitVelocityMultiplier = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float UnsafeExitSideVelocity = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float UnsafeExitUpwardVelocity = 180.0f;

	/**
	 * Light brake that slows an empty truck (after the driver leaves) until it parks. Not used while driven:
	 * releasing the throttle then coasts (진우, 2026-11-18).
	 * Written to the movement component's IdleBrakeInput. Calling SetBrakeInput for this would not work:
	 * with ReverseAsBrake any brake input above zero becomes a full brake while moving forward.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CoastingBrakeInput = 0.15f;

	/** An unoccupied truck is parked once its forward speed drops below this value (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float ParkSpeedThreshold = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.05"))
	float ParkCheckInterval = 0.2f;

	/** Body damping while parked, so pushing players and carried boxes cannot slide the truck. Removed on entering. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float ParkedLinearDamping = 80.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Driver", meta = (ClampMin = "0.0"))
	float ParkedAngularDamping = 80.0f;

	void SetParkedDamping(bool bParked);
	bool bParkedDampingApplied = false;
	float DrivingLinearDamping = 0.01f;
	float DrivingAngularDamping = 0.0f;

	/** Cargo opens once the truck has no driver and stays at or below this speed (cm/s)... */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "0.0"))
	float CargoOpenSpeed = 30.0f;

	/** ...for this many seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "0.0"))
	float CargoOpenDelay = 1.0f;

	/** Cargo closes when a driver gets in or the truck moves faster than this (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "0.0"))
	float CargoCloseSpeed = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "0.05"))
	float CargoDoorDuration = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "0.05"))
	float CargoRampDuration = 1.2f;

	/** Door pitch when fully open. The closed door leans back ~6 degrees, so 96 leaves it level under the roof. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	float CargoDoorOpenPitch = 96.0f;

	/** Deck hinge (top of the door sill) in vehicle space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	FVector CargoRampHinge = FVector(-362.8f, 0.0f, 95.6f);

	/** Flat deck length. Must clear the rear bumper, which sticks out ~48 cm behind the sill. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "1.0"))
	float CargoDeckLength = 60.0f;

	/** Must match SM_DeliveryTruck_Ramp. Deck and ramp stow end to end under the floor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo", meta = (ClampMin = "1.0"))
	float CargoRampLength = 220.0f;

	/** Ramp pitch when deployed; asin(hinge height / ramp length) puts its end on flat ground. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	float CargoRampDeployedPitch = 25.8f;

	/** Replicated target state. Each machine animates towards it locally. */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo")
	bool bCargoOpen = false;

	/** Slot column centres along each shelf's X axis. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TArray<float> CargoSlotColumnOffsets = { -68.0f, 0.0f, 68.0f };

	/** Package centre heights above the shelf pivot: board tops 4/66/128 cm plus half a 51.2 cm box. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TArray<float> CargoSlotLevelHeights = { 29.6f, 91.6f, 153.6f };

	/** Package centre distance from the wall (shelf depth is 60 cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	float CargoSlotDepth = 30.0f;

	/** How close the view ray must pass to a slot centre to target it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots", meta = (ClampMin = "1.0"))
	float CargoSlotFocusRadius = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Delivery Truck|Cargo Slots")
	TObjectPtr<UMaterialInterface> CargoSlotPreviewMaterial;

private:
	UStaticMeshComponent* GetCargoShelfForSlot(int32 SlotIndex) const;
	FTransform GetCargoSlotLocalTransform(int32 SlotIndex) const;
	/** Places a package-mesh component so its bounds centre sits on the slot centre. */
	/** Where the package mesh sits in a slot, at its seated (small) scale. */
	FTransform GetCargoSlotMeshTransform(int32 SlotIndex, const ADeliveryPackage* Package) const;

	/** Server-only. While loading, marks the package loaded/unloaded for dispatch and the order manifest. */
	void SetPackageLoadedForDispatch(ADeliveryPackage* Package, bool bLoaded) const;
	void RefreshCargoCounts();

	/** Writes IdleBrakeInput: 0 while driven (releasing W coasts), CoastingBrakeInput while empty. */
	void ApplyCoastingBrake(bool bOccupied);
	void TryParkUnoccupied();
	void UpdateCargoOpenState(float DeltaSeconds);
	void UpdateCargoAnimation(float DeltaSeconds);
	void ApplyCargoPose();
	/** Every machine: the engine runs while someone drives, higher with speed. */
	void UpdateEngineSound(float DeltaSeconds);

	FTimerHandle ParkCheckTimerHandle;

	/** Seconds the truck has been unoccupied and slow enough to open the cargo. Server only. */
	float CargoOpenTimer = 0.0f;

	/** 0 = closed, 0..1 door opening, 1..2 ramp deploying, 2 = fully open. */
	float CargoAnimProgress = 0.0f;

	/** The cargo stage last heard (see UpdateCargoAnimation), none while it rests. */
	int32 CargoSoundStage = INDEX_NONE;

	/** This machine has seen a driver in it since the map opened (cargo sounds start then). */
	bool bHasBeenDriven = false;

	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> EngineSound;

	bool bEngineRunning = false;
	float EnginePitch = 1.0f;
};
