// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class SWidget;

namespace WeirdPackageStartup
{
	/** Another copy of the start screen, its bar code as far along as the first one's: covers the first rough frames of the first map. */
	WEIRDPACKAGESTARTUP_API TSharedRef<SWidget> CreateScreen();

	/** Everything is ready: the bar code runs to its end within BarcodeFillTime. */
	WEIRDPACKAGESTARTUP_API void FillBarcode();
	constexpr float BarcodeFillTime = 0.6f;
}
