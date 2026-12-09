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
	Coordinates UMETA(ToolTip="A circle around a longitude and latitude."),
	MapUrl UMETA(DisplayName="Overture or OpenStreetMap URL", ToolTip="A circle around the place a map link points to."),
	BoundingBox UMETA(DisplayName="CSV Bounding Box", ToolTip="A west,south,east,north rectangle in degrees.")
};

/**
 * What the streetlights baker bakes, where and into which asset. Remembered between editor sessions, apart from
 * the data source and the height sampler.
 */
UCLASS(BlueprintType, Config=EditorPerProjectUserSettings)
class UCesiumStreetlightsBakeOptions : public UObject
{
	GENERATED_BODY()

public:
	UCesiumStreetlightsBakeOptions();

	UPROPERTY(Config, EditAnywhere, Category="Output", meta=(DisplayName="Data to Overwrite", ToolTip="Asset the bake replaces. Leave empty to create a new one next to the level."))
	TSoftObjectPtr<UCesiumStreetlightsBakedData> BakedData;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="How to describe the area to bake."))
	ECesiumStreetlightsBakeArea AreaType = ECesiumStreetlightsBakeArea::Coordinates;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="Center of the area.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::Coordinates", EditConditionHides, ClampMin="-180.0", ClampMax="180.0", Units="deg"))
	double Longitude = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="Center of the area.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::Coordinates", EditConditionHides, ClampMin="-90.0", ClampMax="90.0", Units="deg"))
	double Latitude = 0.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(DisplayName="URL", ToolTip="Paste a link from explore.overturemaps.org or openstreetmap.org. It becomes the center.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::MapUrl", EditConditionHides))
	FString MapUrl;

	UPROPERTY(VisibleAnywhere, Transient, Category="Area", meta=(DisplayName="Location of the URL", ToolTip="Where the link points, or why it was not understood.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::MapUrl", EditConditionHides))
	FString MapUrlLocation;

	/** Refreshes what tells how the URL and the bounding box are understood. */
	void UpdateAreaFeedback();
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(ToolTip="How far from the center streetlights are placed.", EditCondition="AreaType != ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides, ClampMin="0.0", UIMin="0.0", Units="m"))
	double Radius = 500.0;

	UPROPERTY(Config, EditAnywhere, Category="Area", meta=(DisplayName="CSV Bounding Box", ToolTip="west,south,east,north in degrees (WGS 84), as the CSV of boundingbox.klokantech.com. Example: -105.12,39.60,-104.85,39.82", EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides))
	FString BoundingBox;

	UPROPERTY(VisibleAnywhere, Transient, Category="Area", meta=(DisplayName="Bounds of the Bounding Box", ToolTip="The box as understood, or why it was not.", EditCondition="AreaType == ECesiumStreetlightsBakeArea::BoundingBox", EditConditionHides))
	FString BoundingBoxBounds;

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
