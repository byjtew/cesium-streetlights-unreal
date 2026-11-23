#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "StreetlightStyleConfiguration.generated.h"

/**
 * Configuration for a set of streetlights (motorways/residential/alleys/railways/etc.)
 */
USTRUCT(BlueprintType)
struct CESIUMSTREETLIGHTSFORUNREAL_API FStreetlightStyleConfiguration
{
	GENERATED_BODY()

public:
	void Preset_Default();
	void Preset_Motorway();
	void Preset_Residential();
	void Preset_Alley();
	void Preset_Railway();

	FColor  GetLightColor() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(ClampMin="0.0", UIMin="0.0", Units="m"))
	double HeightAboveGround = 8.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(ClampMin="0.0", UIMin="0.0", Units="Lumens"))
	float Intensity = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(ClampMin="0.0", UIMin="0.0", Units="m"))
	float SourceRadius = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(ClampMin="0.0", UIMin="0.0", Units="m"))
	float AttenuationRadius = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights")
	bool UseTemperatureForColor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(EditCondition="UseTemperatureForColor", ClampMin="1000.0", UIMin="1000.0", Units="K"))
	float ColorTemperatureKelvins = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(EditCondition="!UseTemperatureForColor"))
	FColor Color = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights")
	bool CastShadows = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cesium Streetlights", meta=(ToolTip="Draw a glow sprite on each streetlight, in addition to the light itself."))
	bool ShowSprite = false;
};
