#include "CesiumStreetlightsBaker.h"
#include "CesiumStreetlightsGeoJsonDataSource.h"
#include "CesiumStreetlightsOvertureDataSource.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCesiumStreetlightsBakerTest,
	"CesiumStreetlights.Baker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FCesiumStreetlightsBakerTest::RunTest(const FString& Parameters)
{
	const FVector2D origin(8.54, 47.37);
	const FVector2D road_end = origin + FVector2D(cesium_streetlights_baker::DegreesPerMeter(origin.Y).X * 1005.0, 0.0);

	const FBox2D everywhere(FVector2D(-180.0, -90.0), FVector2D(180.0, 90.0));

	FCesiumStreetlightsRoad road;
	road.Class             = TEXT("residential");
	road.LongitudeLatitude = {origin, road_end};

	TestEqual(
		TEXT("one streetlight per spacing"),
		cesium_streetlights_baker::PlaceStreetlights({road}, origin, 100.0, 5000.0, everywhere).LongitudeLatitude.Num(),
		11
	);
	TestEqual(
		TEXT("a streetlight keeps the class of its road"),
		cesium_streetlights_baker::PlaceStreetlights({road}, origin, 100.0, 5000.0, everywhere).RoadClasses[0],
		FName(TEXT("residential"))
	);
	TestEqual(
		TEXT("overlapping roads do not double the streetlights"),
		cesium_streetlights_baker::PlaceStreetlights({road, road}, origin, 100.0, 5000.0, everywhere).LongitudeLatitude.Num(),
		11
	);
	TestEqual(
		TEXT("streetlights outside of the radius are skipped"),
		cesium_streetlights_baker::PlaceStreetlights({road}, origin, 100.0, 550.0, everywhere).LongitudeLatitude.Num(),
		6
	);

	TestEqual(
		TEXT("streetlights out of the bounds are skipped"),
		cesium_streetlights_baker::PlaceStreetlights({road}, origin, 100.0, 5000.0, FBox2D(origin - FVector2D(1.0), FVector2D((origin.X + road_end.X) / 2, origin.Y + 1.0))).LongitudeLatitude.Num(),
		6
	);

	const FString geojson_filepath = FPaths::ProjectIntermediateDir() / TEXT("CesiumStreetlightsBakerTest.geojson");
	FFileHelper::SaveStringToFile(
		FString::Printf(
			TEXT(R"({"type":"FeatureCollection","features":[)"
				R"({"type":"Feature","properties":{"class":"residential"},"geometry":{"type":"LineString","coordinates":[[%f,%f],[%f,%f]]}},)"
				R"({"type":"Feature","properties":{"class":"primary"},"geometry":{"type":"LineString","coordinates":[[0,0],[1,1]]}},)"
				R"({"type":"Feature","properties":{"highway":"secondary","tunnel":"yes"},"geometry":{"type":"LineString","coordinates":[[%f,%f],[%f,%f]]}},)"
				R"({"type":"Feature","properties":{},"geometry":{"type":"Point","coordinates":[%f,%f]}},)"
				R"({"type":"Feature","properties":{},"geometry":null})"
				R"(]})"),
			origin.X, origin.Y, road_end.X, road_end.Y,
			origin.X, origin.Y, road_end.X, road_end.Y,
			origin.X, origin.Y
		),
		*geojson_filepath
	);

	UCesiumStreetlightsGeoJsonDataSource* data_source = NewObject<UCesiumStreetlightsGeoJsonDataSource>();
	data_source->File.FilePath                        = geojson_filepath;

	TArray<FCesiumStreetlightsRoad> roads;
	TestTrue(TEXT("GeoJSON is read"), data_source->ReadRoads(FBox2D(origin - FVector2D(0.1), origin + FVector2D(0.1)), roads));
	if (TestEqual(TEXT("only the lines inside the bounds are kept"), roads.Num(), 2))
	{
		TestEqual(TEXT("Overture road class"), roads[0].Class, FName(TEXT("residential")));
		TestEqual(TEXT("road vertices"), roads[0].LongitudeLatitude.Num(), 2);
		TestFalse(TEXT("open road"), roads[0].IsTunnel);
		TestEqual(TEXT("OpenStreetMap road class"), roads[1].Class, FName(TEXT("secondary")));
		TestTrue(TEXT("tunnel"), roads[1].IsTunnel);
	}

	data_source->File.FilePath = geojson_filepath + TEXT(".missing");
	AddExpectedError(TEXT("Could not read GeoJSON file"));
	TestFalse(TEXT("missing file is reported"), data_source->ReadRoads(FBox2D(origin, origin), roads));

	return true;
}

// Needs the network
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCesiumStreetlightsOvertureDownloadTest,
	"CesiumStreetlights.OvertureDownload",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter
)

bool FCesiumStreetlightsOvertureDownloadTest::RunTest(const FString& Parameters)
{
	const FBox2D center_of_zurich(FVector2D(8.53, 47.37), FVector2D(8.55, 47.38));

	TArray<FCesiumStreetlightsRoad> roads;
	TestTrue(TEXT("roads are downloaded"), NewObject<UCesiumStreetlightsOvertureDataSource>()->ReadRoads(center_of_zurich, roads));
	TestTrue(TEXT("there are many roads in the center of Zurich"), roads.Num() > 100);
	TestTrue(TEXT("some are residential"), roads.ContainsByPredicate([](const FCesiumStreetlightsRoad& road) { return road.Class == TEXT("residential"); }));
	TestTrue(
		TEXT("roads are in or around the area"),
		roads.ContainsByPredicate([&](const FCesiumStreetlightsRoad& road) { return road.LongitudeLatitude.Num() >= 2 && center_of_zurich.IsInside(road.LongitudeLatitude[0]); })
	);

	return true;
}

#endif
