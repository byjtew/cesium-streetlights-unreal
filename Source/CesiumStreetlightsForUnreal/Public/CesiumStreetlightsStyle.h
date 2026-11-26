#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StreetlightStyleConfiguration.h"
#include "CesiumStreetlightsStyle.generated.h"


/**
 * How streetlights look, with an optional look of its own for each road class.
 */
UCLASS(BlueprintType)
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	const FStreetlightStyleConfiguration& GetStyle(FName road_class) const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Look of any road class not listed below.")
	)
	FStreetlightStyleConfiguration Default;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="A look of its own for a road class, such as motorway or footway.")
	)
	TMap<FName, FStreetlightStyleConfiguration> RoadClasses;
};
