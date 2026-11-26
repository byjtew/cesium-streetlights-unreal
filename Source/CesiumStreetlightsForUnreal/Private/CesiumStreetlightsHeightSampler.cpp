#include "CesiumStreetlightsHeightSampler.h"

#include "Cesium3DTileset.h"
#include "CesiumStreetlightsForUnreal.h"


void UCesiumStreetlightsHeightSampler::Sample(const TArray<FVector2D>& LongitudeLatitude, TFunction<void(const TArray<FVector>&)> on_sampled)
{
	OnSampled = MoveTemp(on_sampled);
	FailureReason.Reset();
	SampleHeights(LongitudeLatitude);
}

void UCesiumStreetlightsHeightSampler::FinishSampling(const TArray<FVector>& LongitudeLatitudeHeight)
{
	// Moved out first: the callback may start the next Sample
	TFunction<void(const TArray<FVector>&)> on_sampled = MoveTemp(OnSampled);
	OnSampled                                          = nullptr;
	if (on_sampled)
	{
		on_sampled(LongitudeLatitudeHeight);
	}
}

void UCesiumStreetlightsHeightSampler::FailSampling(const FString& Reason)
{
	UE_LOG(LogCesiumStreetlights, Warning, TEXT("Height sampling failed: %s"), *Reason);
	FailureReason = Reason;
	FinishSampling({});
}

void UCesiumStreetlightsHeightSampler::SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude)
{
	FailSampling(TEXT("the Height Sampler does not sample heights"));
}

void UCesiumStreetlightsTilesetHeightSampler::SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude)
{
	ACesium3DTileset* tileset = Tileset.Get();
	if (not tileset)
	{
		FailSampling(TEXT("no Cesium tileset is chosen in the Height Sampler"));
		return;
	}

	TArray<FVector> positions;
	positions.Reserve(LongitudeLatitude.Num());
	for (const FVector2D& position : LongitudeLatitude)
	{
		positions.Emplace(position.X, position.Y, 0.0);
	}

	const int32 tileset_simultaneous_tile_loads = tileset->MaximumSimultaneousTileLoads;
	tileset->MaximumSimultaneousTileLoads       = FMath::Max(tileset_simultaneous_tile_loads, SimultaneousTileLoads);

	tileset->SampleHeightMostDetailed(
		positions,
		FCesiumSampleHeightMostDetailedCallback::CreateWeakLambda(
			this,
			[this, tileset_simultaneous_tile_loads](ACesium3DTileset* sampled_tileset, const TArray<FCesiumSampleHeightResult>& results, const TArray<FString>& warnings)
			{
				if (sampled_tileset)
				{
					sampled_tileset->MaximumSimultaneousTileLoads = tileset_simultaneous_tile_loads;
				}

				for (const FString& warning : warnings)
				{
					UE_LOG(LogCesiumStreetlights, Warning, TEXT("Height sampling: %s"), *warning);
				}

				TArray<FVector> sampled;
				sampled.Reserve(results.Num());
				for (const FCesiumSampleHeightResult& result : results)
				{
					if (result.SampleSuccess)
					{
						sampled.Add(result.LongitudeLatitudeHeight);
					}
				}
				if (sampled.IsEmpty() && not warnings.IsEmpty())
				{
					FailSampling(FString::Printf(TEXT("the Cesium tileset could not be sampled (%s)"), *warnings[0]));
					return;
				}
				FinishSampling(sampled);
			}
		)
	);
}

void UCesiumStreetlightsConstantHeightSampler::SampleHeights_Implementation(const TArray<FVector2D>& LongitudeLatitude)
{
	TArray<FVector> sampled;
	sampled.Reserve(LongitudeLatitude.Num());
	for (const FVector2D& position : LongitudeLatitude)
	{
		sampled.Emplace(position.X, position.Y, Height);
	}
	FinishSampling(sampled);
}
