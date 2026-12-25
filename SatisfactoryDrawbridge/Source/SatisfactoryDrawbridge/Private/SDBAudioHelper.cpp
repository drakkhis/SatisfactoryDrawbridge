#include "SDBAudioHelper.h"

#include "SDBModule.h"

#if !UE_SERVER
#include "CoreGlobals.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#endif

namespace
{
#if !UE_SERVER
TMap<FString, TWeakObjectPtr<USoundBase>> GCachedDrawbridgeSounds;
TWeakObjectPtr<USoundAttenuation> GVehicleAttenuation;
TWeakObjectPtr<USoundAttenuation> GRailAttenuation;

USoundBase* LoadAndKeepSound(const TCHAR* AssetPath)
{
	if (!AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	const FString Key(AssetPath);
	if (TWeakObjectPtr<USoundBase>* Found = GCachedDrawbridgeSounds.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	USoundBase* Loaded = LoadObject<USoundBase>(nullptr, AssetPath);
	if (!IsValid(Loaded))
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBAudioHelper: Failed to load sound '%s'."), AssetPath);
		return nullptr;
	}
	FSDBModule::KeepAssetAlive(Loaded);
	GCachedDrawbridgeSounds.Add(Key, Loaded);
	return Loaded;
}

USoundAttenuation* GetOrCreateAttenuation(bool bIsRailScale)
{
	TWeakObjectPtr<USoundAttenuation>& Slot = bIsRailScale ? GRailAttenuation : GVehicleAttenuation;
	if (Slot.IsValid())
	{
		return Slot.Get();
	}
	USoundAttenuation* Att = NewObject<USoundAttenuation>(GetTransientPackage());
	if (IsValid(Att))
	{
		Att->Attenuation.bAttenuate = true;
		Att->Attenuation.bSpatialize = true;
		Att->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Att->Attenuation.AttenuationShapeExtents = FVector(bIsRailScale ? 1600.0f : 900.0f, 0.0f, 0.0f);
		Att->Attenuation.FalloffDistance = bIsRailScale ? 5500.0f : 3500.0f;
		Att->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
		FSDBModule::KeepAssetAlive(Att);
		Slot = Att;
	}
	return Att;
}
#endif
} // namespace

void FSDBAudioHelper::PlayOneShotAtLocation(
	UWorld* World,
	const TCHAR* SoundAssetPath,
	const FVector& WorldLocation,
	bool bIsRailScale,
	float VolumeMultiplier,
	float PitchMultiplier)
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet() || !IsValid(World))
	{
		return;
	}
	USoundBase* Sound = LoadAndKeepSound(SoundAssetPath);
	if (!IsValid(Sound))
	{
		return;
	}
	USoundAttenuation* Attenuation = GetOrCreateAttenuation(bIsRailScale);
	UGameplayStatics::PlaySoundAtLocation(
		World,
		Sound,
		WorldLocation,
		VolumeMultiplier,
		PitchMultiplier,
		0.0f,
		Attenuation);
#else
	(void)World;
	(void)SoundAssetPath;
	(void)WorldLocation;
	(void)bIsRailScale;
	(void)VolumeMultiplier;
	(void)PitchMultiplier;
#endif
}
