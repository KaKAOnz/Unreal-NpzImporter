using UnrealBuildTool;

public class NpzImporter : ModuleRules
{
	public NpzImporter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core",
			"DeveloperSettings"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"AssetTools",
			"ContentBrowser",
			"CoreUObject",
			"DesktopPlatform",
			"EditorFramework",
			"Engine",
			"InputCore",
			"LevelEditor",
			"MainFrame",
			"Projects",
			"Slate",
			"SlateCore",
			"ToolMenus",
			"UnrealEd"
		});
	}
}
