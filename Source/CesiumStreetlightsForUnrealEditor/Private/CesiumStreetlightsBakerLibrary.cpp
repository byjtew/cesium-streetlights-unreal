#include "CesiumStreetlightsBakerLibrary.h"

#include "CesiumStreetlightsBakeOptions.h"
#include "CesiumStreetlightsBaker.h"


UObject* UCesiumStreetlightsBakerLibrary::GetBakeOptions()
{
	return GetMutableDefault<UCesiumStreetlightsBakeOptions>();
}

FString UCesiumStreetlightsBakerLibrary::GetBakeProblem()
{
	const UCesiumStreetlightsBakeOptions* options = GetDefault<UCesiumStreetlightsBakeOptions>();
	if (options->BakedData.IsNull())
	{
		return TEXT("Choose the Data to Overwrite");
	}
	return cesium_streetlights_baker::GetBakeProblem(*options);
}

void UCesiumStreetlightsBakerLibrary::Bake()
{
	cesium_streetlights_baker::Bake(*GetDefault<UCesiumStreetlightsBakeOptions>());
}

bool UCesiumStreetlightsBakerLibrary::IsBaking()
{
	return cesium_streetlights_baker::IsBaking();
}

void UCesiumStreetlightsBakerLibrary::CancelBake()
{
	cesium_streetlights_baker::Cancel();
}

FString UCesiumStreetlightsBakerLibrary::GetLastBakeResult()
{
	return cesium_streetlights_baker::GetLastBakeResult();
}

bool UCesiumStreetlightsBakerLibrary::DidLastBakeSucceed()
{
	return cesium_streetlights_baker::DidLastBakeSucceed();
}
