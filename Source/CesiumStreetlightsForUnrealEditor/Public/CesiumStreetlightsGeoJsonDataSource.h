#pragma once

#include "CoreMinimal.h"
#include "CesiumStreetlightsDataSource.h"
#include "CesiumStreetlightsGeoJsonDataSource.generated.h"


/**
 * Reads the LineString and MultiLineString features of a GeoJSON FeatureCollection, as exported from Overture
 * (road class in the `class` property, tunnels in `road_flags`) or from OpenStreetMap (`highway` and `tunnel`).
 * The whole file is parsed in memory, so prefer extracts of a district rather than of a whole city.
 */
UCLASS(DisplayName = "GeoJSON File")
class CESIUMSTREETLIGHTSFORUNREALEDITOR_API UCesiumStreetlightsGeoJsonDataSource : public UCesiumStreetlightsDataSource
{
	GENERATED_BODY()

public:
	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(FilePathFilter="GeoJSON (*.geojson;*.json)|*.geojson;*.json")
	)
	FFilePath File;

protected:
	virtual bool ReadRoads_Implementation(const FBox2D& LongitudeLatitudeBounds, TArray<FCesiumStreetlightsRoad>& OutRoads) override;
};
