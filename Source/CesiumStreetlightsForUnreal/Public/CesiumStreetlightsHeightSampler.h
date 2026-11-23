#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CesiumStreetlightsHeightSampler.generated.h"


/**
 * Provides the ground height under each streetlight. Only queried while baking in the editor.
 * Subclass in C++ or Blueprint to sample another terrain.
 */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced, CollapseCategories)
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsHeightSampler : public UObject
{
	GENERATED_BODY()

public:
	void Sample(const TArray<FVector2D>& LongitudeLatitude, TFunction<void(const TArray<FVector>&)> on_sampled);

	/**
	 * Must be called exactly once per SampleHeights, immediately or later.
	 * @param LongitudeLatitudeHeight [longitude, latitude, ground height in meters] of every position that could be sampled
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	void FinishSampling(const TArray<FVector>& LongitudeLatitudeHeight);

	/**
	 * To call instead of FinishSampling when no position could be sampled.
	 * @param Reason shown to the user, worded to follow "No streetlight baked: "
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	void FailSampling(const FString& Reason);

	const FString& GetFailureReason() const { return FailureReason; }

protected:
	/**
	 * @param LongitudeLatitude positions to sample (in degrees)
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Cesium Streetlights")
	void SampleHeights(const TArray<FVector2D>& LongitudeLatitude);

private:
	TFunction<void(const TArray<FVector>&)> OnSampled;
	FString                                 FailureReason;
};

UCLASS(DisplayName = "Cesium Tileset")
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsTilesetHeightSampler : public UCesiumStreetlightsHeightSampler
{
	GENERATED_BODY()

public:
	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="The Cesium tileset actor that will be sampled to obtain correct altitudes.")
	)
	TSoftObjectPtr<class ACesium3DTileset> Tileset;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Tiles the tileset may load at once while sampling, when higher than what the tileset is set to. Too many at once and the tile server refuses connections: the streetlights whose tile failed to load are then left out.", ClampMin="1", UIMin="1")
	)
	int32 SimultaneousTileLoads = 100;

protected:
	virtual void SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude) override;
};
