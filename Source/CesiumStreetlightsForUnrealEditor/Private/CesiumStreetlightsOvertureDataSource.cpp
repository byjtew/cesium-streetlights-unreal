#include "CesiumStreetlightsOvertureDataSource.h"

#include "CesiumStreetlightsForUnreal.h"
#include "Misc/ScopeExit.h"
#include "Misc/ScopedSlowTask.h"
#include "Serialization/MemoryReader.h"


#if WITH_CESIUM_STREETLIGHTS_OVERTURE
// Implemented in Rust, see Source/ThirdParty/CesiumStreetlightsOverture
extern "C"
{
	bool csl_overture_read_roads(double west, double south, double east, double north, bool (*progress)(float, void*), void* user_data, uint8** out_data, size_t* out_length, char* error, size_t error_capacity);
	void csl_overture_free(uint8* data, size_t length);
}


#endif


bool UCesiumStreetlightsOvertureDataSource::ReadRoads_Implementation(const FBox2D& LongitudeLatitudeBounds, TArray<FCesiumStreetlightsRoad>& OutRoads)
{
#if WITH_CESIUM_STREETLIGHTS_OVERTURE
	struct FProgress
	{
		FScopedSlowTask SlowTask{1.0f, FText::FromString(TEXT("Downloading roads from Overture"))};
		float           Done = 0.0f;
	};
	FProgress progress;
	const auto report_progress = [](float done, void* user_data)
	{
		FProgress& reported = *static_cast<FProgress*>(user_data);
		reported.SlowTask.EnterProgressFrame(FMath::Max(done - reported.Done, 0.0f));
		reported.Done = FMath::Max(done, reported.Done);
		return not reported.SlowTask.ShouldCancel();
	};

	uint8* data   = nullptr;
	size_t length = 0;
	char   error[512];
	if (not csl_overture_read_roads(LongitudeLatitudeBounds.Min.X, LongitudeLatitudeBounds.Min.Y, LongitudeLatitudeBounds.Max.X, LongitudeLatitudeBounds.Max.Y, report_progress, &progress, &data, &length, error, sizeof(error)))
	{
		UE_LOG(
			LogCesiumStreetlights,
			Error,
			TEXT("Could not download roads from Overture: %s"),
			UTF8_TO_TCHAR(error)
		);
		return false;
	}
	ON_SCOPE_EXIT
	{
		csl_overture_free(data, length);
	};

	// Laid out as described by `serialize` in the Rust library
	FMemoryReaderView reader(MakeArrayView(data, static_cast<int64>(length)));
	uint32            roads_count = 0;
	reader << roads_count;
	for (uint32 i = 0; i < roads_count && not reader.IsError(); ++i)
	{
		uint16 class_length = 0;
		reader << class_length;
		TArray<ANSICHAR> road_class;
		road_class.SetNumUninitialized(class_length);
		reader.Serialize(road_class.GetData(), class_length);

		uint32 points_count = 0;
		reader << points_count;
		if (reader.IsError() || static_cast<int64>(points_count) * 2 * static_cast<int64>(sizeof(double)) > reader.TotalSize() - reader.Tell())
		{
			break;
		}

		FCesiumStreetlightsRoad& road = OutRoads.AddDefaulted_GetRef();
		// Converted with its length, as the conversion of a string that is not null terminated is not either
		const FUTF8ToTCHAR road_class_characters(road_class.GetData(), class_length);
		road.Class = FName(road_class_characters.Length(), road_class_characters.Get());
		road.LongitudeLatitude.SetNumUninitialized(points_count);
		for (FVector2D& point : road.LongitudeLatitude)
		{
			reader << point.X << point.Y;
		}
	}

	return not reader.IsError();
#else
	UE_LOG(LogCesiumStreetlights, Error, TEXT("The Overture data source is not built for this platform"));
	return false;
#endif
}
