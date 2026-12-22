// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "WeirdPackageCheatManager.generated.h"

class AWeirdPackagePlayerController;

/**
 * Test cheats typed in the console ([`] key), 2026-12-08. Every command starts with WP so the console's completion lists
 * them together; WPHelp prints them all. Not in shipping builds.
 *
 * The commands run on the server: on a client they go there through AWeirdPackagePlayerController::ServerRunCheat
 * and the answer comes back on screen. Engine cheats (Fly, Ghost, Walk, Slomo, God, Teleport) still work too, but only
 * for the player on the hosting machine.
 */
UCLASS()
class WEIRDPACKAGE_API UWeirdPackageCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:
	/** Lists the WP cheats. */
	UFUNCTION(Exec)
	void WPHelp();

	/** Adds money to the team wallet (negative takes it away). */
	UFUNCTION(Exec)
	void WPMoney(const FString& Args);

	/** Sets the team rating (fails the round at 1.0 or below when it ends). */
	UFUNCTION(Exec)
	void WPRating(const FString& Args);

	/** Full health and stamina (not up again after being downed). */
	UFUNCTION(Exec)
	void WPHeal();

	/** Takes no damage, on and off. */
	UFUNCTION(Exec)
	void WPGod();

	/** Stamina never runs out, on and off. */
	UFUNCTION(Exec)
	void WPStamina();

	/** A package of a kind in front of you: glass, cola, flower, mirror, toy, doc (Count of them). */
	UFUNCTION(Exec)
	void WPPackage(const FString& Args);

	/** A hand cart in front of you. */
	UFUNCTION(Exec)
	void WPCart();

	/** To the back of the truck, facing its ramp. */
	UFUNCTION(Exec)
	void WPTruck();

	/** Puts this round's packages into the truck's slots (required ones; "all" for the optional ones too). */
	UFUNCTION(Exec)
	void WPLoad(const FString& Args);

	/** Loads the required packages and leaves for the delivery now. */
	UFUNCTION(Exec)
	void WPDispatch();

	/** Ends the delivery round now (result screen). */
	UFUNCTION(Exec)
	void WPEndRound();

	/** Back to the warehouse now (ends the round first if it is still on). */
	UFUNCTION(Exec)
	void WPReturn();

	/** Power cut on and off on every circuit. */
	UFUNCTION(Exec)
	void WPPower();

	/** Debug text on screen, on and off: impact (package knocks), rules (package rule state), rating. */
	UFUNCTION(Exec)
	void WPDebug(const FString& Args);

	/** Which courier you are: A B C D (or 0-3); no argument = the next one. Same as the warehouse wardrobe, on any map. */
	UFUNCTION(Exec)
	void WPLook(const FString& Args);

	/** Runs a cheat on the server, for the player of Controller. Called by the commands above (directly on the server). */
	static void RunOnServer(AWeirdPackagePlayerController* Controller, const FString& Command, const FString& Args);

	/**
	 * WP commands are read here, the rest of the line as their argument. The engine's own reading of exec parameters
	 * fails on a left-out number outside the editor; the UFUNCTIONs above are there for the console's completion list.
	 */
	virtual bool ProcessConsoleExec(const TCHAR* Cmd, FOutputDevice& Ar, UObject* Executor) override;

private:
	/** Runs here when this machine is the server, otherwise asks the server. */
	void Send(const FString& Command, const FString& Args = FString());
};
