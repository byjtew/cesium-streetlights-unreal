#include "CesiumStreetlightsVolume.h"

#include "CesiumCameraManager.h"
#include "CesiumGeoreference.h"
#include "CesiumStreetlightsBakedData.h"
#include "CesiumStreetlightsForUnreal.h"
#include "CesiumStreetlightsSettings.h"
#include "CesiumStreetlightsStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/SceneCapture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "internal/CesiumExtensions.h"

#if WITH_EDITOR
#include "LevelEditorViewport.h"
#endif


#if WITH_EDITOR
ACesiumStreetlightsVolume::FBakerRequested ACesiumStreetlightsVolume::BakerRequested;
#endif

ACesiumStreetlightsVolume::ACesiumStreetlightsVolume()
{
	PrimaryActorTick.bCanEverTick          = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	RootComponent = Root = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
}

void ACesiumStreetlightsVolume::BeginPlay()
{
	Super::BeginPlay();

	if (not BakedData)
	{
		return;
	}

	// Streetlights are baked a spacing apart: with a larger diameter, their lights overlap
	const UCesiumStreetlightsStyle* style   = Style ? Style.Get() : GetDefault<UCesiumStreetlightsStyle>();
	const double                    spacing = BakedData->BakingSettings.Spacing;
	TArray<FString>                 overlapping_road_classes;
	for (const FName& road_class : BakedData->RoadClasses)
	{
		const double attenuation_radius = style->GetStyle(road_class).AttenuationRadius;
		if (2 * attenuation_radius > spacing)
		{
			overlapping_road_classes.Add(FString::Printf(TEXT("%s (%.0f m)"), *road_class.ToString(), attenuation_radius));
		}
	}
	if (overlapping_road_classes.IsEmpty())
	{
		return;
	}

	const FString warning = FString::Printf(
		TEXT("%s: streetlights overlap. %s was baked with a spacing of %.0f m, so an attenuation radius above %.0f m overlaps the next streetlight. %s goes beyond for: %s"),
		*GetName(),
		*BakedData->GetName(),
		spacing,
		spacing / 2,
		Style ? *Style->GetName() : TEXT("The default style"),
		*FString::Join(overlapping_road_classes, TEXT(", "))
	);
	UE_LOG(LogCesiumStreetlights, Warning, TEXT("%s"), *warning);
	if (GEngine)
	{
		constexpr float seconds_on_screen = 15.0f;
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(GetUniqueID()), seconds_on_screen, FColor::Yellow, warning);
	}
}

void ACesiumStreetlightsVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* world = GetWorld();
	if (world && not Renderers.IsEmpty())
	{
		constexpr int32 max_views             = 4;
		static const FName view_names[max_views] = {TEXT("StreetlightView0"), TEXT("StreetlightView1"), TEXT("StreetlightView2"), TEXT("StreetlightView3")};

		const UCesiumStreetlightsSettings* settings          = GetDefault<UCesiumStreetlightsSettings>();
		constexpr float                    instant           = 1.0e6f;
		const float                        fade_in_rate      = settings->FadeInDuration > 0.0f ? 1.0f / settings->FadeInDuration : instant;
		const float                        fade_out_rate     = settings->FadeOutDuration > 0.0f ? 1.0f / settings->FadeOutDuration : instant;
		const double                       min_screen_radius = OverrideMinScreenRadiusForStreetlights ? MinScreenRadiusForStreetlights : settings->GetMinScreenRadius();

		// xyz is the world position of a view, w the distance within which it sees a streetlight of radius 1
		TArray<FVector4, TInlineAllocator<max_views>> views;
		auto add_view = [&](const FVector& location, double field_of_view)
		{
			if (views.Num() < max_views)
			{
				views.Emplace(location, 1.0 / (FMath::Tan(FMath::DegreesToRadians(field_of_view / 2)) * min_screen_radius));
			}
		};

		// The same views as the ones Cesium loads tiles for
		for (FConstPlayerControllerIterator it = world->GetPlayerControllerIterator(); it; ++it)
		{
			if (const APlayerController* player_controller = it->Get(); player_controller && player_controller->PlayerCameraManager)
			{
				add_view(player_controller->PlayerCameraManager->GetCameraLocation(), player_controller->PlayerCameraManager->GetFOVAngle());
			}
		}
#if WITH_EDITOR
		if (not world->IsGameWorld() && GCurrentLevelEditingViewportClient)
		{
			add_view(GCurrentLevelEditingViewportClient->GetViewLocation(), GCurrentLevelEditingViewportClient->ViewFOV);
		}
#endif
		if (not CameraManager.IsValid())
		{
			CameraManager = ACesiumCameraManager::GetDefaultCameraManager(this);
		}
		if (const ACesiumCameraManager* camera_manager = CameraManager.Get())
		{
			auto add_scene_capture = [&](const ASceneCapture2D* scene_capture)
			{
				const USceneCaptureComponent2D* component = scene_capture ? scene_capture->GetCaptureComponent2D() : nullptr;
				if (component && component->ProjectionType == ECameraProjectionMode::Perspective && component->TextureTarget)
				{
					add_view(component->GetComponentLocation(), component->FOVAngle);
				}
			};
			if (camera_manager->UseSceneCapturesInLevel)
			{
				for (TActorIterator<ASceneCapture2D> scene_capture(world); scene_capture; ++scene_capture)
				{
					add_scene_capture(*scene_capture);
				}
			}
			else
			{
				for (const ASceneCapture2D* scene_capture : camera_manager->SceneCaptures)
				{
					add_scene_capture(scene_capture);
				}
			}

			for (const TPair<int32, FCesiumCamera>& camera : camera_manager->GetCameras())
			{
				if (camera.Value.ParameterSource == ECameraParameterSource::Manual)
				{
					add_view(camera.Value.Location, camera.Value.FieldOfViewDegrees);
				}
				else if (const UCameraComponent* component = camera.Value.CameraComponent.Get())
				{
					add_view(component->GetComponentLocation(), component->FieldOfView);
				}
			}
		}

		for (int32 index = 0; index < Renderers.Num(); ++index)
		{
			UNiagaraComponent* renderer           = Renderers[index];
			const FVector&     center             = RendererCenters[index];
			const double       attenuation_radius = RendererAttenuationRadii[index];
			const bool         is_seen            = views.ContainsByPredicate([&](const FVector4& view)
			{
				return FVector::Dist(FVector(view), center) < view.W * attenuation_radius + RendererRadii[index];
			});

			// A group out of sight only holds streetlights that have already faded out
			if (not is_seen)
			{
				renderer->DeactivateImmediate();
				continue;
			}
			if (not renderer->IsActive())
			{
				renderer->Activate(true);
			}

			renderer->SetVariableFloat(TEXT("StreetlightFadeInRate"), fade_in_rate);
			renderer->SetVariableFloat(TEXT("StreetlightFadeOutRate"), fade_out_rate);
			renderer->SetVariableFloat(TEXT("StreetlightFadeRange"), settings->FadeRange);
			for (int32 i = 0; i < max_views; ++i)
			{
				renderer->SetVariableVec4(view_names[i], i < views.Num() ? FVector4(FVector(views[i]) - center, views[i].W * attenuation_radius) : FVector4(0.0, 0.0, 0.0, 0.0));
			}
		}
	}

#if WITH_EDITOR
	if (world && world->WorldType == EWorldType::Editor && StreetlightsBounds.IsValid && BakedData)
	{
		const ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(world);
		const float                one_meter    = georeference ? georeference->GetScale() : 100.0f;
		if (not georeference || not BakedData->AreaBounds.bIsValid)
		{
			// Baked before areas were kept: all that is known is where the streetlights are
			DrawDebugBox(world, StreetlightsBounds.GetCenter(), StreetlightsBounds.GetExtent(), FColor::Orange, false, -1.0f, 0, one_meter);
		}
		else
		{
			// The baked area, at the height of its streetlights
			const double    height = georeference->TransformUnrealPositionToLongitudeLatitudeHeight(StreetlightsBounds.GetCenter()).Z;
			const FVector2D center = BakedData->AreaBounds.GetCenter();
			auto            at     = [&](const FVector2D& longitude_latitude)
			{
				return georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(longitude_latitude.X, longitude_latitude.Y, height));
			};
			if (BakedData->AreaRadius > 0.0)
			{
				DrawDebugSphere(world, at(center), BakedData->AreaRadius * one_meter, 32, FColor::Orange, false, -1.0f, 0, one_meter);
			}
			else
			{
				const FVector2D corners[] = {BakedData->AreaBounds.Min, FVector2D(BakedData->AreaBounds.Max.X, BakedData->AreaBounds.Min.Y), BakedData->AreaBounds.Max, FVector2D(BakedData->AreaBounds.Min.X, BakedData->AreaBounds.Max.Y)};
				for (int32 i = 0; i < 4; ++i)
				{
					DrawDebugLine(world, at(corners[i]), at(corners[(i + 1) % 4]), FColor::Orange, false, -1.0f, 0, one_meter);
				}
			}
		}
	}
	if (world && world->WorldType == EWorldType::Editor && DrawBakedStreetlights && BakedData)
	{
		if (const ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(world))
		{
			constexpr int32 max_drawn_streetlights = 20000;
			const int32     step                   = FMath::Max(1, BakedData->StreetlightOffsets.Num() / max_drawn_streetlights);
			for (int32 i = 0; i < BakedData->StreetlightOffsets.Num(); i += step)
			{
				DrawDebugPoint(
					world,
					georeference->TransformEarthCenteredEarthFixedPositionToUnreal(BakedData->OriginEarthCenteredEarthFixed + FVector(BakedData->StreetlightOffsets[i])),
					6.0f,
					FColor::White
				);
			}
		}
	}
#endif
}

void ACesiumStreetlightsVolume::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();

	if (StreetlightsRendererIsOutdated)
	{
		UpdateStreetlightsRenderer();
	}
}

void ACesiumStreetlightsVolume::UpdateStreetlightsRendererIfGeoreferenceMoved()
{
	// The georeference also reports updates that move nothing, such as the one that follows its own registration
	const ACesiumGeoreference* georeference = BakedData ? ACesiumGeoreference::GetDefaultGeoreference(GetWorld()) : nullptr;
	if (georeference
		&& georeference->TransformEarthCenteredEarthFixedPositionToUnreal(BakedData->OriginEarthCenteredEarthFixed).Equals(BuiltOrigin)
		&& georeference->TransformEarthCenteredEarthFixedPositionToUnreal(BakedData->OriginEarthCenteredEarthFixed * 1.001).Equals(BuiltOriginUp))
	{
		return;
	}

	UpdateStreetlightsRenderer();
}

void ACesiumStreetlightsVolume::UpdateStreetlightsRenderer()
{
	for (UNiagaraComponent* renderer : Renderers)
	{
		if (renderer)
		{
			renderer->DestroyComponent();
		}
	}
	Renderers.Reset();
	RendererCenters.Reset();
	RendererRadii.Reset();
	RendererAttenuationRadii.Reset();
	StreetlightsBounds = FBox(ForceInit);

	// Without baked streetlights there may be no georeference yet, and looking for the default one would spawn it
	if (IsTemplate() || not BakedData || BakedData->StreetlightOffsets.IsEmpty())
	{
		return;
	}

	ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(GetWorld());
	if (not georeference)
	{
		return;
	}

	// Not loaded by the constructor: the class default object may be built before the Niagara module is loaded
	UNiagaraSystem* streetlights_system = StreetlightsSystem
		? StreetlightsSystem.Get()
		: LoadObject<UNiagaraSystem>(nullptr, TEXT("/CesiumStreetlightsForUnreal/Core/N_LightsEmitter.N_LightsEmitter"));
	if (not streetlights_system)
	{
		return;
	}

	georeference->OnGeoreferenceUpdated.AddUniqueDynamic(this, &ACesiumStreetlightsVolume::UpdateStreetlightsRendererIfGeoreferenceMoved);
	BuiltOrigin   = georeference->TransformEarthCenteredEarthFixedPositionToUnreal(BakedData->OriginEarthCenteredEarthFixed);
	BuiltOriginUp = georeference->TransformEarthCenteredEarthFixedPositionToUnreal(BakedData->OriginEarthCenteredEarthFixed * 1.001);

	// Cells are squares of the plane tangent to the Earth at the baked origin
	const double  cell_size = BakedData->BakingSettings.CellSize;
	const FVector up        = BakedData->OriginEarthCenteredEarthFixed.GetSafeNormal();
	const FVector east      = FVector::CrossProduct(FVector::ZAxisVector, up).GetSafeNormal();
	const FVector north     = FVector::CrossProduct(up, east);

	// Keyed by cell and by index of road class, as only a whole Niagara component can have a look of its own.
	// Holds the ground under the streetlights, relative to the center of the Earth.
	TMap<FIntVector, TArray<FVector>> groups;
	for (int32 i = 0; i < BakedData->StreetlightOffsets.Num(); ++i)
	{
		const FVector    offset(BakedData->StreetlightOffsets[i]);
		const int32      road_class = BakedData->StreetlightRoadClasses.IsValidIndex(i) ? BakedData->StreetlightRoadClasses[i] : INDEX_NONE;
		const FIntVector group(FMath::FloorToInt32(FVector::DotProduct(offset, east) / cell_size), FMath::FloorToInt32(FVector::DotProduct(offset, north) / cell_size), road_class);
		groups.FindOrAdd(group).Add(BakedData->OriginEarthCenteredEarthFixed + offset);
	}

	const UCesiumStreetlightsStyle* style = Style ? Style.Get() : GetDefault<UCesiumStreetlightsStyle>();
	for (TPair<FIntVector, TArray<FVector>>& group : groups)
	{
		const FName                           road_class       = BakedData->RoadClasses.IsValidIndex(group.Key.Z) ? BakedData->RoadClasses[group.Key.Z] : FName();
		const FStreetlightStyleConfiguration& road_class_style = style->GetStyle(road_class);

		TArray<FVector>& positions = group.Value;
		for (FVector& position : positions)
		{
			// Up is taken as away from the center of the Earth, which is off by centimeters at the height of a streetlight
			position = georeference->TransformEarthCenteredEarthFixedPositionToUnreal(position + position.GetSafeNormal() * road_class_style.HeightAboveGround);
		}
		const FBox       bounds(positions);
		const FVector    center = bounds.GetCenter();
		StreetlightsBounds += bounds;
		for (FVector& position : positions)
		{
			position -= center;
		}

		// Not attached, so that its space is the one of the world, translated to the center of the group
		UNiagaraComponent* renderer = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
		renderer->SetAutoActivate(false);
		renderer->SetWorldLocation(center);
		renderer->SetAsset(streetlights_system);
		renderer->RegisterComponent();

		const double attenuation_radius = cesium_ext::MetersToUnreal(road_class_style.AttenuationRadius, georeference);
		UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector(renderer, TEXT("StreetlightPositions"), positions);
		renderer->SetVariableInt(TEXT("StreetlightCount"), positions.Num());
		renderer->SetVariableLinearColor(TEXT("StreetlightColor"), FLinearColor(road_class_style.GetLightColor()));
		renderer->SetVariableFloat(TEXT("StreetlightIntensity"), road_class_style.Intensity);
		renderer->SetVariableFloat(TEXT("StreetlightRadius"), attenuation_radius);
		renderer->SetVariableFloat(TEXT("StreetlightSourceRadius"), cesium_ext::MetersToUnreal(road_class_style.SourceRadius, georeference));
		renderer->SetVariableBool(TEXT("StreetlightShowSprite"), road_class_style.ShowSprite);

		Renderers.Add(renderer);
		RendererCenters.Add(center);
		RendererRadii.Add(bounds.GetExtent().Size());
		RendererAttenuationRadii.Add(attenuation_radius);
	}

	StreetlightsRendererIsOutdated = false;
}

#if WITH_EDITOR
void ACesiumStreetlightsVolume::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.ChangeType != EPropertyChangeType::Interactive)
	{
		UpdateStreetlightsRenderer();
	}
}

void ACesiumStreetlightsVolume::OpenBaker()
{
	if (not BakerRequested.ExecuteIfBound(this))
	{
		UE_LOG(
			LogCesiumStreetlights,
			Warning,
			TEXT("Baking requires the CesiumStreetlightsForUnrealEditor module")
		);
	}
}
#endif
