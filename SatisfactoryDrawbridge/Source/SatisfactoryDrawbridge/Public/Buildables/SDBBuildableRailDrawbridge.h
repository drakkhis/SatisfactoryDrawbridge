#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFoundation.h"
#include "Buildables/FGBuildableRailroadTrack.h"
#include "Buildables/SDBDrawbridgeCore.h"
#include "Hologram/FGFoundationHologram.h"
#include "SDBBuildableRailDrawbridge.generated.h"

class AFGCharacterPlayer;
class UBoxComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class UFGRailroadTrackConnectionComponent;

/**
 * Invisible native integrated railroad track owned by ASDBBuildableRailDrawbridge.
 * - Registers a full 24m straight track segment with AFGRailroadSubsystem so vanilla
 *   Build_RailroadTrack_C splines, switches, third-rail power, Block/Path signals, and
 *   automated Train Timetables snap and route seamlessly across the drawbridge even when raised.
 * - Cannot be dismantled independently of its parent Railway Bascule Drawbridge (mIsOwnedByPlatform
 *   = true, CanDismantle = false, GetDismantleRefundReturnsMultiplier = 0).
 * - Suppresses ghost spline meshes so only the moving bascule leaf carries the visible vanilla
 *   SM_TrainTrack_02 monorail aloft, and ignores ECC_Pawn/ECC_Vehicle so Pioneers never walk on air.
 */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBRailDrawbridgeTrack : public AFGBuildableRailroadTrack
{
	GENERATED_BODY()

public:
	ASDBRailDrawbridgeTrack();

	virtual void BeginPlay() override;
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override;
	virtual bool CanDismantle_Implementation() const override { return false; }
	virtual int32 GetDismantleRefundReturnsMultiplier() const override { return 0; }
	virtual bool DoesContainLightweightInstances_Native() const override { return false; }
	virtual TArray<FInstanceData> GetActorLightweightInstanceData_Implementation() const override { return {}; }

	void ConfigureStraightSpan(float LengthCm);
	void ApplyInvisibleTrackCollisionPolicy();
	static void ConfigureCDOFromVanillaIntegratedTrack();

private:
	void ApplyInvisibleTrackCollisionAndVisuals();
};

/**
 * Custom foundation- & track-snapping hologram for the 16m wide x 24m long
 * FICSIT Railway Bascule Drawbridge.
 * - Snaps directly onto open vanilla Railroad Track endpoints (scroll flips gantry bank).
 * - Snaps flush (Z top aligned) to any 1m/2m/4m foundation edge with 90-degree scroll rotation.
 * - Snapping onto the far (+X) tip of another Railway Drawbridge defaults immediately to
 *   180-degree nose-to-nose placement for an instant 48m synchronized twin-leaf crossing.
 */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBRailDrawbridgeHologram : public AFGFoundationHologram
{
	GENERATED_BODY()

public:
	ASDBRailDrawbridgeHologram();

	virtual void BeginPlay() override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;
	virtual bool IsInZoopBuildMode() const override { return false; }
	virtual int32 GetRotationStep() const override { return 90; }
	virtual bool CanNudgeHologram() const override { return true; }
};

/**
 * Monumental 16m wide x 24m long FICSIT Railway Bascule Drawbridge (passive / 0 MW).
 * - Spawns an invisible built-in 24m ASDBRailDrawbridgeTrack at Z = +50 cm (auto-welds onto
 *   adjacent vanilla tracks and nose-to-nose paired 48m twin-leaf partners).
 * - Mounts two real vanilla SM_TrainTrack_02 components (with MI_Tack_01_NoDeform) directly onto
 *   mLeafPivot so the moving monorail track matches vanilla Satisfactory pixel-for-pixel.
 * - Dynamic speed-scaled approach lookahead guarantees full touchdown >= 1.60s before arrival
 *   for 120 km/h - 200 km/h trains, plus approaching Pioneers on foot.
 * - Overrides ApplyCustomizationData_Native to explicitly push Customizer swatch data onto
 *   both mFrameMesh and mLeafMesh (excluding vanilla track meshes) across paint, replication, and save/load.
 */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBBuildableRailDrawbridge : public AFGBuildableFoundation
{
	GENERATED_BODY()

public:
	ASDBBuildableRailDrawbridge();

	virtual void PostInitProperties() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override;

	// Begin IFGColorInterface
	virtual void ApplyCustomizationData_Native(const FFactoryCustomizationData& customizationData) override;
	// End IFGColorInterface

	// Begin IFGDismantleInterface
	virtual bool CanDismantle_Implementation() const override;
	virtual void GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const override;
	virtual void Dismantle_Implementation() override;
	// End IFGDismantleInterface

	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(
		AFGCharacterPlayer* byCharacter,
		const FUseState& state) const override;

	virtual bool CanUseFactoryClipboard_Implementation() override { return false; }

	static void ConfigureCDOVisuals();

	uint8 GetDrawbridgeModeRaw() const { return mDrawbridgeModeRaw; }
	bool IsTargetOpen() const { return mTargetOpen; }
	ASDBRailDrawbridgeTrack* GetRailroadTrack() const { return mRailroadTrack; }
	ASDBBuildableRailDrawbridge* GetPartnerDrawbridge() const { return mPartnerDrawbridge.Get(); }

	bool IsLocalPresenceDetected() const;
	void LinkFacingPartner(ASDBBuildableRailDrawbridge* Partner);
	void UnlinkFacingPartner(ASDBBuildableRailDrawbridge* Partner);
	void ApplySyncedModeFromPartner(uint8 NewModeRaw);

protected:
	void ApplyCachedVisualMeshes();
	void ApplyCollisionPolicy();
	void ApplyModeVisualFeedback();
	void PushCustomizationToMeshes(const FFactoryCustomizationData& CustomizationData);
	void ApplyKinematics(float SmoothedAlpha, bool bUpdateClientCosmetics);

	void RefreshPartnerLink();
	void EnsureBuiltInRailroadTrack();
	void TryConnectTrackEndpoints();
	void CleanupBuiltInTrackOnDismantle();
	ASDBBuildableRailDrawbridge* FindFacingPartnerDrawbridge() const;
	bool HasApproachingOrPresentTrain() const;

	UFUNCTION()
	void HandlePawnOverlapBegin(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandlePawnOverlapEnd(
		UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION()
	void OnRep_RailroadTrack();

	UFUNCTION()
	void OnRep_DrawbridgeMode();

	UFUNCTION()
	void OnRep_TargetOpen();

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mFrameMesh;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<USceneComponent> mLeafPivot;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mLeafMesh;

	/** Two real vanilla SM_TrainTrack_02 sections (MI_Tack_01_NoDeform) attached to mLeafPivot (22.60m total). */
	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mLeafTrackMeshA;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mLeafTrackMeshB;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UBoxComponent> mLeafDeckCollisionBox;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mHoistDrumMesh;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mCableMeshLeft;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UStaticMeshComponent> mCableMeshRight;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UPointLightComponent> mBeaconLightLeft;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UPointLightComponent> mBeaconLightRight;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Rail")
	TObjectPtr<UBoxComponent> mPawnDetector;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_RailroadTrack)
	TObjectPtr<ASDBRailDrawbridgeTrack> mRailroadTrack;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_DrawbridgeMode)
	uint8 mDrawbridgeModeRaw = 0;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_TargetOpen)
	bool mTargetOpen = false;

private:
	SDBDrawbridgeCore::FDrawbridgeAutoState mAutoState{};
	float mOpenProgress = 0.0f;
	bool mInitializedPose = false;
	bool mCleanedUpTrackOnDismantle = false;
	int32 mBeaconMaterialSlotIndex = INDEX_NONE;
	double mLastHoistSfxSec = -10.0;

	TWeakObjectPtr<ASDBBuildableRailDrawbridge> mPartnerDrawbridge;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APawn>> mOverlappingPawns;
};
