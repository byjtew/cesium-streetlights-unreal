#include "StreetlightStyleConfiguration.h"


void FStreetlightStyleConfiguration::Preset_Default()
{
	Intensity               = 15.0f;
	SourceRadius            = 2.0f;
	AttenuationRadius       = 40.0f;
	UseTemperatureForColor  = false;
	ColorTemperatureKelvins = 3000.0f;
	Color                   = FColor::White;
	CastShadows             = false;
}

void FStreetlightStyleConfiguration::Preset_Motorway()
{
	Intensity              = 200.0f;
	SourceRadius           = 25.0f;
	AttenuationRadius      = 60.0f;
	UseTemperatureForColor = false;
	Color                  = FColor(255, 244, 214); // warm white
	CastShadows            = true;
}

void FStreetlightStyleConfiguration::Preset_Residential()
{
	Intensity               = 100.0f;
	SourceRadius            = 15.0f;
	AttenuationRadius       = 30.0f;
	UseTemperatureForColor  = true;
	ColorTemperatureKelvins = 3000.0f;
	CastShadows             = false;
}

void FStreetlightStyleConfiguration::Preset_Alley()
{
	Intensity               = 60.0f;
	SourceRadius            = 8.0f;
	AttenuationRadius       = 15.0f;
	UseTemperatureForColor  = true;
	ColorTemperatureKelvins = 2700.0f;
	CastShadows             = false;
}

void FStreetlightStyleConfiguration::Preset_Railway()
{
	Intensity              = 150.0f;
	SourceRadius           = 30.0f;
	AttenuationRadius      = 80.0f;
	UseTemperatureForColor = false;
	Color                  = FColor::White;
	CastShadows            = true;
}


FColor FStreetlightStyleConfiguration::GetLightColor() const
{
	if (not UseTemperatureForColor)
	{
		return Color;
	}

	float kelvins = FMath::Clamp(ColorTemperatureKelvins, 1000.0f, 40000.0f) / 100.0f;
	float r, g, b;
	{
		if (kelvins <= 66.0f)
			r = 1.0f;
		else
			r = FMath::Clamp(1.29293618606f * FMath::Pow(kelvins - 60.0f, -0.1332047592f), 0.0f, 1.0f);
	}
	{
		if (kelvins <= 66.0f)
			g = FMath::Clamp(0.390081578769f * FMath::Loge(kelvins) - 0.631841443788f, 0.0f, 1.0f);
		else
			g = FMath::Clamp(1.12989086089f * FMath::Pow(kelvins - 60.0f, -0.0755148492f), 0.0f, 1.0f);
	}
	{
		if (kelvins >= 66.0f)
			b = 1.0f;
		else if (kelvins <= 19.0f)
			b = 0.0f;
		else
			b = FMath::Clamp(0.54320678911f * FMath::Loge(kelvins - 10.0f) - 1.19625408914f, 0.0f, 1.0f);
	}

	return FLinearColor(r, g, b).ToFColor(false);
}
