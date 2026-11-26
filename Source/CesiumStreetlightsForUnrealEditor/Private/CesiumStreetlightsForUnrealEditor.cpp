#include "CesiumStreetlightsForUnrealEditor.h"

#include "CesiumStreetlightsBaker.h"
#include "CesiumStreetlightsVolume.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "ToolMenus.h"

#define LOCTEXT_NAMESPACE "FCesiumStreetlightsForUnrealEditorModule"

void FCesiumStreetlightsForUnrealEditorModule::StartupModule()
{
    ACesiumStreetlightsVolume::BakerRequested.BindStatic(&cesium_streetlights_baker::OpenWindowForVolume);

    // The icon of the plugin, for its classes in the outliner, the Place Actors panel and the Content Browser
    if (const TSharedPtr<IPlugin> plugin = IPluginManager::Get().FindPlugin(TEXT("CesiumStreetlightsForUnreal")))
    {
        const FString icon = plugin->GetBaseDir() / TEXT("Resources/Icon128.png");
        ClassIcons         = MakeShared<FSlateStyleSet>("CesiumStreetlightsClassIcons");
        for (const TCHAR* class_name : {TEXT("CesiumStreetlightsVolume"), TEXT("CesiumStreetlightsStyle"), TEXT("CesiumStreetlightsBakedData")})
        {
            ClassIcons->Set(*FString::Printf(TEXT("ClassIcon.%s"), class_name), new FSlateImageBrush(icon, FVector2D(16.0, 16.0)));
            ClassIcons->Set(*FString::Printf(TEXT("ClassThumbnail.%s"), class_name), new FSlateImageBrush(icon, FVector2D(64.0, 64.0)));
        }
        FSlateStyleRegistry::RegisterSlateStyle(*ClassIcons);
    }

    UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateLambda([this]
    {
        FToolMenuOwnerScoped owner_scope(this);
        FToolMenuSection&    section = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools")->FindOrAddSection("CesiumStreetlights");
        section.AddMenuEntry(
            "BakeCesiumStreetlights",
            LOCTEXT("BakeMenuEntry", "Cesium Streetlights"),
            LOCTEXT("BakeMenuEntryToolTip", "Bake streetlights along roads."),
            FSlateIcon(TEXT("CesiumStreetlightsClassIcons"), TEXT("ClassIcon.CesiumStreetlightsVolume")),
            FUIAction(FExecuteAction::CreateStatic(&cesium_streetlights_baker::OpenWindow))
        );
    }));
}

void FCesiumStreetlightsForUnrealEditorModule::ShutdownModule()
{
    ACesiumStreetlightsVolume::BakerRequested.Unbind();

    if (ClassIcons)
    {
        FSlateStyleRegistry::UnRegisterSlateStyle(*ClassIcons);
        ClassIcons.Reset();
    }

    UToolMenus::UnRegisterStartupCallback(this);
    UToolMenus::UnregisterOwner(this);
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FCesiumStreetlightsForUnrealEditorModule, CesiumStreetlightsForUnrealEditor)