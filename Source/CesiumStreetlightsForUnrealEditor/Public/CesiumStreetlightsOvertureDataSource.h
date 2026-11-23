#pragma once

#include "CoreMinimal.h"
#include "CesiumStreetlightsDataSource.h"
#include "CesiumStreetlightsOvertureDataSource.generated.h"


/**
 * Downloads the roads of the area from the latest release of Overture Maps (https://overturemaps.org).
 * Only the part of the release that covers the area is fetched. Tunnels are left out.
 */
UCLASS(DisplayName = "Overture Maps (download)")
class CESIUMSTREETLIGHTSFORUNREALEDITOR_API UCesiumStreetlightsOvertureDataSource : public UCesiumStreetlightsDataSource
{
	GENERATED_BODY()

protected:
	virtual bool ReadRoads_Implementation(const FBox2D& LongitudeLatitudeBounds, TArray<FCesiumStreetlightsRoad>& OutRoads) override;
};
