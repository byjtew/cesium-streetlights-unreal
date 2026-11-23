#include "CesiumStreetlightsGeoJsonDataSource.h"

#include "CesiumStreetlightsForUnreal.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"


namespace
{
	void AddRoadIfInBounds(
		const TArray<TSharedPtr<FJsonValue>>& coordinates,
		FName                                 road_class,
		bool                                  is_tunnel,
		const FBox2D&                         bounds,
		TArray<FCesiumStreetlightsRoad>&      roads
	)
	{
		FCesiumStreetlightsRoad road;
		road.Class    = road_class;
		road.IsTunnel = is_tunnel;
		road.LongitudeLatitude.Reserve(coordinates.Num());
		for (const TSharedPtr<FJsonValue>& coordinate : coordinates)
		{
			const TArray<TSharedPtr<FJsonValue>>* longitude_latitude = nullptr;
			double                                longitude          = 0.0;
			double                                latitude           = 0.0;
			if (coordinate
				&& coordinate->TryGetArray(longitude_latitude)
				&& longitude_latitude->Num() >= 2
				&& (*longitude_latitude)[0]->TryGetNumber(longitude)
				&& (*longitude_latitude)[1]->TryGetNumber(latitude))
			{
				road.LongitudeLatitude.Emplace(longitude, latitude);
			}
		}

		if (road.LongitudeLatitude.Num() >= 2 && FBox2D(road.LongitudeLatitude).Intersect(bounds))
		{
			roads.Add(MoveTemp(road));
		}
	}

	bool IsTunnel(const FJsonObject& properties)
	{
		FString osm_tunnel;
		if (properties.TryGetStringField(TEXT("tunnel"), osm_tunnel))
		{
			return osm_tunnel != TEXT("no");
		}

		// Overture flags part of a road with `between`: only roads that are a tunnel from end to end are skipped
		const TArray<TSharedPtr<FJsonValue>>* overture_flags = nullptr;
		if (properties.TryGetArrayField(TEXT("road_flags"), overture_flags))
		{
			for (const TSharedPtr<FJsonValue>& flag_value : *overture_flags)
			{
				const TSharedPtr<FJsonObject>*        flag   = nullptr;
				const TArray<TSharedPtr<FJsonValue>>* values = nullptr;
				if (flag_value
					&& flag_value->TryGetObject(flag)
					&& not (*flag)->HasField(TEXT("between"))
					&& (*flag)->TryGetArrayField(TEXT("values"), values)
					&& values->ContainsByPredicate([](const TSharedPtr<FJsonValue>& value) { return value && value->AsString() == TEXT("is_tunnel"); }))
				{
					return true;
				}
			}
		}
		return false;
	}
}


bool UCesiumStreetlightsGeoJsonDataSource::ReadRoads_Implementation(const FBox2D& LongitudeLatitudeBounds, TArray<FCesiumStreetlightsRoad>& OutRoads)
{
	FString text;
	if (not FFileHelper::LoadFileToString(text, *File.FilePath))
	{
		UE_LOG(
			LogCesiumStreetlights,
			Error,
			TEXT("Could not read GeoJSON file '%s'"),
			*File.FilePath
		);
		return false;
	}

	TSharedPtr<FJsonObject>               root;
	const TArray<TSharedPtr<FJsonValue>>* features = nullptr;
	if (not FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(text), root)
		|| not root
		|| not root->TryGetArrayField(TEXT("features"), features))
	{
		UE_LOG(
			LogCesiumStreetlights,
			Error,
			TEXT("'%s' is not a GeoJSON FeatureCollection"),
			*File.FilePath
		);
		return false;
	}

	for (const TSharedPtr<FJsonValue>& feature_value : *features)
	{
		const TSharedPtr<FJsonObject>*        feature     = nullptr;
		const TSharedPtr<FJsonObject>*        geometry    = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* coordinates = nullptr;
		FString                               type;
		if (not feature_value
			|| not feature_value->TryGetObject(feature)
			|| not (*feature)->TryGetObjectField(TEXT("geometry"), geometry)
			|| not (*geometry)->TryGetStringField(TEXT("type"), type)
			|| not (*geometry)->TryGetArrayField(TEXT("coordinates"), coordinates))
		{
			continue;
		}

		FString                        road_class;
		bool                           is_tunnel  = false;
		const TSharedPtr<FJsonObject>* properties = nullptr;
		if ((*feature)->TryGetObjectField(TEXT("properties"), properties))
		{
			if (not (*properties)->TryGetStringField(TEXT("class"), road_class))
			{
				(*properties)->TryGetStringField(TEXT("highway"), road_class);
			}
			is_tunnel = IsTunnel(**properties);
		}

		if (type == TEXT("LineString"))
		{
			AddRoadIfInBounds(*coordinates, FName(road_class), is_tunnel, LongitudeLatitudeBounds, OutRoads);
		}
		else if (type == TEXT("MultiLineString"))
		{
			for (const TSharedPtr<FJsonValue>& line : *coordinates)
			{
				const TArray<TSharedPtr<FJsonValue>>* line_coordinates = nullptr;
				if (line && line->TryGetArray(line_coordinates))
				{
					AddRoadIfInBounds(*line_coordinates, FName(road_class), is_tunnel, LongitudeLatitudeBounds, OutRoads);
				}
			}
		}
	}

	return true;
}
