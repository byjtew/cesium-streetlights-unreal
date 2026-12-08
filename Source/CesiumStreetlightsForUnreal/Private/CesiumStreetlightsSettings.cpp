#include "CesiumStreetlightsSettings.h"

#include "HAL/IConsoleManager.h"


double UCesiumStreetlightsSettings::GetMinScreenRadius() const
{
	if (UseEngineMinScreenRadiusForLights)
	{
		static const IConsoleVariable* engine_min_screen_radius = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MinScreenRadiusForLights"));
		if (engine_min_screen_radius)
		{
			return FMath::Max(engine_min_screen_radius->GetFloat(), 0.0001f);
		}
	}
	return MinScreenRadiusForStreetlights;
}
