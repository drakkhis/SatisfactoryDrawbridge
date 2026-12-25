#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * Lightweight client-only 3D spatialized USoundWave playback helper for drawbridge SFX.
 * Compiles to a no-op on Dedicated Servers and roots cached USoundBase + USoundAttenuation
 * objects via FSDBModule::KeepAssetAlive.
 */
class FSDBAudioHelper
{
public:
	static void PlayOneShotAtLocation(
		UWorld* World,
		const TCHAR* SoundAssetPath,
		const FVector& WorldLocation,
		bool bIsRailScale = false,
		float VolumeMultiplier = 1.0f,
		float PitchMultiplier = 1.0f);
};
