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
		meta=(ToolTip="Look of the streetlights of every road class that has no look of its own.")
	)
	FStreetlightStyleConfiguration Default;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Look of the streetlights of specific road classes (Overture `class` values, which mirror OSM `highway` values).")
	)
	TMap<FName, FStreetlightStyleConfiguration> RoadClasses;
};
