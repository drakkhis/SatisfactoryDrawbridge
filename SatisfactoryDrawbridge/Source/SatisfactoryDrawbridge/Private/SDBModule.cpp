#include "SDBModule.h"

#include "CoreGlobals.h"
#include "UObject/GCObject.h"

DEFINE_LOG_CATEGORY(LogSatisfactoryDrawbridge);

namespace
{
class FSDBAssetRooter final : public FGCObject
{
public:
	void Add(UObject* Object)
	{
		if (IsValid(Object))
		{
			KeepAliveObjects.AddUnique(Object);
		}
	}

	void Reset()
	{
		KeepAliveObjects.Reset();
	}

	virtual void AddReferencedObjects(FReferenceCollector& Collector) override
	{
		Collector.AddReferencedObjects(KeepAliveObjects);
	}

	virtual FString GetReferencerName() const override
	{
		return TEXT("FSDBAssetRooter");
	}

private:
	TArray<TObjectPtr<UObject>> KeepAliveObjects;
};

TUniquePtr<FSDBAssetRooter> GSDBAssetRooter;
} // namespace

void FSDBModule::StartupModule()
{
	UE_LOG(LogSatisfactoryDrawbridge, Log, TEXT("SatisfactoryDrawbridge module started (pure native buildables, zero native hooks)."));
}

void FSDBModule::ShutdownModule()
{
	if (GSDBAssetRooter)
	{
		GSDBAssetRooter->Reset();
		GSDBAssetRooter.Reset();
	}
	UE_LOG(LogSatisfactoryDrawbridge, Log, TEXT("SatisfactoryDrawbridge module shut down cleanly."));
}

void FSDBModule::KeepAssetAlive(UObject* Object)
{
	if (!IsValid(Object) || IsRunningCommandlet() || IsEngineExitRequested() || !IsInGameThread())
	{
		return;
	}
	if (!GSDBAssetRooter)
	{
		GSDBAssetRooter = MakeUnique<FSDBAssetRooter>();
	}
	GSDBAssetRooter->Add(Object);
}

IMPLEMENT_MODULE(FSDBModule, SatisfactoryDrawbridge)
