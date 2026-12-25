#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSatisfactoryDrawbridge, Log, All);

class FSDBModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/**
	 * Roots post-startup LoadObject/LoadClass assets held by native CDOs via FGCObject
	 * so UE 5.6 CloseDisregardForGC never sweeps them across level transitions.
	 */
	static void KeepAssetAlive(UObject* Object);
};
