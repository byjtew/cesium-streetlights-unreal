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
		meta=(ToolTip="Use the engine's own light culling threshold (r.MinScreenRadiusForLights).")
	)
	bool UseEngineMinScreenRadiusForLights = true;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="Streetlights smaller than this on screen are hidden. Lower shows them from further away.", EditCondition="!UseEngineMinScreenRadiusForLights", ClampMin="0.0001", UIMin="0.0001", UIMax="1.0")
	)
	double MinScreenRadiusForStreetlights = 0.02;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="How long a streetlight takes to appear.", ClampMin="0", UIMin="0", Units="s")
	)
	float FadeInDuration = 0.5f;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="How long a streetlight takes to disappear.", ClampMin="0", UIMin="0", Units="s")
	)
	float FadeOutDuration = 0.5f;

	UPROPERTY(
		Config, EditAnywhere, BlueprintReadOnly,
		Category="Cesium Streetlights",
		meta=(ToolTip="How much of its visible range a streetlight spends fading out. 0.2 is the last 20%.", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")
	)
	float FadeRange = 0.2f;
};
