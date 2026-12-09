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

	/**
	 * To call before FinishSampling or FailSampling when positions were left out for a reason that may pass,
	 * such as a server that limits its requests. The baker then asks for them again, later.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	void ExpectFailuresToPass();

	const FString& GetFailureReason() const { return FailureReason; }
	bool           AreFailuresExpectedToPass() const { return FailuresAreExpectedToPass; }

protected:
	/**
	 * @param LongitudeLatitude positions to sample (in degrees)
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Cesium Streetlights")
	void SampleHeights(const TArray<FVector2D>& LongitudeLatitude);

private:
	TFunction<void(const TArray<FVector>&)> OnSampled;
	FString                                 FailureReason;
	bool                                    FailuresAreExpectedToPass = false;
};

UCLASS(DisplayName = "Cesium Tileset")
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsTilesetHeightSampler : public UCesiumStreetlightsHeightSampler
{
	GENERATED_BODY()

public:
	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Tileset to read ground heights from.")
	)
	TSoftObjectPtr<class ACesium3DTileset> Tileset;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Tiles loaded at once while baking. Higher is faster, but a weak connection may drop some.", ClampMin="1", UIMin="1")
	)
	int32 SimultaneousTileLoads = 100;

protected:
	virtual void SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude) override;
};

/**
 * Puts the ground at the same height everywhere. Instant and needs no terrain: enough for flat areas.
 */
UCLASS(DisplayName = "Constant Height")
class CESIUMSTREETLIGHTSFORUNREAL_API UCesiumStreetlightsConstantHeightSampler : public UCesiumStreetlightsHeightSampler
{
	GENERATED_BODY()

public:
	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Ground height, as Cesium shows it for a location (not altitude above sea level).", Units="m")
	)
	double Height = 0.0;

protected:
	virtual void SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude) override;
};
