#include "SDBContent.h"

#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "Buildables/SDBBuildableDrawbridge.h"
#include "Buildables/SDBBuildableRailDrawbridge.h"
#include "CoreGlobals.h"
#include "FGCategory.h"
#include "FGSchematicCategory.h"
#include "ItemAmount.h"
#include "Resources/FGItemDescriptor.h"
#include "SDBDrawbridgeRCO.h"
#include "SDBModule.h"

#if !UE_SERVER
#include "Engine/Texture2D.h"
#endif

namespace
{
constexpr const TCHAR* kBuildGunProducerPath =
	TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
constexpr const TCHAR* kUnlockRecipeBPPath =
	TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C");
constexpr const TCHAR* kSchematicDepBPPath =
	TEXT("/Game/FactoryGame/AvailabilityDependencies/BP_SchematicPurchasedDependency.BP_SchematicPurchasedDependency_C");

constexpr const TCHAR* kDescCouponPath =
	TEXT("/Game/FactoryGame/Resource/Parts/ResourceSinkCoupon/Desc_ResourceSinkCoupon.Desc_ResourceSinkCoupon_C");
constexpr const TCHAR* kDescSteelBeamPath =
	TEXT("/Game/FactoryGame/Resource/Parts/SteelPlate/Desc_SteelPlate.Desc_SteelPlate_C");
constexpr const TCHAR* kDescSteelPipePath =
	TEXT("/Game/FactoryGame/Resource/Parts/SteelPipe/Desc_SteelPipe.Desc_SteelPipe_C");
constexpr const TCHAR* kDescEncasedBeamPath =
	TEXT("/Game/FactoryGame/Resource/Parts/SteelPlateReinforced/Desc_SteelPlateReinforced.Desc_SteelPlateReinforced_C");
constexpr const TCHAR* kDescReinforcedPlatePath =
	TEXT("/Game/FactoryGame/Resource/Parts/IronPlateReinforced/Desc_IronPlateReinforced.Desc_IronPlateReinforced_C");
constexpr const TCHAR* kDescCablePath =
	TEXT("/Game/FactoryGame/Resource/Parts/Cable/Desc_Cable.Desc_Cable_C");
constexpr const TCHAR* kDescRotorPath =
	TEXT("/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C");
constexpr const TCHAR* kDescCementPath =
	TEXT("/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C");
constexpr const TCHAR* kDescHeavyModFramePath =
	TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/Desc_ModularFrameHeavy.Desc_ModularFrameHeavy_C");
constexpr const TCHAR* kDescMotorPath =
	TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C");

constexpr const TCHAR* kSchematicMonorailPath =
	TEXT("/Game/FactoryGame/Schematics/Progression/Schematic_6-3.Schematic_6-3_C");
constexpr const TCHAR* kShopTemplateGateWallsPath =
	TEXT("/Game/FactoryGame/Schematics/ResourceSink/ResourceSink_GateWalls.ResourceSink_GateWalls_C");
constexpr const TCHAR* kShopFallbackArchCatPath =
	TEXT("/Game/FactoryGame/Schematics/ResourceSinkShopCategories/SC_RSS_Architecture.SC_RSS_Architecture_C");

constexpr const TCHAR* kDescAutomatedGatePath =
	TEXT("/Game/FactoryGame/Buildable/Building/Doors/Desc_Gate_Automated_8x4.Desc_Gate_Automated_8x4_C");
constexpr const TCHAR* kSubCatDoorsPath =
	TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Walls/SC_Doors.SC_Doors_C");
constexpr const TCHAR* kDescRailroadTrackPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/Train/Track/Desc_RailroadTrack.Desc_RailroadTrack_C");
constexpr const TCHAR* kSubCatTrainsPath =
	TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Transport/SC_Trains.SC_Trains_C");

constexpr const TCHAR* kIconSteel256 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_SteelDrawbridge_256.T_Icon_SteelDrawbridge_256");
constexpr const TCHAR* kIconSteel512 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_SteelDrawbridge_512.T_Icon_SteelDrawbridge_512");
constexpr const TCHAR* kIconAsphalt256 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_AsphaltDrawbridge_256.T_Icon_AsphaltDrawbridge_256");
constexpr const TCHAR* kIconAsphalt512 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_AsphaltDrawbridge_512.T_Icon_AsphaltDrawbridge_512");
constexpr const TCHAR* kIconRail256 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_RailDrawbridge_256.T_Icon_RailDrawbridge_256");
constexpr const TCHAR* kIconRail512 = TEXT("/SatisfactoryDrawbridge/UI/Icons/T_Icon_RailDrawbridge_512.T_Icon_RailDrawbridge_512");

struct FIngredientSpec
{
	const TCHAR* AssetPath;
	int32 Amount;
};

UClass* LoadAndKeepClass(const TCHAR* AssetPath, UClass* ExpectedBase, const TCHAR* Label)
{
	if (!AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	UClass* Loaded = StaticLoadClass(ExpectedBase ? ExpectedBase : UObject::StaticClass(), nullptr, AssetPath);
	if (IsValid(Loaded))
	{
		FSDBModule::KeepAssetAlive(Loaded);
	}
	else
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBContent: Failed to load class '%s' (%s)."), AssetPath, Label);
	}
	return Loaded;
}

#if !UE_SERVER
UTexture2D* LoadAndKeepIcon(const TCHAR* AssetPath, const TCHAR* Label)
{
	if (IsRunningDedicatedServer() || !AssetPath)
	{
		return nullptr;
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, AssetPath);
	if (IsValid(Tex))
	{
		FSDBModule::KeepAssetAlive(Tex);
	}
	else
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBContent: Failed to load icon '%s' (%s)."), AssetPath, Label);
	}
	return Tex;
}
#endif
} // namespace

// ===========================================================================
// Building Descriptors
// ===========================================================================

USDBDesc_SteelDrawbridge::USDBDesc_SteelDrawbridge()
{
	mBuildableClass = ASDBBuildableSteelDrawbridge::StaticClass();
	mUsesDistanceForZooping = false;
	mUseDisplayNameAndDescription = true;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Desc_SteelDrawbridge_Name", "FICSIT Steel Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Desc_SteelDrawbridge_Desc",
		"8m x 16m passive FICSIT steel vehicle drawbridge with grip-metal deck, motorized wire-rope hoist, and reversible built-in Universal Vehicle Path ([R] reverses flow while placing). Snaps nose-to-nose for a synchronized 32m crossing; press [E] to configure Mode or Reverse Road Direction anytime.");
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_ONE;
	mCanBeDiscarded = true;
	mRememberPickUp = false;
	mMenuPriority = 11.0f;
}

USDBDesc_AsphaltDrawbridge::USDBDesc_AsphaltDrawbridge()
{
	mBuildableClass = ASDBBuildableAsphaltDrawbridge::StaticClass();
	mUsesDistanceForZooping = false;
	mUseDisplayNameAndDescription = true;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Desc_AsphaltDrawbridge_Name", "Asphalt Road Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Desc_AsphaltDrawbridge_Desc",
		"8m x 16m passive architectural concrete and asphalt road drawbridge with motorized wire-rope hoist and reversible built-in Universal Vehicle Path ([R] reverses flow while placing). Snaps nose-to-nose for a synchronized 32m highway crossing; press [E] to configure Mode or Reverse Road Direction anytime.");
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_ONE;
	mCanBeDiscarded = true;
	mRememberPickUp = false;
	mMenuPriority = 11.1f;
}

USDBDesc_RailDrawbridge::USDBDesc_RailDrawbridge()
{
	mBuildableClass = ASDBBuildableRailDrawbridge::StaticClass();
	mUsesDistanceForZooping = false;
	mUseDisplayNameAndDescription = true;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Desc_RailDrawbridge_Name", "Railway Bascule Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Desc_RailDrawbridge_Desc",
		"16m x 24m passive FICSIT steel-truss and architectural concrete railway bascule drawbridge with built-in vanilla Monorail Track. Snaps to foundations, open railway ends, or nose-to-nose for a synchronized 48m twin-leaf crossing with dynamic speed-scaled train lookahead.");
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_ONE;
	mCanBeDiscarded = true;
	mRememberPickUp = false;
	mMenuPriority = 14.0f;
}

// ===========================================================================
// Build Gun Recipes
// ===========================================================================

USDBRecipe_SteelDrawbridge::USDBRecipe_SteelDrawbridge()
{
	mDisplayNameOverride = false;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Recipe_SteelDrawbridge_Name", "FICSIT Steel Drawbridge");
	mManufactoringDuration = 1.0f;
	mManualManufacturingMultiplier = 1.0f;
	mManufacturingMenuPriority = 11.0f;
	mProduct.Add(FItemAmount(USDBDesc_SteelDrawbridge::StaticClass(), 1));
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(kBuildGunProducerPath)));
}

USDBRecipe_AsphaltDrawbridge::USDBRecipe_AsphaltDrawbridge()
{
	mDisplayNameOverride = false;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Recipe_AsphaltDrawbridge_Name", "Asphalt Road Drawbridge");
	mManufactoringDuration = 1.0f;
	mManualManufacturingMultiplier = 1.0f;
	mManufacturingMenuPriority = 11.1f;
	mProduct.Add(FItemAmount(USDBDesc_AsphaltDrawbridge::StaticClass(), 1));
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(kBuildGunProducerPath)));
}

USDBRecipe_RailDrawbridge::USDBRecipe_RailDrawbridge()
{
	mDisplayNameOverride = false;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Recipe_RailDrawbridge_Name", "Railway Bascule Drawbridge");
	mManufactoringDuration = 1.0f;
	mManualManufacturingMultiplier = 1.0f;
	mManufacturingMenuPriority = 14.0f;
	mProduct.Add(FItemAmount(USDBDesc_RailDrawbridge::StaticClass(), 1));
	mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(kBuildGunProducerPath)));
}

void USDBUnlockRecipe::SetRecipes(const TArray<TSubclassOf<UFGRecipe>>& InRecipes)
{
	mRecipes = InRecipes;
}

// ===========================================================================
// AWESOME Shop Schematics
// ===========================================================================

USDBSchematic_Shop_VehicleDrawbridges::USDBSchematic_Shop_VehicleDrawbridges()
{
	mType = ESchematicType::EST_ResourceSink;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Shop_VehicleDrawbridges_Name", "Automated Vehicle Drawbridges");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Shop_VehicleDrawbridges_Desc",
		"Unlocks the 8m x 16m FICSIT Steel Drawbridge and Asphalt Road Drawbridge. Features overhead motorized wire-rope hoists, built-in Universal Vehicle Paths, synchronized 32m twin-leaf crossings, Customizer support, and Auto / Always Open / Always Closed modes.");
	mTechTier = 0;
	mMenuPriority = 48.0f;
	mTimeToComplete = 0.0f;
	mDependenciesBlocksSchematicAccess = false;
	mHiddenUntilDependenciesMet = false;
}

USDBSchematic_Shop_RailDrawbridge::USDBSchematic_Shop_RailDrawbridge()
{
	mType = ESchematicType::EST_ResourceSink;
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Shop_RailDrawbridge_Name", "Railway Bascule Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Shop_RailDrawbridge_Desc",
		"Unlocks the monumental 16m x 24m FICSIT Railway Bascule Drawbridge with integrated vanilla Monorail Track, Block/Path signal support, synchronized 48m twin-leaf pairing, and dynamic speed-scaled train lookahead. Requires Tier 6 Monorail Train Technology.");
	mTechTier = 6;
	mMenuPriority = 49.0f;
	mTimeToComplete = 0.0f;
	mDependenciesBlocksSchematicAccess = true;
	mHiddenUntilDependenciesMet = true;
}

// ===========================================================================
// FSDBContentHelper — Idempotent CDO Initialization
// ===========================================================================

void FSDBContentHelper::InitializeAllContent()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet() || !IsInGameThread())
	{
		return;
	}

	// 1. Resolve vanilla Build Menu categories & subcategories
	UClass* SCDoorsClass = LoadAndKeepClass(kSubCatDoorsPath, UFGCategory::StaticClass(), TEXT("SC_Doors"));
	UClass* BCWallsClass = nullptr;
	if (UClass* GateDescCls = LoadAndKeepClass(kDescAutomatedGatePath, UFGBuildDescriptor::StaticClass(), TEXT("Desc_Gate_Automated_8x4")))
	{
		if (const UFGBuildDescriptor* GateCDO = Cast<UFGBuildDescriptor>(GateDescCls->GetDefaultObject()))
		{
			BCWallsClass = GateCDO->mCategory;
			if (!SCDoorsClass && GateCDO->mSubCategories.Num() > 0)
			{
				SCDoorsClass = GateCDO->mSubCategories[0];
			}
		}
	}

	UClass* SCTrainsClass = LoadAndKeepClass(kSubCatTrainsPath, UFGCategory::StaticClass(), TEXT("SC_Trains"));
	UClass* BCTransportClass = nullptr;
	if (UClass* RailDescCls = LoadAndKeepClass(kDescRailroadTrackPath, UFGBuildDescriptor::StaticClass(), TEXT("Desc_RailroadTrack")))
	{
		if (const UFGBuildDescriptor* RailCDO = Cast<UFGBuildDescriptor>(RailDescCls->GetDefaultObject()))
		{
			BCTransportClass = RailCDO->mCategory;
			if (!SCTrainsClass && RailCDO->mSubCategories.Num() > 0)
			{
				SCTrainsClass = RailCDO->mSubCategories[0];
			}
		}
	}

	auto InitDescAndRecipe = [&](
		UFGBuildingDescriptor* DescCDO,
		UFGRecipe* RecipeCDO,
		UClass* CatCls,
		UClass* SubCatCls,
		const TCHAR* Icon256Path,
		const TCHAR* Icon512Path,
		const TCHAR* Label,
		std::initializer_list<FIngredientSpec> Ingredients)
	{
		if (IsValid(DescCDO))
		{
			DescCDO->mCategory = CatCls;
			DescCDO->mSubCategories.Reset();
			if (IsValid(SubCatCls))
			{
				DescCDO->mSubCategories.AddUnique(SubCatCls);
			}
#if !UE_SERVER
			if (!IsRunningDedicatedServer())
			{
				if (UTexture2D* SmallTex = LoadAndKeepIcon(Icon256Path, Label))
				{
					DescCDO->mSmallIcon = SmallTex;
				}
				if (UTexture2D* BigTex = LoadAndKeepIcon(Icon512Path, Label))
				{
					DescCDO->mPersistentBigIcon = BigTex;
				}
			}
#endif
		}
		if (IsValid(RecipeCDO))
		{
			RecipeCDO->mProducedIn.Reset();
			RecipeCDO->mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(kBuildGunProducerPath)));
			RecipeCDO->mIngredients.Reset();
			for (const FIngredientSpec& Spec : Ingredients)
			{
				if (UClass* ItemCls = LoadAndKeepClass(Spec.AssetPath, UFGItemDescriptor::StaticClass(), Label))
				{
					RecipeCDO->mIngredients.Add(FItemAmount(ItemCls, Spec.Amount));
				}
			}
		}
	};

	InitDescAndRecipe(
		GetMutableDefault<USDBDesc_SteelDrawbridge>(),
		GetMutableDefault<USDBRecipe_SteelDrawbridge>(),
		BCWallsClass,
		SCDoorsClass,
		kIconSteel256,
		kIconSteel512,
		TEXT("SteelDrawbridge"),
		{
			{kDescSteelBeamPath, 12},
			{kDescReinforcedPlatePath, 8},
			{kDescCablePath, 8},
			{kDescRotorPath, 4},
			{kDescCementPath, 12},
		});

	InitDescAndRecipe(
		GetMutableDefault<USDBDesc_AsphaltDrawbridge>(),
		GetMutableDefault<USDBRecipe_AsphaltDrawbridge>(),
		BCWallsClass,
		SCDoorsClass,
		kIconAsphalt256,
		kIconAsphalt512,
		TEXT("AsphaltDrawbridge"),
		{
			{kDescCementPath, 24},
			{kDescSteelBeamPath, 10},
			{kDescCablePath, 8},
			{kDescRotorPath, 4},
			{kDescEncasedBeamPath, 6},
		});

	InitDescAndRecipe(
		GetMutableDefault<USDBDesc_RailDrawbridge>(),
		GetMutableDefault<USDBRecipe_RailDrawbridge>(),
		BCTransportClass,
		SCTrainsClass,
		kIconRail256,
		kIconRail512,
		TEXT("RailDrawbridge"),
		{
			{kDescEncasedBeamPath, 16},
			{kDescSteelPipePath, 16},
			{kDescHeavyModFramePath, 8},
			{kDescCementPath, 24},
			{kDescMotorPath, 4},
			{kDescCablePath, 16},
		});

	// 2. Configure AWESOME Shop Schematics
	UClass* CouponCls = LoadAndKeepClass(kDescCouponPath, UFGItemDescriptor::StaticClass(), TEXT("Desc_ResourceSinkCoupon"));
	UClass* UnlockRecipeBPCls = LoadAndKeepClass(kUnlockRecipeBPPath, UFGUnlockRecipe::StaticClass(), TEXT("BP_UnlockRecipe"));
	UClass* GateWallsTemplateCls = LoadAndKeepClass(kShopTemplateGateWallsPath, UFGSchematic::StaticClass(), TEXT("ResourceSink_GateWalls"));
	UClass* FallbackShopCatCls = LoadAndKeepClass(kShopFallbackArchCatPath, UFGSchematicCategory::StaticClass(), TEXT("SC_RSS_Architecture"));

	auto ConfigureShopPack = [&](
		UFGSchematic* SchemCDO,
		int32 CouponCost,
		const TCHAR* Icon256Path,
		const TCHAR* Icon512Path,
		const TArray<TSubclassOf<UFGRecipe>>& Recipes,
		const TCHAR* Label)
	{
		if (!IsValid(SchemCDO))
		{
			return;
		}
		SchemCDO->mType = ESchematicType::EST_ResourceSink;
		SchemCDO->mCost.Reset();
		if (IsValid(CouponCls))
		{
			SchemCDO->mCost.Add(FItemAmount(CouponCls, CouponCost));
		}

		SchemCDO->mSubCategories.Reset();
		if (IsValid(GateWallsTemplateCls))
		{
			if (const UFGSchematic* TemplateCDO = Cast<UFGSchematic>(GateWallsTemplateCls->GetDefaultObject()))
			{
				SchemCDO->mSchematicCategory = TemplateCDO->mSchematicCategory;
				SchemCDO->mSubCategories = TemplateCDO->mSubCategories;
			}
		}
		if (!SchemCDO->mSchematicCategory && IsValid(FallbackShopCatCls))
		{
			SchemCDO->mSchematicCategory = FallbackShopCatCls;
		}

		UClass* UnlockCls = IsValid(UnlockRecipeBPCls) ? UnlockRecipeBPCls : USDBUnlockRecipe::StaticClass();
		UFGUnlockRecipe* UnlockObj = nullptr;
		if (SchemCDO->mUnlocks.Num() == 1 && IsValid(SchemCDO->mUnlocks[0]) && SchemCDO->mUnlocks[0]->IsA(UnlockCls))
		{
			UnlockObj = Cast<UFGUnlockRecipe>(SchemCDO->mUnlocks[0]);
		}
		else
		{
			UnlockObj = NewObject<UFGUnlockRecipe>(SchemCDO, UnlockCls);
		}
		if (IsValid(UnlockObj))
		{
			FSDBModule::KeepAssetAlive(UnlockObj);
			UnlockObj->mRecipes = Recipes;
			SchemCDO->mUnlocks.Reset();
			SchemCDO->mUnlocks.Add(UnlockObj);
		}

#if WITH_EDITORONLY_DATA
		SchemCDO->mIncludeInBuilds = EIncludeInBuilds::IIB_PublicBuilds;
#endif
#if !UE_SERVER
		if (!IsRunningDedicatedServer())
		{
			if (UTexture2D* SmallTex = LoadAndKeepIcon(Icon256Path, Label))
			{
				SchemCDO->mSmallSchematicIcon = SmallTex;
			}
			if (UTexture2D* BigTex = LoadAndKeepIcon(Icon512Path, Label))
			{
				SchemCDO->mSchematicIcon.SetResourceObject(BigTex);
				SchemCDO->mSchematicIcon.SetImageSize(FVector2f(512.0f, 512.0f));
				SchemCDO->mSchematicIcon.DrawAs = ESlateBrushDrawType::Image;
			}
		}
#endif
	};

	ConfigureShopPack(
		GetMutableDefault<USDBSchematic_Shop_VehicleDrawbridges>(),
		4,
		kIconSteel256,
		kIconSteel512,
		{USDBRecipe_SteelDrawbridge::StaticClass(), USDBRecipe_AsphaltDrawbridge::StaticClass()},
		TEXT("Shop_VehicleDrawbridges"));

	USDBSchematic_Shop_RailDrawbridge* RailSchemCDO = GetMutableDefault<USDBSchematic_Shop_RailDrawbridge>();
	ConfigureShopPack(
		RailSchemCDO,
		6,
		kIconRail256,
		kIconRail512,
		{USDBRecipe_RailDrawbridge::StaticClass()},
		TEXT("Shop_RailDrawbridge"));

	// Gate Railway Bascule Drawbridge AWESOME Shop pack directly behind Tier 6 Monorail Train Technology
	// using vanilla UFGSchematicPurchasedDependency / BP_SchematicPurchasedDependency_C (no custom subclass!).
	if (IsValid(RailSchemCDO))
	{
		UClass* DepBPCls = LoadAndKeepClass(
			kSchematicDepBPPath, UFGSchematicPurchasedDependency::StaticClass(), TEXT("BP_SchematicPurchasedDependency"));
		UClass* MonorailSchemCls = LoadAndKeepClass(
			kSchematicMonorailPath, UFGSchematic::StaticClass(), TEXT("Schematic_6-3"));

		UClass* DepClass = IsValid(DepBPCls) ? DepBPCls : UFGSchematicPurchasedDependency::StaticClass();
		UFGSchematicPurchasedDependency* DepObj = nullptr;
		if (RailSchemCDO->mSchematicDependencies.Num() == 1
			&& IsValid(RailSchemCDO->mSchematicDependencies[0])
			&& RailSchemCDO->mSchematicDependencies[0]->IsA(DepClass))
		{
			DepObj = Cast<UFGSchematicPurchasedDependency>(RailSchemCDO->mSchematicDependencies[0]);
		}
		else
		{
			DepObj = NewObject<UFGSchematicPurchasedDependency>(RailSchemCDO, DepClass);
		}
		if (IsValid(DepObj))
		{
			FSDBModule::KeepAssetAlive(DepObj);
			DepObj->mSchematics.Reset();
			if (IsValid(MonorailSchemCls))
			{
				DepObj->mSchematics.Add(TSubclassOf<UFGSchematic>(MonorailSchemCls));
			}
			DepObj->mRequireAllSchematicsToBePurchased = true;
			RailSchemCDO->mSchematicDependencies.Reset();
			RailSchemCDO->mSchematicDependencies.Add(DepObj);
		}
	}

	UE_LOG(LogSatisfactoryDrawbridge, Log,
		TEXT("SDBContent: Initialized 3 Drawbridge buildables and 2 AWESOME Shop schematics (Vehicle=4 Coupons, Rail=6 Coupons gated by Schematic_6-3)."));
}

// ===========================================================================
// USDBGameInstanceModule
// ===========================================================================

USDBGameInstanceModule::USDBGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.AddUnique(USDBDrawbridgeRCO::StaticClass());
}

// ===========================================================================
// USDBGameWorldModule
// ===========================================================================

USDBGameWorldModule::USDBGameWorldModule()
{
	bRootModule = true;
	mSchematics.AddUnique(USDBSchematic_Shop_VehicleDrawbridges::StaticClass());
	mSchematics.AddUnique(USDBSchematic_Shop_RailDrawbridge::StaticClass());
}

void USDBGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::CONSTRUCTION || Phase == ELifecyclePhase::INITIALIZATION)
	{
		ASDBBuildableDrawbridgeBase::ConfigureCDOVisuals();
		ASDBBuildableRailDrawbridge::ConfigureCDOVisuals();
		FSDBContentHelper::InitializeAllContent();
	}

	Super::DispatchLifecycleEvent(Phase);
}
