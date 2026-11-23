#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CesiumStreetlightsVolume.generated.h"


class UCesiumStreetlightsBakedData;
class UCesiumStreetlightsStyle;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS(ClassGroup="Cesium Streetlights")
class CESIUMSTREETLIGHTSFORUNREAL_API ACesiumStreetlightsVolume : public AActor
{
	GENERATED_BODY()

public:
	ACesiumStreetlightsVolume();

	virtual bool ShouldTickIfViewportsOnly() const override { return true; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostRegisterAllComponents() override;

	/**
	 * Splits the baked streetlights by cell and by road class, each group rendered by its own Niagara component,
	 * which only runs while a view can see it. A component receives the user parameters StreetlightPositions
	 * (vector array, relative to the component), StreetlightCount, StreetlightColor, StreetlightIntensity, StreetlightRadius and
	 * StreetlightSourceRadius (in Unreal units), StreetlightShowSprite and, every tick, StreetlightFadeInRate,
	 * StreetlightFadeOutRate (per second), StreetlightFadeRange and StreetlightView0 to StreetlightView3: xyz is
	 * the position of a view relative to the component, w the distance (in Unreal units) within which it sees
	 * streetlights.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cesium Streetlights")
	void UpdateStreetlightsRenderer();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	UFUNCTION(
		CallInEditor,
		Category = "Cesium Streetlights",
		meta=(ToolTip="Open the streetlights baker centered on this volume, to fill its baked data.")
	)
	void OpenBaker();

	DECLARE_DELEGATE_OneParam(FBakerRequested, ACesiumStreetlightsVolume*);
	/** Bound by the editor module, which owns the baker. */
	static FBakerRequested BakerRequested;
#endif

	UPROPERTY(EditAnywhere)
	USceneComponent* Root;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category="Cesium Streetlights",
		meta=(ToolTip="Niagara system rendering the streetlights. See UpdateStreetlightsRenderer for the user parameters it receives.")
	)
	TObjectPtr<UNiagaraSystem> StreetlightsSystem;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category="Cesium Streetlights",
		meta=(ToolTip="How the streetlights look. Without a style asset, the default look is used.")
	)
	TObjectPtr<UCesiumStreetlightsStyle> Style;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category="Cesium Streetlights",
		meta=(ToolTip="The streetlights to render, baked from Tools > Cesium Streetlights.")
	)
	TObjectPtr<UCesiumStreetlightsBakedData> BakedData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cesium Streetlights", meta=(InlineEditConditionToggle))
	bool OverrideMinScreenRadiusForStreetlights = false;

	UPROPERTY(
		EditAnywhere, BlueprintReadWrite,
		Category="Cesium Streetlights",
		meta=(ToolTip="When ticked, replaces the threshold of the plugin settings for this volume: a streetlight is not rendered when its attenuation radius covers less than this fraction of half the view width.", EditCondition="OverrideMinScreenRadiusForStreetlights", ClampMin="0.0001", UIMin="0.0001", UIMax="1.0")
	)
	double MinScreenRadiusForStreetlights = 0.02;

#if WITH_EDITORONLY_DATA
	UPROPERTY(EditAnywhere, Category="Cesium Streetlights")
	bool DrawBakedStreetlights = false;
#endif

private:
	UFUNCTION()
	void UpdateStreetlightsRendererIfGeoreferenceMoved();

	// The editor re-registers the components on every property edit, including each step of a slider drag
	bool StreetlightsRendererIsOutdated = true;

	// Where the georeference put two points of the baked data when the renderers were built
	FVector BuiltOrigin   = FVector::ZeroVector;
	FVector BuiltOriginUp = FVector::ZeroVector;

	TWeakObjectPtr<class ACesiumCameraManager> CameraManager;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Renderers;

	// In Unreal units and world space, parallel to Renderers
	TArray<FVector> RendererCenters;
	TArray<double>  RendererRadii;
	TArray<double>  RendererAttenuationRadii;

	// In Unreal units and world space
	FBox StreetlightsBounds = FBox(ForceInit);
};
