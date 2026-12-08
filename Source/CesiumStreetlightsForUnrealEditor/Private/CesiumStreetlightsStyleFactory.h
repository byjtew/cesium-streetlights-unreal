#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "CesiumStreetlightsStyleFactory.generated.h"


/**
 * Lets a style be created from the Content Browser and from the asset picker of a details panel.
 */
UCLASS()
class UCesiumStreetlightsStyleFactory : public UFactory
{
	GENERATED_BODY()

public:
	UCesiumStreetlightsStyleFactory();

	virtual FString GetDefaultNewAssetName() const override { return TEXT("CSLS_Custom"); }
	virtual UObject* FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
};
