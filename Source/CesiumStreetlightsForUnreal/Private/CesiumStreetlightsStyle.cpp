#include "CesiumStreetlightsStyle.h"

#include "CesiumStreetlightsVolume.h"
#include "UObject/UObjectIterator.h"


const FStreetlightStyleConfiguration& UCesiumStreetlightsStyle::GetStyle(FName road_class) const
{
	const FStreetlightStyleConfiguration* road_class_style = RoadClasses.Find(road_class);
	return road_class_style ? *road_class_style : Default;
}

#if WITH_EDITOR
void UCesiumStreetlightsStyle::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
	{
		for (TObjectIterator<ACesiumStreetlightsVolume> volume; volume; ++volume)
		{
			if (volume->Style == this)
			{
				volume->UpdateStreetlightsRenderer();
			}
		}
	}
}
#endif
