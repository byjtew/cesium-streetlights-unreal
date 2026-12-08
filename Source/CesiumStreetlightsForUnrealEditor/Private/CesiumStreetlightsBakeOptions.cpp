#include "CesiumStreetlightsBakeOptions.h"

#include "CesiumStreetlightsBaker.h"
#include "CesiumStreetlightsHeightSampler.h"
#include "Internationalization/Regex.h"


UCesiumStreetlightsBakeOptions::UCesiumStreetlightsBakeOptions()
{
	HeightSampler = CreateDefaultSubobject<UCesiumStreetlightsTilesetHeightSampler>(TEXT("HeightSampler"));
}

namespace
{
	/**
	 * @param out_location [longitude, latitude] (in degrees)
	 * @return false, with the reason in out_error, if the URL is not a location of the Overture Maps Explorer or of OpenStreetMap
	 */
	bool ReadMapUrl(const FString& url, FVector2D& out_location, FString& out_error)
	{
		if (url.IsEmpty())
		{
			out_error = TEXT("Paste a link from explore.overturemaps.org or openstreetmap.org");
			return false;
		}
		if (not url.Contains(TEXT("explore.overturemaps.org")) && not url.Contains(TEXT("openstreetmap.org")))
		{
			out_error = TEXT("Not a link from explore.overturemaps.org or openstreetmap.org");
			return false;
		}

		// Both sites end their links with #zoom/latitude/longitude, OpenStreetMap after "map="
		FRegexMatcher location(FRegexPattern(TEXT("#(?:map=)?[0-9.]+/(-?[0-9.]+)/(-?[0-9.]+)")), url);
		if (not location.FindNext())
		{
			out_error = TEXT("The link has no location: it should end like #15.5/47.3769/8.5417");
			return false;
		}
		out_location = FVector2D(FCString::Atod(*location.GetCaptureGroup(2)), FCString::Atod(*location.GetCaptureGroup(1)));
		if (FMath::Abs(out_location.X) > 180.0 || FMath::Abs(out_location.Y) > 90.0)
		{
			out_error = TEXT("The location of the link is not on Earth");
			return false;
		}
		return true;
	}

	/**
	 * @param out_bounds [longitude, latitude] (in degrees)
	 * @return false, with the reason in out_error, if the text is not west,south,east,north in degrees
	 */
	bool ReadBoundingBox(const FString& text, FBox2D& out_bounds, FString& out_error)
	{
		TArray<FString> values;
		text.ParseIntoArray(values, TEXT(","));
		if (values.Num() != 4)
		{
			out_error = TEXT("Four numbers separated by commas are expected: west,south,east,north");
			return false;
		}

		double numbers[4];
		for (int32 i = 0; i < 4; ++i)
		{
			values[i].TrimStartAndEndInline();
			if (not values[i].IsNumeric())
			{
				out_error = FString::Printf(TEXT("'%s' is not a number"), *values[i]);
				return false;
			}
			numbers[i] = FCString::Atod(*values[i]);
		}

		const double west = numbers[0], south = numbers[1], east = numbers[2], north = numbers[3];
		if (FMath::Abs(west) > 180.0 || FMath::Abs(east) > 180.0 || FMath::Abs(south) > 90.0 || FMath::Abs(north) > 90.0)
		{
			out_error = TEXT("Not degrees of longitude and latitude (WGS 84): longitudes go from -180 to 180 and latitudes from -90 to 90");
			return false;
		}
		if (west >= east || south >= north)
		{
			out_error = TEXT("The order is west,south,east,north: the west must be below the east and the south below the north");
			return false;
		}

		out_bounds = FBox2D(FVector2D(west, south), FVector2D(east, north));
		return true;
	}
}

void UCesiumStreetlightsBakeOptions::UpdateAreaFeedback()
{
	FVector2D location;
	if (ReadMapUrl(MapUrl, location, MapUrlLocation))
	{
		MapUrlLocation = FString::Printf(TEXT("Latitude %.5f, longitude %.5f"), location.Y, location.X);
	}

	FBox2D bounds;
	if (ReadBoundingBox(BoundingBox, bounds, BoundingBoxBounds))
	{
		const FVector2D size = bounds.GetSize() / cesium_streetlights_baker::DegreesPerMeter(bounds.GetCenter().Y) / 1000.0;
		BoundingBoxBounds     = FString::Printf(
			TEXT("Longitude %.5f to %.5f, latitude %.5f to %.5f (%.1f km by %.1f km)"),
			bounds.Min.X, bounds.Max.X, bounds.Min.Y, bounds.Max.Y, size.X, size.Y
		);
	}
}

void UCesiumStreetlightsBakeOptions::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	UpdateAreaFeedback();
}

bool UCesiumStreetlightsBakeOptions::GetArea(FVector2D& out_origin, FBox2D& out_bounds, double& out_radius, FString& out_error) const
{
	if (AreaType == ECesiumStreetlightsBakeArea::BoundingBox)
	{
		if (not ReadBoundingBox(BoundingBox, out_bounds, out_error))
		{
			out_error = TEXT("Bounding box of the area: ") + out_error;
			return false;
		}
		out_origin = out_bounds.GetCenter();
		out_radius = TNumericLimits<double>::Max();
		return true;
	}

	out_origin = FVector2D(Longitude, Latitude);
	if (AreaType == ECesiumStreetlightsBakeArea::MapUrl)
	{
		if (not ReadMapUrl(MapUrl, out_origin, out_error))
		{
			out_error = TEXT("URL of the area: ") + out_error;
			return false;
		}
	}

	const FVector2D extent = cesium_streetlights_baker::DegreesPerMeter(out_origin.Y) * Radius;
	out_bounds             = FBox2D(out_origin - extent, out_origin + extent);
	out_radius             = Radius;
	return true;
}
