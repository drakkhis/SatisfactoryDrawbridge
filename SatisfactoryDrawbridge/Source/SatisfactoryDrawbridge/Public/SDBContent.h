#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "SDBContent.generated.h"

/**
 * Friend helper class granted access via AccessTransformers.ini to configure
 * descriptors, recipes, AWESOME Shop schematics, and UFGSchematicPurchasedDependency cleanly.
 */
class FSDBContentHelper
{
public:
	static void InitializeAllContent();
};

// --- Building Descriptors ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBDesc_SteelDrawbridge : public UFGBuildingDescriptor
{
	GENERATED_BODY()
public:
	USDBDesc_SteelDrawbridge();
};

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBDesc_AsphaltDrawbridge : public UFGBuildingDescriptor
{
	GENERATED_BODY()
public:
	USDBDesc_AsphaltDrawbridge();
};

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBDesc_RailDrawbridge : public UFGBuildingDescriptor
{
	GENERATED_BODY()
public:
	USDBDesc_RailDrawbridge();
};

// --- Build Gun Recipes ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBRecipe_SteelDrawbridge : public UFGRecipe
{
	GENERATED_BODY()
public:
	USDBRecipe_SteelDrawbridge();
};

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBRecipe_AsphaltDrawbridge : public UFGRecipe
{
	GENERATED_BODY()
public:
	USDBRecipe_AsphaltDrawbridge();
};

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBRecipe_RailDrawbridge : public UFGRecipe
{
	GENERATED_BODY()
public:
	USDBRecipe_RailDrawbridge();
};

// --- Concrete Fallback UFGUnlockRecipe (UFGUnlockRecipe base class is Abstract) ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBUnlockRecipe : public UFGUnlockRecipe
{
	GENERATED_BODY()
public:
	void SetRecipes(const TArray<TSubclassOf<UFGRecipe>>& InRecipes);
};

// --- AWESOME Shop Schematics ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBSchematic_Shop_VehicleDrawbridges : public UFGSchematic
{
	GENERATED_BODY()
public:
	USDBSchematic_Shop_VehicleDrawbridges();
};

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBSchematic_Shop_RailDrawbridge : public UFGSchematic
{
	GENERATED_BODY()
public:
	USDBSchematic_Shop_RailDrawbridge();
};

// --- Root SML GameInstanceModule (auto-registers multiplayer RCOs) ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	USDBGameInstanceModule();
};

// --- Root SML GameWorldModule ---

UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	USDBGameWorldModule();

	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
