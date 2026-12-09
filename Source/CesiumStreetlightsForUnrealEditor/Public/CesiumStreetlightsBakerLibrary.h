#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CesiumStreetlightsBakerLibrary.generated.h"


/**
 * The streetlights baker, for Blueprint and Python.
 */
UCLASS()
class CESIUMSTREETLIGHTSFORUNREALEDITOR_API UCesiumStreetlightsBakerLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * @return the object that holds what Bake bakes, where and into which asset: the one the baker window edits
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static UObject* GetBakeOptions();

	/**
	 * @return what keeps the bake options from being baked, or nothing if they can be
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static FString GetBakeProblem();

	/**
	 * Bakes the bake options, cancelling the bake in progress, if any. Returns once the streetlights are placed:
	 * their heights are then sampled over the next frames, until IsBaking returns false.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static void Bake();

	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static bool IsBaking();

	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static void CancelBake();

	/**
	 * @return how the last bake ended, empty before the first one and while one is in progress
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static FString GetLastBakeResult();

	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	static bool DidLastBakeSucceed();
};
