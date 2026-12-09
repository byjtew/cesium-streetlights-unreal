#pragma once

#include "CoreMinimal.h"
#include "CesiumStreetlightsDataSource.h"

class ACesiumStreetlightsVolume;
class UCesiumStreetlightsBakeOptions;

namespace cesium_streetlights_baker
{
	/**
	 * Opens the window that edits the bake options and bakes.
	 */
	void OpenWindow();

	/**
	 * Opens the window centered on the volume. Baking from it then also gives the baked data to the volume.
	 */
	void OpenWindowForVolume(ACesiumStreetlightsVolume* volume);

	/**
	 * Fills the baked data asset of the options, cancelling the bake in progress, if any.
	 */
	void Bake(const UCesiumStreetlightsBakeOptions& options);

	/**
	 * @return what keeps the options from being baked, or nothing if they can be
	 */
	FString GetBakeProblem(const UCesiumStreetlightsBakeOptions& options);
	void Cancel();
	bool IsBaking();

	/**
	 * @return how the last bake ended, empty before the first one and while one is in progress
	 */
	const FString& GetLastBakeResult();
	bool           DidLastBakeSucceed();

	/**
	 * @return [longitude, latitude] (in degrees) covered by one meter at the given latitude
	 */
	FVector2D DegreesPerMeter(double latitude);

	struct FPlacedStreetlights
	{
		/** [longitude, latitude] (in degrees) of each streetlight */
		TArray<FVector2D> LongitudeLatitude;

		/** Class of the road each streetlight stands on, parallel to LongitudeLatitude */
		TArray<FName> RoadClasses;
	};

	/**
	 * Walks along each road and places a streetlight wherever none is already closer than spacing_meters,
	 * skipping those out of the bounds or further than radius_meters from the origin.
	 * @param origin [longitude, latitude] (in degrees)
	 * @param bounds [longitude, latitude] (in degrees)
	 */
	FPlacedStreetlights PlaceStreetlights(
		const TArray<FCesiumStreetlightsRoad>& roads,
		const FVector2D&                       origin,
		double                                 spacing_meters,
		double                                 radius_meters,
		const FBox2D&                          bounds
	);
}
