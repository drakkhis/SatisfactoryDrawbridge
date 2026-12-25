#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFoundation.h"
#include "Buildables/SDBDrawbridgeCore.h"
#include "Hologram/FGFoundationHologram.h"
#include "SDBBuildableDrawbridge.generated.h"

class AFGCharacterPlayer;
class AFGVehiclePathNode;
class AFGVehiclePathSegment;
class UBoxComponent;
class UFGBuildGunModeDescriptor;
class UFGHologramBuildModeDescriptor;
class UFGVehicleDetectionComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPrimitiveComponent;
class USceneComponent;
class USplineComponent;
class USplineMeshComponent;
class UStaticMeshComponent;
struct FVehiclePathVisualizationHandle;

/**
 * Custom foundation-snapping hologram for 8m x 16m FICSIT Steel & Asphalt Road Drawbridges.
 * - Snaps flush (Z top aligned) to any 1m/2m/4m foundation edge with 90-degree scroll rotation.
 * - Snapping onto the far (+X) landing tip of another Vehicle Drawbridge automatically defaults
 *   to 180-degree nose-to-nose placement for an instant 32m synchronized twin-leaf crossing.
 * - Supports Default (Outward: Gantry -> Far Bank) and Reversed (Inward: Far Bank -> Gantry)
 *   built-in Universal Vehicle Path flow via [R].
 */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBDrawbridgeHologram : public AFGFoundationHologram
{
	GENERATED_BODY()

public:
	ASDBDrawbridgeHologram();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetMaterialState(EHologramMaterialState state) override;
	virtual bool TrySnapToActor(const FHitResult& hitResult) override;
	virtual void SetHologramLocationAndRotation(const FHitResult& hitResult) override;
	virtual void GetSupportedBuildModes_Implementation(
		TArray<TSubclassOf<UFGBuildGunModeDescriptor>>& out_buildmodes) const override;
	virtual void OnBuildModeChanged(TSubclassOf<UFGHologramBuildModeDescriptor> buildMode) override;
	virtual TSubclassOf<UFGHologramBuildModeDescriptor> SampleBuildGunMode(AFGBuildable* buildable) const override;
	virtual bool IsInZoopBuildMode() const override { return false; }
	virtual int32 GetRotationStep() const override { return 90; }
	virtual bool CanNudgeHologram() const override { return true; }

protected:
	virtual void ConfigureActor(AFGBuildable* inBuildable) const override;
	virtual void SerializeConstructMessage(FArchive& ar, FNetConstructionID id) override;

	bool ComputeEffectivePreviewReversed() const;
	void RebuildDirectionPreview(bool bForce = false);

	UPROPERTY(Replicated)
	bool mReversedPathDirection = false;

	UPROPERTY(Transient)
	TObjectPtr<USplineComponent> mPathPreviewSpline;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> mPreviewSplineMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> mPreviewOriginalMaterials;

	TSharedPtr<FVehiclePathVisualizationHandle> mActivePathVisualizationHandle;
	bool mLastPreviewReversed = false;
	bool mHasBuiltDirectionPreview = false;
};

/**
 * Base class for 8m wide x 16m long passive (0 MW) FICSIT Automated Vehicle Drawbridges.
 * - Permanent invisible WorldStatic roadway floor blocks VehicleWheelQuery & BuildGun so
 *   Satisfactory 1.2 Vehicle Paths validate, route, and survive save reloads even when raised,
 *   while ignoring Pawns so Pioneers never walk on invisible air.
 * - Spawns persistent Front & Back AFGVehiclePathNode snap points connected by a built-in
 *   straight Universal Vehicle Path segment (direction selectable with [R]).
 * - Automatically pairs nose-to-nose with a second Vehicle Drawbridge for a synchronized 32m
 *   twin-leaf crossing (shared center path node, synced detection & [E] mode cycling).
 * - Overrides ApplyCustomizationData_Native to explicitly push Customizer swatch data onto
 *   both mFrameMesh and the moving mLeafMesh across live painting, replication, and save/load.
 */
UCLASS(Abstract)
class SATISFACTORYDRAWBRIDGE_API ASDBBuildableDrawbridgeBase : public AFGBuildableFoundation
{
	GENERATED_BODY()

public:
	ASDBBuildableDrawbridgeBase();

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
	virtual void GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const override;
	virtual void Dismantle_Implementation() override;
	// End IFGDismantleInterface

	virtual bool IsUseable_Implementation() const override { return true; }
	virtual void OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state) override;
	virtual FText GetLookAtDecription_Implementation(
		AFGCharacterPlayer* byCharacter,
		const FUseState& state) const override;

	virtual bool CanUseFactoryClipboard_Implementation() override { return false; }

	/** Loads and roots static meshes, path classes & beacon materials on both Vehicle Drawbridge CDOs. */
	static void ConfigureCDOVisuals();
	static void ConfigureCDOVisualsFor(ASDBBuildableDrawbridgeBase* TargetCDO);

	uint8 GetDrawbridgeModeRaw() const { return mDrawbridgeModeRaw; }
	bool IsTargetOpen() const { return mTargetOpen; }
	bool IsPathDirectionReversed() const { return mReversedPathDirection; }
	void SetPathDirectionReversed(bool bReversed) { mReversedPathDirection = bReversed; }
	const TCHAR* GetDrawbridgeLabel() const { return mDrawbridgeLabel; }

	void SetDrawbridgeModeAuthoritative(uint8 NewModeRaw, bool bSyncPartner = true);
	void ReverseRoadDirectionAuthoritative(bool bSyncPartner = true);

	AFGVehiclePathNode* GetFrontPathNode() const { return mFrontPathNode; }
	AFGVehiclePathNode* GetBackPathNode() const { return mBackPathNode; }
	AFGVehiclePathSegment* GetBuiltInPathSegment() const { return mBuiltInPathSegment; }
	ASDBBuildableDrawbridgeBase* GetPartnerDrawbridge() const { return mPartnerDrawbridge.Get(); }

	bool IsLocalPresenceDetected() const;
	void LinkFacingPartner(ASDBBuildableDrawbridgeBase* Partner);
	void UnlinkFacingPartner(ASDBBuildableDrawbridgeBase* Partner, bool bTransferBackNodeOwnership);
	void ApplySyncedModeFromPartner(uint8 NewModeRaw);

protected:
	void ApplyCachedVisualMeshes();
	void ApplyCollisionPolicy();
	void ApplyModeVisualFeedback();
	void PushCustomizationToMeshes(const FFactoryCustomizationData& CustomizationData);
	void ApplyKinematics(float SmoothedAlpha, bool bUpdateClientCosmetics);

	/** Prunes stale partner refs and bidirectionally re-links any nose-to-nose partner (safe on BeginPlay & PostLoadGame). */
	void RefreshPartnerLink();
	void EnsureBuiltInVehiclePath();
	void CreateOrAdoptBuiltInSegment(bool bRefreshVisualization);
	void CleanupBuiltInVehiclePathOnDismantle();
	ASDBBuildableDrawbridgeBase* FindFacingPartnerDrawbridge() const;

	void HandleVehicleOverlapChanged(bool bIsOverlapping);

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
	void OnRep_DrawbridgeMode();

	UFUNCTION()
	void OnRep_TargetOpen();

	UFUNCTION()
	void OnRep_ReversedPathDirection();

	const TCHAR* mFrameMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Steel_Frame.SM_SDB_Drawbridge_Steel_Frame");
	const TCHAR* mLeafMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Steel_Leaf.SM_SDB_Drawbridge_Steel_Leaf");
	const TCHAR* mDrawbridgeLabel = TEXT("FICSIT Steel Drawbridge");

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UStaticMeshComponent> mFrameMesh;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UBoxComponent> mVehiclePathFloorBox;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<USceneComponent> mLeafPivot;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UStaticMeshComponent> mLeafMesh;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UBoxComponent> mLeafDeckCollisionBox;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UStaticMeshComponent> mHoistDrumMesh;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UStaticMeshComponent> mCableMeshLeft;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UStaticMeshComponent> mCableMeshRight;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UPointLightComponent> mBeaconLightLeft;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UPointLightComponent> mBeaconLightRight;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UFGVehicleDetectionComponent> mVehicleDetector;

	UPROPERTY(VisibleDefaultsOnly, Category = "SatisfactoryDrawbridge|Vehicle")
	TObjectPtr<UBoxComponent> mPawnDetector;

	UPROPERTY(SaveGame, Replicated)
	TObjectPtr<AFGVehiclePathNode> mFrontPathNode;

	UPROPERTY(SaveGame, Replicated)
	TObjectPtr<AFGVehiclePathNode> mBackPathNode;

	UPROPERTY(SaveGame)
	bool mOwnsBackPathNode = true;

	UPROPERTY(SaveGame, Replicated)
	TObjectPtr<AFGVehiclePathSegment> mBuiltInPathSegment;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_ReversedPathDirection)
	bool mReversedPathDirection = false;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_DrawbridgeMode)
	uint8 mDrawbridgeModeRaw = 0;

	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_TargetOpen)
	bool mTargetOpen = false;

private:
	SDBDrawbridgeCore::FDrawbridgeAutoState mAutoState{};
	float mOpenProgress = 0.0f;
	bool mInitializedPose = false;
	bool mVehicleOverlappingFlag = false;
	bool mCleanedUpPathOnDismantle = false;
	int32 mBeaconMaterialSlotIndex = INDEX_NONE;
	double mLastHoistSfxSec = -10.0;

	TWeakObjectPtr<ASDBBuildableDrawbridgeBase> mPartnerDrawbridge;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<APawn>> mOverlappingPawns;
};

/** 8m x 16m FICSIT Industrial Steel & Grip-Metal Automated Vehicle Drawbridge. */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBBuildableSteelDrawbridge : public ASDBBuildableDrawbridgeBase
{
	GENERATED_BODY()

public:
	ASDBBuildableSteelDrawbridge();
};

/** 8m x 16m Poured Concrete & Weathered Asphalt Road Automated Vehicle Drawbridge. */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API ASDBBuildableAsphaltDrawbridge : public ASDBBuildableDrawbridgeBase
{
	GENERATED_BODY()

public:
	ASDBBuildableAsphaltDrawbridge();
};
