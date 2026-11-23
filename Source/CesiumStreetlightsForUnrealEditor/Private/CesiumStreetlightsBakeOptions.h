#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CesiumStreetlightsBakedData.h"
#include "CesiumStreetlightsBakeOptions.generated.h"


class UCesiumStreetlightsDataSource;
class UCesiumStreetlightsHeightSampler;

UENUM()
enum class ECesiumStreetlightsBakeArea : uint8
{
	Coordinates UMETA(ToolTip="A radius around a longitude and a latitude."),
	MapUrl UMETA(DisplayName="Overture or OpenStreetMap URL", ToolTip="A radius around the location of a link copied from the Overture Maps Explorer (explore.overturemaps.org) or from OpenStreetMap (openstreetmap.org)."),
	BoundingBox UMETA(ToolTip="Everything between two longitudes and two latitudes.")
};

/**
 * What the streetlights baker bakes, where and into which asset. Remembered between editor sessions, apart from
 * the data source and the height sampler.
 */
UCLASS(Config=EditorPerProjectUserSettings)
class UCesiumStreetlightsBakeOptions : public UObject
{
	GENERATED_BODY()

public:
	UCesiumStreetlightsBakeOptions();

	UPROPERTY(Config, EditAnywhere, Category="Output", meta=(ToolTip="Asset filled by the bake, to assign to the CesiumStreetlightsVolume of any level. Left empty, baking creates one next to the level."))
	TSoftObjectPtr<UCesiumStreetlightsBakedData> BakedData;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="How the baked area is given."))
	ECesiumStreetlightsBakeArea AreaType = ECesiumStreetlightsBakeArea::Coordinates;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="Center of the baked area.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::Coordinates", EditConditionHides, ClampMin="-180.0", ClampMax="180.0", Units="deg"))
	double Longitude = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="Center of the baked area.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::Coordinates", EditConditionHides, ClampMin="-90.0", ClampMax="90.0", Units="deg"))
	double Latitude = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(DisplayName="URL", ToolTip="Link to a location copied from the address bar of the Overture Maps Explorer (explore.overturemaps.org) or of OpenStreetMap (openstreetmap.org). It becomes the center of the baked area.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::MapUrl", EditConditionHides))
	FString MapUrl;

	UPROPERTY(VisibleAnywhere, Transient, Category="Area", meta=(DisplayName="Location of the URL", ToolTip="Latitude and longitude read from the URL, or what is wrong with it.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::MapUrl", EditConditionHides))
	FString MapUrlLocation;

	void UpdateMapUrlLocation();
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="Streetlights are placed within this distance of the center.", EditCondition="AreaType != ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="0.0", UIMin="0.0", Units="m"))
	double Radius = 500.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="-180.0", ClampMax="180.0", Units="deg"))
	double West = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="-90.0", ClampMax="90.0", Units="deg"))
	double South = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="-180.0", ClampMax="180.0", Units="deg"))
	double East = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="-90.0", ClampMax="90.0", Units="deg"))
	double North = 0.0;

	/**
	 * @param out_origin [longitude, latitude] (in degrees) of the center of the area
	 * @param out_bounds [longitude, latitude] (in degrees) that contain the area
	 * @param out_radius distance from the origin (in meters) beyond which the bounds are not part of the area
	 * @return false, with the reason in out_error, if the area is not given properly
	 */
	bool GetArea(FVector2D& out_origin, FBox2D& out_bounds, double& out_radius, FString& out_error) const;

	UPROPERTY(EditAnywhere, Instanced, Category="Input")
	TObjectPtr<UCesiumStreetlightsDataSource> DataSource;

	UPROPERTY(EditAnywhere, Instanced, Category="Input")
	TObjectPtr<UCesiumStreetlightsHeightSampler> HeightSampler;

	UPROPERTY(Config, EditAnywhere, Category="Settings", meta=(ShowOnlyInnerProperties))
	FCesiumStreetlightsBakingSettings Settings;
};
