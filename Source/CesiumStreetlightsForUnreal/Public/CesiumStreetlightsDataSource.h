#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CesiumStreetlightsDataSource.generated.h"


USTRUCT(BlueprintType)
struct CESIUMSTREETLIGHTSFORUNREAL_API FCesiumStreetlightsRoad
{
	GENERATED_BODY()

	/**
	 * Overture `class` vocabulary, which mirrors OSM `highway` values (motorway, residential, ...)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights")
	FName Class;

	/**
	 * Polyline vertices as [longitude, latitude] (in degrees)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights")
	TArray<FVector2D> LongitudeLatitude;

	/**
	 * Roads in a tunnel receive no streetlight
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights")
	bool IsTunnel = false;
};

/**
 * Provides the roads along which streetlights are placed. Only queried while baking in the editor.
 * Subclass in C++ or Blueprint to read another format.
 */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced, CollapseCategories)
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsDataSource : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * @param LongitudeLatitudeBounds area of interest (in degrees); roads outside of it may be omitted
	 * @return false if the source could not be read
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Cesium Streetlights")
	bool ReadRoads(const FBox2D& LongitudeLatitudeBounds, TArray<FCesiumStreetlightsRoad>& OutRoads);
};
