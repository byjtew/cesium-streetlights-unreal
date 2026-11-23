#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CesiumStreetlightsBakedData.generated.h"


USTRUCT(BlueprintType)
struct CESIUMSTREETLIGHTSFORUNREAL_API FCesiumStreetlightsBakingSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights", meta=(ToolTip="Road classes (Overture `class` values, which mirror OSM `highway` values) and whether they receive streetlights. A class that is not listed receives none."))
	TMap<FName, bool> RoadClasses = {
		{TEXT("motorway"), true},
		{TEXT("motorway_link"), true},
		{TEXT("trunk"), true},
		{TEXT("trunk_link"), true},
		{TEXT("primary"), true},
		{TEXT("primary_link"), true},
		{TEXT("secondary"), true},
		{TEXT("secondary_link"), true},
		{TEXT("tertiary"), true},
		{TEXT("tertiary_link"), true},
		{TEXT("residential"), true},
		{TEXT("living_street"), false},
		{TEXT("unclassified"), false},
		{TEXT("service"), false},
		{TEXT("pedestrian"), false},
		{TEXT("footway"), false},
		{TEXT("cycleway"), false},
		{TEXT("path"), false},
		{TEXT("steps"), false},
		{TEXT("track"), false},
		{TEXT("bridleway"), false},
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights", meta=(ToolTip="Minimum distance between two streetlights. Twice the attenuation radius of the style keeps their lights from overlapping.", ClampMin="1.0", UIMin="1.0", Units="m"))
	double Spacing = 85.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cesium Streetlights", meta=(ToolTip="Streetlights are grouped in square cells of this size. A cell only costs something while a view can see it.", ClampMin="50.0", UIMin="50.0", Units="m"))
	double CellSize = 500.0;
};

/**
 * The streetlights placed by a bake. Independent of the level and of its georeference, so that an asset of this
 * class can be shared by volumes of several levels.
 */
UCLASS(BlueprintType)
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsBakedData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, Category = "Cesium Streetlights")
	FCesiumStreetlightsBakingSettings BakingSettings;

	UPROPERTY(VisibleAnywhere, Category = "Cesium Streetlights")
	FVector OriginEarthCenteredEarthFixed = FVector::ZeroVector;

	/**
	 * [longitude, latitude] (in degrees) that contain the baked area. Not valid for data baked before areas were kept.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cesium Streetlights")
	FBox2D AreaBounds = FBox2D(ForceInit);

	/**
	 * When positive, the baked area is the disc of this radius (in meters) around the center of AreaBounds,
	 * rather than the whole of AreaBounds
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cesium Streetlights")
	double AreaRadius = 0.0;

	/**
	 * Positions of the ground under the streetlights in meters, relative to OriginEarthCenteredEarthFixed
	 */
	UPROPERTY()
	TArray<FVector3f> StreetlightOffsets;

	/**
	 * Road classes of the baked streetlights, indexed by StreetlightRoadClasses
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cesium Streetlights")
	TArray<FName> RoadClasses;

	/**
	 * Index in RoadClasses of the road each streetlight stands on, parallel to StreetlightOffsets
	 */
	UPROPERTY()
	TArray<uint8> StreetlightRoadClasses;
};
