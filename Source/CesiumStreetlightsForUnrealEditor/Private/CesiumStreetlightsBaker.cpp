#include "CesiumStreetlightsBaker.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Cesium3DTileset.h"
#include "CesiumEllipsoid.h"
#include "CesiumGeoreference.h"
#include "CesiumStreetlightsBakedData.h"
#include "CesiumStreetlightsBakeOptions.h"
#include "CesiumStreetlightsForUnreal.h"
#include "CesiumStreetlightsGeoJsonDataSource.h"
#include "CesiumStreetlightsHeightSampler.h"
#include "CesiumStreetlightsVolume.h"
#include "Containers/Ticker.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "DrawDebugHelpers.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "IDetailCustomization.h"
#include "IDetailsView.h"
#include "LevelEditorViewport.h"
#include "Misc/MessageDialog.h"
#include "Misc/ScopedSlowTask.h"
#include "Modules/ModuleManager.h"
#include "ObjectTools.h"
#include "PropertyEditorModule.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "Selection.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SHyperlink.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"


namespace
{
	constexpr double EarthRadius = 6372797.560856; // meters

	struct FBakeJob
	{
		TWeakObjectPtr<UCesiumStreetlightsBakedData>     BakedData;
		TWeakObjectPtr<UCesiumStreetlightsHeightSampler> HeightSampler;
		TWeakObjectPtr<ACesiumGeoreference>              Georeference;
		cesium_streetlights_baker::FPlacedStreetlights   Streetlights;
		int32                                            NextStreetlight = 0;
		double                                           StartSeconds    = FPlatformTime::Seconds();
		bool                                             IsCancelled     = false;
		FString                                          FailureReason;
		TSharedPtr<SNotificationItem>                    Notification;
	};

	TSharedPtr<FBakeJob> ActiveJob;

	FString LastBakeResult;
	bool    LastBakeSucceeded = false;

	/**
	 * Adds, under the way the area is given, links to where to get it from.
	 */
	class FBakeOptionsCustomization : public IDetailCustomization
	{
	public:
		virtual void CustomizeDetails(IDetailLayoutBuilder& detail_builder) override
		{
			IDetailCategoryBuilder& area = detail_builder.EditCategory(TEXT("Area"));
			auto add_link = [&area](ECesiumStreetlightsBakeArea area_type, const TCHAR* name, const TCHAR* link, const TCHAR* url)
			{
				area.AddCustomRow(FText::FromString(name))
					.Visibility(TAttribute<EVisibility>::CreateLambda([area_type]
					{
						return GetDefault<UCesiumStreetlightsBakeOptions>()->AreaType == area_type ? EVisibility::Visible : EVisibility::Collapsed;
					}))
					.NameContent()
					[
						SNew(STextBlock)
						.Text(FText::FromString(name))
						.Font(IDetailLayoutBuilder::GetDetailFont())
					]
					.ValueContent()
					.HAlign(HAlign_Fill)
					[
						SNew(SHyperlink)
						.Text(FText::FromString(link))
						.ToolTipText(FText::FromString(url))
						.OnNavigate_Lambda([url] { FPlatformProcess::LaunchURL(url, nullptr, nullptr); })
					];
			};

			add_link(ECesiumStreetlightsBakeArea::MapUrl, TEXT("Overture Example"), TEXT("explore.overturemaps.org/#15/47.3769/8.5417"), TEXT("https://explore.overturemaps.org/#15/47.3769/8.5417"));
			add_link(ECesiumStreetlightsBakeArea::MapUrl, TEXT("OpenStreetMap Example"), TEXT("openstreetmap.org/#map=15/47.3769/8.5417"), TEXT("https://www.openstreetmap.org/#map=15/47.3769/8.5417"));
			add_link(ECesiumStreetlightsBakeArea::BoundingBox, TEXT("Bounding Box Tool"), TEXT("boundingbox.klokantech.com (copy as CSV)"), TEXT("https://boundingbox.klokantech.com/"));
		}
	};

	TWeakPtr<SWindow>                         OpenedWindow;
	TWeakPtr<IDetailsView>                    OpenedDetailsView;
	TWeakObjectPtr<ACesiumStreetlightsVolume> VolumeToGiveBakedDataTo;

	UCesiumStreetlightsBakedData* CreateBakedDataAsset(const UCesiumStreetlightsBakeOptions& options)
	{
		const UWorld*                               world   = GEditor->GetEditorWorldContext().World();
		const UCesiumStreetlightsGeoJsonDataSource* geojson = Cast<UCesiumStreetlightsGeoJsonDataSource>(options.DataSource);

		// Next to the level, unless it has never been saved
		const FString level_package = world ? world->GetOutermost()->GetName() : FString();
		const FString folder        = level_package.StartsWith(TEXT("/Temp/")) || level_package.IsEmpty() ? FString(TEXT("/Game/CesiumStreetlights")) : FPackageName::GetLongPackagePath(level_package);
		const FString base_name     = TEXT("CSLD_") + ObjectTools::SanitizeObjectName(geojson && not geojson->File.FilePath.IsEmpty() ? FPaths::GetBaseFilename(geojson->File.FilePath) : FString(TEXT("Streetlights")));

		FString package_name;
		FString asset_name;
		FAssetToolsModule::GetModule().Get().CreateUniqueAssetName(folder / base_name, TEXT(""), package_name, asset_name);

		UPackage*                     package    = CreatePackage(*package_name);
		UCesiumStreetlightsBakedData* baked_data = NewObject<UCesiumStreetlightsBakedData>(package, *asset_name, RF_Public | RF_Standalone | RF_Transactional);
		FAssetRegistryModule::AssetCreated(baked_data);
		package->MarkPackageDirty();
		return baked_data;
	}

	void UpdateVolumesRendering(const UCesiumStreetlightsBakedData* baked_data)
	{
		for (TObjectIterator<ACesiumStreetlightsVolume> volume; volume; ++volume)
		{
			if (volume->BakedData == baked_data)
			{
				volume->UpdateStreetlightsRenderer();
			}
		}
	}

	void FinishBake(const TSharedRef<FBakeJob>& job, const FString& message, SNotificationItem::ECompletionState state)
	{
		UE_LOG(LogCesiumStreetlights, Log, TEXT("%s"), *message);
		LastBakeResult    = message;
		LastBakeSucceeded = state == SNotificationItem::CS_Success;
		if (job->Notification)
		{
			job->Notification->SetText(FText::FromString(message));
			job->Notification->SetCompletionState(state);
			job->Notification->ExpireAndFadeout();
		}
		if (const UCesiumStreetlightsBakedData* baked_data = job->BakedData.Get())
		{
			UpdateVolumesRendering(baked_data);
		}
		if (ActiveJob.Get() == &job.Get())
		{
			ActiveJob.Reset();
		}
	}

	void AddSampledStreetlights(FBakeJob& job, const TMap<FVector2D, FName>& batch_road_classes, const TArray<FVector>& sampled)
	{
		UCesiumStreetlightsBakedData* baked_data   = job.BakedData.Get();
		const ACesiumGeoreference*    georeference = job.Georeference.Get();
		if (not baked_data || not georeference)
		{
			return;
		}

		baked_data->Modify();
		UCesiumEllipsoid* ellipsoid = georeference->GetEllipsoid();
		for (const FVector& ground : sampled)
		{
			// Height samplers give back the longitude and latitude they were asked for
			const FName* road_class = batch_road_classes.Find(FVector2D(ground.X, ground.Y));
			if (not road_class)
			{
				continue;
			}

			constexpr int32 max_road_class_index = MAX_uint8;
			baked_data->StreetlightOffsets.Add(FVector3f(ellipsoid->LongitudeLatitudeHeightToEllipsoidCenteredEllipsoidFixed(ground) - baked_data->OriginEarthCenteredEarthFixed));
			baked_data->StreetlightRoadClasses.Add(FMath::Min(baked_data->RoadClasses.AddUnique(*road_class), max_road_class_index));
		}
	}

	void SampleNextBatch(const TSharedRef<FBakeJob>& job);

	/**
	 * Samples the heights of a batch. The streetlights the height sampler leaves out for a reason it expects
	 * to pass are sampled again after a delay, longer at each attempt.
	 */
	void SampleBatch(const TSharedRef<FBakeJob>& job, TMap<FVector2D, FName> batch_road_classes, int32 attempt)
	{
		UCesiumStreetlightsHeightSampler* height_sampler = job->HeightSampler.Get();
		if (job->IsCancelled || not height_sampler)
		{
			SampleNextBatch(job);
			return;
		}

		TArray<FVector2D> batch;
		batch_road_classes.GenerateKeyArray(batch);
		height_sampler->Sample(
			batch,
			[job, batch_road_classes = MoveTemp(batch_road_classes), attempt](const TArray<FVector>& sampled) mutable
			{
				const UCesiumStreetlightsHeightSampler* sampler = job->HeightSampler.Get();
				if (sampler && not sampler->GetFailureReason().IsEmpty())
				{
					job->FailureReason = sampler->GetFailureReason();
				}
				if (job->IsCancelled)
				{
					SampleNextBatch(job);
					return;
				}

				AddSampledStreetlights(*job, batch_road_classes, sampled);
				for (const FVector& ground : sampled)
				{
					batch_road_classes.Remove(FVector2D(ground.X, ground.Y));
				}

				constexpr int32 max_attempts = 8;
				if (batch_road_classes.IsEmpty() || not sampler || not sampler->AreFailuresExpectedToPass() || attempt >= max_attempts)
				{
					SampleNextBatch(job);
					return;
				}

				constexpr double first_delay_seconds = 10.0;
				constexpr double max_delay_seconds   = 300.0;
				const double     delay_seconds       = FMath::Min(first_delay_seconds * (1 << (attempt - 1)), max_delay_seconds);
				const FString    message             = FString::Printf(
					TEXT("Height sampling failed for %d streetlights: trying again in %.0f seconds (attempt %d of %d)"),
					batch_road_classes.Num(),
					delay_seconds,
					attempt + 1,
					max_attempts
				);
				UE_LOG(LogCesiumStreetlights, Warning, TEXT("%s"), *message);
				if (job->Notification)
				{
					job->Notification->SetText(FText::FromString(message));
				}

				// Polled, so that cancelling does not wait for the delay
				constexpr float poll_seconds  = 1.0f;
				const double    retry_seconds = FPlatformTime::Seconds() + delay_seconds;
				FTSTicker::GetCoreTicker().AddTicker(
					FTickerDelegate::CreateLambda([job, batch_road_classes = MoveTemp(batch_road_classes), attempt, retry_seconds](float) mutable
					{
						if (not job->IsCancelled && FPlatformTime::Seconds() < retry_seconds)
						{
							return true;
						}
						SampleBatch(job, MoveTemp(batch_road_classes), attempt + 1);
						return false;
					}),
					poll_seconds
				);
			}
		);
	}

	void SampleNextBatch(const TSharedRef<FBakeJob>& job)
	{
		UCesiumStreetlightsHeightSampler* height_sampler = job->HeightSampler.Get();
		if (job->IsCancelled || not job->BakedData.IsValid() || not height_sampler)
		{
			FinishBake(job, TEXT("Streetlights bake cancelled"), SNotificationItem::CS_Fail);
			return;
		}

		const int32 streetlights_count = job->Streetlights.LongitudeLatitude.Num();
		if (job->NextStreetlight >= streetlights_count)
		{
			if (job->BakedData->StreetlightOffsets.IsEmpty())
			{
				FinishBake(
					job,
					FString::Printf(
						TEXT("No streetlight baked: %s"),
						job->FailureReason.IsEmpty() ? *FString::Printf(TEXT("the Height Sampler gave no height for any of the %d streetlights placed, see the log"), streetlights_count) : *job->FailureReason
					),
					SNotificationItem::CS_Fail
				);
				return;
			}

			const int32   baked_count = job->BakedData->StreetlightOffsets.Num();
			const FString left_out    = baked_count < streetlights_count
				? FString::Printf(TEXT(". %d were left out: the Height Sampler gave them no height, see the log"), streetlights_count - baked_count)
				: FString();
			FinishBake(
				job,
				FString::Printf(TEXT("Baked %d streetlights in %.0f seconds%s"), baked_count, FPlatformTime::Seconds() - job->StartSeconds, *left_out),
				SNotificationItem::CS_Success
			);
			return;
		}

		constexpr int32 batch_size = 1000;
		const int32     count      = FMath::Min(batch_size, streetlights_count - job->NextStreetlight);
		TMap<FVector2D, FName> batch_road_classes;
		for (int32 i = 0; i < count; ++i)
		{
			batch_road_classes.Add(job->Streetlights.LongitudeLatitude[job->NextStreetlight + i], job->Streetlights.RoadClasses[job->NextStreetlight + i]);
		}
		job->NextStreetlight += count;

		if (job->Notification)
		{
			job->Notification->SetText(FText::FromString(FString::Printf(
				TEXT("Sampling streetlight heights: %d / %d"),
				job->NextStreetlight,
				streetlights_count
			)));
		}

		SampleBatch(job, MoveTemp(batch_road_classes), 1);
	}
}


FVector2D cesium_streetlights_baker::DegreesPerMeter(double latitude)
{
	const double latitude_degrees_per_meter = FMath::RadiansToDegrees(1.0 / EarthRadius);
	return {
		latitude_degrees_per_meter / FMath::Cos(FMath::DegreesToRadians(latitude)),
		latitude_degrees_per_meter
	};
}

cesium_streetlights_baker::FPlacedStreetlights cesium_streetlights_baker::PlaceStreetlights(
	const TArray<FCesiumStreetlightsRoad>& roads,
	const FVector2D&                       origin,
	double                                 spacing_meters,
	double                                 radius_meters,
	const FBox2D&                          bounds
)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(cesium_streetlights_baker::PlaceStreetlights);

	const FVector2D degrees_per_meter      = DegreesPerMeter(origin.Y);
	// A centimeter of tolerance, so that streetlights exactly one spacing apart on a straight road are kept
	const double    min_distance           = spacing_meters - 0.01;
	const double    min_distance_squared   = min_distance * min_distance;
	const double    step                   = spacing_meters / 10;
	const double    radius_squared         = radius_meters * radius_meters;
	auto            to_meters_from_origin  = [&](const FVector2D& longitude_latitude)
	{
		return (longitude_latitude - origin) / degrees_per_meter;
	};

	// Streetlights in meters from the origin, bucketed in a grid of min_distance cells
	TMultiMap<FIntPoint, FVector2D> placed;
	FPlacedStreetlights             streetlights;

	auto place = [&](const FVector2D& position, FName road_class)
	{
		if (position.SizeSquared() > radius_squared || not bounds.IsInside(origin + position * degrees_per_meter))
		{
			return;
		}

		const FIntPoint cell(FMath::FloorToInt32(position.X / min_distance), FMath::FloorToInt32(position.Y / min_distance));
		for (int32 x = cell.X - 1; x <= cell.X + 1; ++x)
		{
			for (int32 y = cell.Y - 1; y <= cell.Y + 1; ++y)
			{
				for (auto it = placed.CreateConstKeyIterator(FIntPoint(x, y)); it; ++it)
				{
					if (FVector2D::DistSquared(it.Value(), position) < min_distance_squared)
					{
						return;
					}
				}
			}
		}

		placed.Add(cell, position);
		streetlights.LongitudeLatitude.Add(origin + position * degrees_per_meter);
		streetlights.RoadClasses.Add(road_class);
	};

	for (const FCesiumStreetlightsRoad& road : roads)
	{
		double distance_to_next_step = 0.0;
		for (int32 i = 1; i < road.LongitudeLatitude.Num(); ++i)
		{
			const FVector2D start  = to_meters_from_origin(road.LongitudeLatitude[i - 1]);
			const FVector2D end    = to_meters_from_origin(road.LongitudeLatitude[i]);
			const double    length = FVector2D::Distance(start, end);

			double along = distance_to_next_step;
			for (; along <= length; along += step)
			{
				place(length > 0.0 ? FMath::Lerp(start, end, along / length) : start, road.Class);
			}
			distance_to_next_step = along - length;
		}
	}

	return streetlights;
}

bool cesium_streetlights_baker::IsBaking()
{
	return ActiveJob.IsValid();
}

const FString& cesium_streetlights_baker::GetLastBakeResult()
{
	return LastBakeResult;
}

bool cesium_streetlights_baker::DidLastBakeSucceed()
{
	return LastBakeSucceeded;
}

void cesium_streetlights_baker::Cancel()
{
	if (ActiveJob)
	{
		ActiveJob->IsCancelled = true;
	}
}

FString cesium_streetlights_baker::GetBakeProblem(const UCesiumStreetlightsBakeOptions& options)
{
	if (not options.DataSource)
	{
		return TEXT("Choose a Data Source");
	}
	if (not options.HeightSampler)
	{
		return TEXT("Choose a Height Sampler");
	}
	if (const UCesiumStreetlightsTilesetHeightSampler* tileset_sampler = Cast<UCesiumStreetlightsTilesetHeightSampler>(options.HeightSampler); tileset_sampler && tileset_sampler->Tileset.IsNull())
	{
		return TEXT("Choose a tileset in the Height Sampler");
	}
	// Looked for rather than asked to Cesium, which would add one to the level
	if (not TActorIterator<ACesiumGeoreference>(GEditor->GetEditorWorldContext().World()))
	{
		return TEXT("The level needs a CesiumGeoreference");
	}
	// Also guards the placement loop, which advances by a fraction of the spacing
	if (options.Settings.Spacing < 1.0)
	{
		return TEXT("The spacing must be at least 1 meter");
	}

	FVector2D origin;
	FBox2D    bounds;
	double    radius = 0.0;
	FString   area_problem;
	options.GetArea(origin, bounds, radius, area_problem);
	return area_problem;
}

void cesium_streetlights_baker::Bake(const UCesiumStreetlightsBakeOptions& options)
{
	LastBakeResult.Reset();
	LastBakeSucceeded = false;

	auto warn = [](const TCHAR* message)
	{
		UE_LOG(LogCesiumStreetlights, Warning, TEXT("%s"), message);
		LastBakeResult    = message;
		LastBakeSucceeded = false;

		FNotificationInfo notification_info{FText::FromString(message)};
		notification_info.ExpireDuration = 6.0f;
		if (const TSharedPtr<SNotificationItem> notification = FSlateNotificationManager::Get().AddNotification(notification_info))
		{
			notification->SetCompletionState(SNotificationItem::CS_Fail);
		}
	};

	UCesiumStreetlightsBakedData* baked_data = options.BakedData.LoadSynchronous();
	if (not baked_data)
	{
		warn(TEXT("There is no baked data asset to bake the streetlights into"));
		return;
	}
	if (const FString problem = GetBakeProblem(options); not problem.IsEmpty())
	{
		warn(*problem);
		return;
	}

	ACesiumGeoreference*                     georeference = ACesiumGeoreference::GetDefaultGeoreference(GEditor->GetEditorWorldContext().World());
	const FCesiumStreetlightsBakingSettings& settings     = options.Settings;
	FVector2D                                origin;
	FBox2D                                   bounds;
	double                                   radius = 0.0;
	FString                                  area_error;
	options.GetArea(origin, bounds, radius, area_error);

	Cancel();

	baked_data->Modify();
	baked_data->BakingSettings                = settings;
	baked_data->OriginEarthCenteredEarthFixed = georeference->GetEllipsoid()->LongitudeLatitudeHeightToEllipsoidCenteredEllipsoidFixed(FVector(origin.X, origin.Y, 0.0));
	baked_data->AreaBounds                    = bounds;
	baked_data->AreaRadius                    = options.AreaType == ECesiumStreetlightsBakeArea::BoundingBox ? 0.0 : radius;
	baked_data->StreetlightOffsets.Empty();
	baked_data->RoadClasses.Empty();
	baked_data->StreetlightRoadClasses.Empty();
	UpdateVolumesRendering(baked_data);

	TSharedRef<FBakeJob> job = MakeShared<FBakeJob>();
	{
		// Only this dialog, the outermost, can offer to cancel: data sources that take long then honor it
		FScopedSlowTask slow_task(2.0f, FText::FromString(TEXT("Baking streetlights")));
		slow_task.MakeDialog(true);

		slow_task.EnterProgressFrame(1.0f, FText::FromString(TEXT("Reading roads")));
		TArray<FCesiumStreetlightsRoad> roads;
		const bool roads_are_read = options.DataSource->ReadRoads(bounds, roads);
		if (slow_task.ShouldCancel())
		{
			warn(TEXT("Streetlights bake cancelled"));
			return;
		}
		if (not roads_are_read)
		{
			warn(TEXT("The Data Source failed to read the roads"));
			return;
		}

		const int32 read_roads_count = roads.Num();
		if (read_roads_count == 0)
		{
			warn(TEXT("No streetlight baked: the Data Source has no road in the area"));
			return;
		}

		TSet<FName> read_road_classes;
		for (const FCesiumStreetlightsRoad& road : roads)
		{
			read_road_classes.Add(road.Class);
		}
		roads.RemoveAll([&](const FCesiumStreetlightsRoad& road)
		{
			return road.IsTunnel || not settings.RoadClasses.FindRef(road.Class);
		});
		if (roads.IsEmpty())
		{
			warn(*FString::Printf(
				TEXT("No streetlight baked: none of the %d roads of the area is of a ticked road class and out of a tunnel. Their classes are: %s"),
				read_roads_count,
				*FString::JoinBy(read_road_classes, TEXT(", "), [](FName road_class) { return road_class.ToString(); })
			));
			return;
		}

		slow_task.EnterProgressFrame(1.0f, FText::FromString(TEXT("Placing streetlights")));
		job->Streetlights = PlaceStreetlights(roads, origin, settings.Spacing, radius, bounds);
		if (job->Streetlights.LongitudeLatitude.IsEmpty())
		{
			warn(TEXT("No streetlight baked: no road of a ticked class passes within the area"));
			return;
		}

		UE_LOG(
			LogCesiumStreetlights,
			Log,
			TEXT("Read %d roads, %d of a ticked class and out of a tunnel, placed %d streetlights"),
			read_roads_count,
			roads.Num(),
			job->Streetlights.LongitudeLatitude.Num()
		);
	}

	job->BakedData     = baked_data;
	job->HeightSampler = options.HeightSampler;
	job->Georeference  = georeference;

	FNotificationInfo notification_info(FText::FromString(TEXT("Sampling streetlight heights")));
	notification_info.bFireAndForget = false;
	notification_info.ExpireDuration = 4.0f;
	job->Notification                = FSlateNotificationManager::Get().AddNotification(notification_info);
	if (job->Notification)
	{
		job->Notification->SetCompletionState(SNotificationItem::CS_Pending);
	}

	ActiveJob = job;
	SampleNextBatch(job);
}

void cesium_streetlights_baker::OpenWindow()
{
	if (const TSharedPtr<SWindow> window = OpenedWindow.Pin())
	{
		window->BringToFront();
		return;
	}

	// The class default object, so that what is Config is remembered between editor sessions
	UCesiumStreetlightsBakeOptions* options = GetMutableDefault<UCesiumStreetlightsBakeOptions>();

	options->UpdateAreaFeedback();
	if (UCesiumStreetlightsTilesetHeightSampler* tileset_sampler = Cast<UCesiumStreetlightsTilesetHeightSampler>(options->HeightSampler); tileset_sampler && not tileset_sampler->Tileset.IsValid())
	{
		if (const TActorIterator<ACesium3DTileset> first_tileset(GEditor->GetEditorWorldContext().World()); first_tileset)
		{
			tileset_sampler->Tileset = *first_tileset;
		}
	}

	FDetailsViewArgs details_view_args;
	details_view_args.bAllowSearch      = false;
	details_view_args.bHideSelectionTip = true;
	details_view_args.NameAreaSettings  = FDetailsViewArgs::HideNameArea;
	const TSharedRef<IDetailsView> details_view = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(details_view_args);
	details_view->RegisterInstancedCustomPropertyLayout(
		UCesiumStreetlightsBakeOptions::StaticClass(),
		FOnGetDetailCustomizationInstance::CreateLambda([]() -> TSharedRef<IDetailCustomization> { return MakeShared<FBakeOptionsCustomization>(); })
	);
	details_view->SetObject(options);

	// Slate windows all carry the icon of the editor in their title bar: the one of the plugin goes in a header
	const ISlateStyle* class_icons = FSlateStyleRegistry::FindSlateStyle(TEXT("CesiumStreetlightsClassIcons"));
	const FSlateBrush* plugin_icon = class_icons ? class_icons->GetBrush(TEXT("ClassThumbnail.CesiumStreetlightsVolume")) : nullptr;

	const TSharedRef<SWindow> window = SNew(SWindow)
		.Title(FText::FromString(TEXT("Cesium Streetlights")))
		.ClientSize(FVector2D(520.0, 760.0))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(32.0f).HeightOverride(32.0f)
					[
						SNew(SImage).Image(plugin_icon)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("Cesium Streetlights")))
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				details_view
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Center on Selection or View")))
					.ToolTipText(FText::FromString(TEXT("Center the area on the selected actor, or on the viewport camera if nothing is selected.")))
					.OnClicked_Lambda([options, details_view]
					{
						const ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(GEditor->GetEditorWorldContext().World());
						const AActor*              selected     = GEditor->GetSelectedActors()->GetTop<AActor>();
						if (georeference && (selected || GCurrentLevelEditingViewportClient))
						{
							const FVector center = georeference->TransformUnrealPositionToLongitudeLatitudeHeight(
								selected ? selected->GetActorLocation() : GCurrentLevelEditingViewportClient->GetViewLocation()
							);
							options->AreaType  = ECesiumStreetlightsBakeArea::Coordinates;
							options->Longitude = center.X;
							options->Latitude  = center.Y;
							details_view->ForceRefresh();
						}
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Bake")))
					.IsEnabled_Lambda([options] { return GetBakeProblem(*options).IsEmpty(); })
					.ToolTipText_Lambda([options]
					{
						const FString problem = GetBakeProblem(*options);
						return FText::FromString(problem.IsEmpty() ? FString(TEXT("Place streetlights along the roads of the area.")) : problem);
					})
					.OnClicked_Lambda([options, details_view]
					{
						// Nothing is created or replaced unless the bake can start
						if (not GetBakeProblem(*options).IsEmpty())
						{
							return FReply::Handled();
						}
						if (options->BakedData.IsNull())
						{
							options->BakedData = CreateBakedDataAsset(*options);
							details_view->ForceRefresh();
						}
						else if (const UCesiumStreetlightsBakedData* existing = options->BakedData.LoadSynchronous(); existing && not existing->StreetlightOffsets.IsEmpty())
						{
							const FText question = FText::FromString(FString::Printf(
								TEXT("%s already holds %d streetlights. Baking replaces them, in every level that uses this asset.\n\nBake over it?"),
								*existing->GetName(),
								existing->StreetlightOffsets.Num()
							));
							if (FMessageDialog::Open(EAppMsgType::OkCancel, question, FText::FromString(TEXT("Replace the baked streetlights?"))) != EAppReturnType::Ok)
							{
								return FReply::Handled();
							}
						}
						options->SaveConfig();
						Bake(*options);

						ACesiumStreetlightsVolume*    volume     = VolumeToGiveBakedDataTo.Get();
						UCesiumStreetlightsBakedData* baked_data = options->BakedData.Get();
						if (volume && baked_data && volume->BakedData != baked_data)
						{
							volume->Modify();
							volume->BakedData = baked_data;
							volume->UpdateStreetlightsRenderer();
						}
						return FReply::Handled();
					})
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.Text(FText::FromString(TEXT("Cancel bake")))
					.IsEnabled_Lambda([] { return IsBaking(); })
					.OnClicked_Lambda([]
					{
						Cancel();
						return FReply::Handled();
					})
				]
			]
		];

	// A child of the editor's window stays in front of it
	if (const TSharedPtr<SWindow> editor_window = FGlobalTabmanager::Get()->GetRootWindow())
	{
		FSlateApplication::Get().AddWindowAsNativeChild(window, editor_window.ToSharedRef());
	}
	else
	{
		FSlateApplication::Get().AddWindow(window);
	}
	OpenedWindow      = window;
	OpenedDetailsView = details_view;

	// Shows the baked area in the level for as long as the window is open
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([weak_window = TWeakPtr<SWindow>(window), options](float)
	{
		if (not weak_window.IsValid())
		{
			return false;
		}

		UWorld*                    world        = GEditor->GetEditorWorldContext().World();
		const ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(world);
		FVector2D                  origin;
		FBox2D                     bounds;
		double                     radius = 0.0;
		FString                    area_error;
		if (georeference && options->GetArea(origin, bounds, radius, area_error))
		{
			const float one_meter = georeference->GetScale();

			// On the ground where it is loaded, as the ellipsoid can be far below it
			double        ground_height = 0.0;
			FHitResult    ground;
			const FVector above = georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(origin.X, origin.Y, 10000.0));
			const FVector below = georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(origin.X, origin.Y, -1000.0));
			if (world->LineTraceSingleByChannel(ground, above, below, ECC_Visibility))
			{
				ground_height = georeference->TransformUnrealPositionToLongitudeLatitudeHeight(ground.ImpactPoint).Z;
			}
			if (options->AreaType == ECesiumStreetlightsBakeArea::BoundingBox)
			{
				const FVector2D corners[] = {bounds.Min, FVector2D(bounds.Max.X, bounds.Min.Y), bounds.Max, FVector2D(bounds.Min.X, bounds.Max.Y)};
				for (int32 i = 0; i < 4; ++i)
				{
					DrawDebugLine(
						world,
						georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(corners[i].X, corners[i].Y, ground_height)),
						georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(corners[(i + 1) % 4].X, corners[(i + 1) % 4].Y, ground_height)),
						FColor::Orange,
						false,
						-1.0f,
						0,
						one_meter
					);
				}
			}
			else
			{
				DrawDebugSphere(
					world,
					georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(origin.X, origin.Y, ground_height)),
					radius * one_meter,
					32,
					FColor::Orange,
					false,
					-1.0f,
					0,
					one_meter
				);
			}
		}
		return true;
	}));
}

void cesium_streetlights_baker::OpenWindowForVolume(ACesiumStreetlightsVolume* volume)
{
	UCesiumStreetlightsBakeOptions* options = GetMutableDefault<UCesiumStreetlightsBakeOptions>();
	if (const ACesiumGeoreference* georeference = ACesiumGeoreference::GetDefaultGeoreference(volume->GetWorld()))
	{
		const FVector center = georeference->TransformUnrealPositionToLongitudeLatitudeHeight(volume->GetActorLocation());
		options->AreaType    = ECesiumStreetlightsBakeArea::Coordinates;
		options->Longitude   = center.X;
		options->Latitude    = center.Y;
	}
	// Without an asset of its own, the volume gets a new one: not the one baked for another volume
	options->BakedData = volume->BakedData && volume->BakedData->IsAsset() ? volume->BakedData : nullptr;

	VolumeToGiveBakedDataTo = volume;
	OpenWindow();
	if (const TSharedPtr<IDetailsView> details_view = OpenedDetailsView.Pin())
	{
		details_view->ForceRefresh();
	}
}
