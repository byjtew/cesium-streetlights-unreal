#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CesiumStreetlightsSettings.generated.h"


UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Cesium Streetlights"))
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	double GetMinScreenRadius() const;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="Cull streetlights with the engine's light threshold (r.MinScreenRadiusForLights) instead of MinScreenRadiusForStreetlights.")
	)
	bool UseEngineMinScreenRadiusForLights = true;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="A streetlight is not rendered when its attenuation radius covers less than this fraction of half the view width. Zooming in (a narrower field of view) therefore reveals distant streetlights.", EditCondition="!UseEngineMinScreenRadiusForLights", ClampMin="0.0001", UIMin="0.0001", UIMax="1.0")
	)
	double MinScreenRadiusForStreetlights = 0.02;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="Time a streetlight takes to fade in when it comes into view.", ClampMin="0", UIMin="0", Units="s")
	)
	float FadeInDuration = 0.5f;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="Time a streetlight takes to fade out when it goes out of view.", ClampMin="0", UIMin="0", Units="s")
	)
	float FadeOutDuration = 0.5f;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="Fraction of the visible range over which a streetlight fades with distance, before disappearing.", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")
	)
	float FadeRange = 0.2f;
};
