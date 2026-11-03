// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "WeirdPackage/Gameplay/Interaction/Interactable.h"
#include "WheeledVehiclePawn.h"
#include "DeliveryTruck.generated.h"

class AWeirdPackageCharacter;
class UCameraComponent;
class UInputAction;
class USceneComponent;
class USpringArmComponent;
struct FInputActionValue;

/**
 * Networked delivery-truck foundation. A Blueprint child supplies the skeletal
 * vehicle mesh, physics asset, wheel classes, and final camera/cargo offsets.
 */
UCLASS(Blueprintable)
class WEIRDPACKAGE_API ADeliveryTruck : public AWheeledVehiclePawn, public IInteractable
{
	GENERATED_BODY()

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
	 * Light brake while neither throttle nor reverse is held, also used after the driver leaves.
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

private:
	void ApplyCoastingBrake();
	void TryParkUnoccupied();

	FTimerHandle ParkCheckTimerHandle;
};
