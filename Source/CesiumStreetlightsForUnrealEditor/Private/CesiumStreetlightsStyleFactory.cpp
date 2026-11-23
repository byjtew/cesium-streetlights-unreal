#include "CesiumStreetlightsStyleFactory.h"

#include "CesiumStreetlightsStyle.h"


UCesiumStreetlightsStyleFactory::UCesiumStreetlightsStyleFactory()
{
	SupportedClass = UCesiumStreetlightsStyle::StaticClass();
	bCreateNew     = true;
	bEditAfterNew  = true;
}

UObject* UCesiumStreetlightsStyleFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return NewObject<UCesiumStreetlightsStyle>(InParent, InClass, InName, Flags | RF_Transactional);
}
