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
}

void UCesiumStreetlightsBakeOptions::UpdateMapUrlLocation()
{
	FVector2D location;
	if (ReadMapUrl(MapUrl, location, MapUrlLocation))
	{
		MapUrlLocation = FString::Printf(TEXT("Latitude %.5f, longitude %.5f"), location.Y, location.X);
	}
}

void UCesiumStreetlightsBakeOptions::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	UpdateMapUrlLocation();
}

bool UCesiumStreetlightsBakeOptions::GetArea(FVector2D& out_origin, FBox2D& out_bounds, double& out_radius, FString& out_error) const
{
	if (AreaType == ECesiumStreetlightsBakeArea::BoundingBox)
	{
		if (West >= East || South >= North)
		{
			out_error = TEXT("The bounding box of the area needs its West below its East and its South below its North");
			return false;
		}
		out_bounds = FBox2D(FVector2D(West, South), FVector2D(East, North));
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
