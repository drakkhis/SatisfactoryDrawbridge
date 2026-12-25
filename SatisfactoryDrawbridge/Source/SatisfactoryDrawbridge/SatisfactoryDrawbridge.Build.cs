using UnrealBuildTool;

public class SatisfactoryDrawbridge : ModuleRules
{
	public SatisfactoryDrawbridge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"InputCore",
			"AssetRegistry",
			"Projects",
			"SlateCore",
			"Slate",
			"UMG",
			"RenderCore",
			"NetCore",
			"GameplayTags",
			"DummyHeaders",
			"FactoryGame",
			"SML",
			"AbstractInstance",
			"ChaosVehicles"
		});

		if (Target.Type != TargetRules.TargetType.Server)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"ApplicationCore"
			});
		}
	}
}
