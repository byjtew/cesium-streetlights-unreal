using System.IO;
using UnrealBuildTool;

public class CesiumStreetlightsForUnrealEditor : ModuleRules
{
    public CesiumStreetlightsForUnrealEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        // The headers of Cesium use exceptions
        bEnableExceptions = true;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CesiumStreetlightsForUnreal"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "CoreUObject",
                "Engine",
                "Slate",
                "SlateCore",
                "CesiumRuntime",
                "Json",
                "AssetRegistry",
                "AssetTools",
                "Projects",
                "PropertyEditor",
                "ToolMenus",
                "UnrealEd"
            }
        );

        // Built from Source/ThirdParty/CesiumStreetlightsOverture with `cargo rustc --release --lib --crate-type staticlib`,
        // and `--target x86_64-unknown-linux-gnu` for Linux
        string OvertureLibraries = Path.Combine(ModuleDirectory, "..", "ThirdParty", "CesiumStreetlightsOverture", "lib");
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PublicAdditionalLibraries.Add(Path.Combine(OvertureLibraries, "Win64", "cesium_streetlights_overture.lib"));
            PublicSystemLibraries.AddRange(new string[] { "advapi32.lib", "bcrypt.lib", "dbghelp.lib", "ntdll.lib", "userenv.lib", "ws2_32.lib" });
            PrivateDefinitions.Add("WITH_CESIUM_STREETLIGHTS_OVERTURE=1");
        }
        else if (Target.Platform == UnrealTargetPlatform.Linux)
        {
            PublicAdditionalLibraries.Add(Path.Combine(OvertureLibraries, "Linux", "libcesium_streetlights_overture.a"));
            PublicSystemLibraries.AddRange(new string[] { "dl", "gcc_s", "m", "pthread", "rt", "util" });
            PrivateDefinitions.Add("WITH_CESIUM_STREETLIGHTS_OVERTURE=1");
        }
        else
        {
            PrivateDefinitions.Add("WITH_CESIUM_STREETLIGHTS_OVERTURE=0");
        }
    }
}