#include "CesiumStreetlightsHeightSampler.h"

#include "Cesium3DTileset.h"
#include "CesiumStreetlightsForUnreal.h"


void UCesiumStreetlightsHeightSampler::Sample(const TArray<FVector2D>& LongitudeLatitude, TFunction<void(const TArray<FVector>&)> on_sampled)
{
	OnSampled = MoveTemp(on_sampled);
	FailureReason.Reset();
	FailuresAreExpectedToPass = false;
	SampleHeights(LongitudeLatitude);
}

void UCesiumStreetlightsHeightSampler::ExpectFailuresToPass()
{
	FailuresAreExpectedToPass = true;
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
			[this, tileset_simultaneous_tile_loads, LongitudeLatitude](ACesium3DTileset* sampled_tileset, const TArray<FCesiumSampleHeightResult>& results, const TArray<FString>& warnings)
			{
				if (sampled_tileset)
				{
					sampled_tileset->MaximumSimultaneousTileLoads = tileset_simultaneous_tile_loads;
				}

				// Cesium warns once per tile that failed to load, and of nothing else
				TMap<FString, int32> warning_counts;
				for (const FString& warning : warnings)
				{
					++warning_counts.FindOrAdd(warning);
				}
				for (const TPair<FString, int32>& warning : warning_counts)
				{
					UE_LOG(LogCesiumStreetlights, Warning, TEXT("Height sampling: %s (%d times)"), *warning.Key, warning.Value);
				}
				if (not warnings.IsEmpty())
				{
					ExpectFailuresToPass();
				}

				TArray<FVector> sampled;
				sampled.Reserve(results.Num());
				// Results come in the order of the positions. Theirs went through radians, which does not give back the same degrees.
				for (int32 i = 0; i < results.Num() && i < LongitudeLatitude.Num(); ++i)
				{
					if (results[i].SampleSuccess)
					{
						sampled.Emplace(LongitudeLatitude[i].X, LongitudeLatitude[i].Y, results[i].LongitudeLatitudeHeight.Z);
					}
				}
				if (sampled.Num() < LongitudeLatitude.Num())
				{
					UE_LOG(
						LogCesiumStreetlights,
						Warning,
						TEXT("Height sampling: %d of %d positions got no height. Either tiles of the tileset failed to load, which LogCesium and LogHttp then report, or it has no surface there"),
						LongitudeLatitude.Num() - sampled.Num(),
						LongitudeLatitude.Num()
					);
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
