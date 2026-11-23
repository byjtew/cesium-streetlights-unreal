// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"


CESIUMSTREETLIGHTSFORUNREAL_API DECLARE_LOG_CATEGORY_EXTERN(LogCesiumStreetlights, Log, All);

class FCesiumStreetlightsForUnrealModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
