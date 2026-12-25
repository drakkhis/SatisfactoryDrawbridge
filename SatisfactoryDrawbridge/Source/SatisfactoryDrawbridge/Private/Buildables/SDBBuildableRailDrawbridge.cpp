#include "Buildables/SDBBuildableRailDrawbridge.h"

#include "SDBAudioHelper.h"
#include "SDBModule.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FactoryGame.h"
#include "FGCharacterPlayer.h"
#include "FGFactoryColoringTypes.h"
#include "FGPlayerController.h"
#include "FGRailroadSubsystem.h"
#include "FGRailroadTrackConnectionComponent.h"
#include "FGRailroadVehicle.h"
#include "FGRailroadVehicleMovementComponent.h"
#include "FGSplineCollisionComponent.h"
#include "FGSwatchGroup.h"
#include "FGTrain.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

namespace
{
// 16m wide x 24m long Railway Bascule Drawbridge geometry constants (cm)
constexpr float kRailWidthCm = 1600.0f;
constexpr float kRailDepthCm = 2400.0f;
constexpr float kRailHeightCm = 100.0f;
constexpr float kRailTrackSurfaceZCm = 50.0f;

constexpr float kRailPivotXCm = -1060.0f;
constexpr float kRailPivotZCm = 20.0f;
constexpr float kRailHoistXCm = -1100.0f;
constexpr float kRailHoistZCm = 1140.0f;
constexpr float kRailCableYCm = 415.0f;
constexpr float kRailLeafCableAnchorXCm = 1180.0f;
constexpr float kRailLeafCableAnchorZCm = 310.0f;
constexpr float kRailCableBaseLengthCm = 1200.0f;
constexpr float kRailLeafTrackScaleX = 2260.0f / 2400.0f; // Two 12m SM_TrainTrack_02 segments -> exact 22.60m leaf span

constexpr const TCHAR* kRailFrameMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_RailDrawbridge_Frame.SM_SDB_RailDrawbridge_Frame");
constexpr const TCHAR* kRailLeafMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_RailDrawbridge_Leaf.SM_SDB_RailDrawbridge_Leaf");
constexpr const TCHAR* kRailHoistMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_RailDrawbridge_HoistDrum.SM_SDB_RailDrawbridge_HoistDrum");
constexpr const TCHAR* kRailCableMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_RailDrawbridge_Cable.SM_SDB_RailDrawbridge_Cable");

constexpr const TCHAR* kVanillaIntegratedTrackClassPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/Train/Track/Build_RailroadTrackIntegrated.Build_RailroadTrackIntegrated_C");
constexpr const TCHAR* kVanillaTrackMeshPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/Train/Track/Mesh/SM_TrainTrack_02.SM_TrainTrack_02");
// NOTE: Verified verbatim in SML Content/FactoryGame/Buildable/Factory/Train/Track/Material/:
// Coffee Stain's vanilla asset name is literally "MI_Tack_01_NoDeform" (without 'r').
constexpr const TCHAR* kVanillaTrackNoDeformMatPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/Train/Track/Material/MI_Tack_01_NoDeform.MI_Tack_01_NoDeform");

constexpr const TCHAR* kRailBeaconAutoMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Auto.MI_SDB_Beacon_Auto");
constexpr const TCHAR* kRailBeaconOpenMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Open.MI_SDB_Beacon_Open");
constexpr const TCHAR* kRailBeaconClosedMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Closed.MI_SDB_Beacon_Closed");

constexpr const TCHAR* kRailSfxHoistPath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_HoistMove_01.SW_SDB_HoistMove_01");
constexpr const TCHAR* kRailSfxLockPath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_DeckLock_01.SW_SDB_DeckLock_01");
constexpr const TCHAR* kRailSfxSwitchPath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_ModeSwitch_01.SW_SDB_ModeSwitch_01");

TMap<FString, TWeakObjectPtr<UStaticMesh>> GCachedRailBridgeMeshes;
TMap<FString, TWeakObjectPtr<UMaterialInterface>> GCachedRailBridgeMats;

UStaticMesh* LoadAndKeepRailMesh(const TCHAR* AssetPath)
{
	if (!AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	const FString Key(AssetPath);
	if (TWeakObjectPtr<UStaticMesh>* Found = GCachedRailBridgeMeshes.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	UStaticMesh* Loaded = LoadObject<UStaticMesh>(nullptr, AssetPath);
	if (!IsValid(Loaded))
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBBuildableRailDrawbridge: Failed to load mesh '%s'."), AssetPath);
		return nullptr;
	}
	FSDBModule::KeepAssetAlive(Loaded);
	if (!IsRunningDedicatedServer())
	{
		for (const FStaticMaterial& Slot : Loaded->GetStaticMaterials())
		{
			FSDBModule::KeepAssetAlive(Slot.MaterialInterface);
		}
	}
	GCachedRailBridgeMeshes.Add(Key, Loaded);
	return Loaded;
}

UMaterialInterface* LoadAndKeepRailMat(const TCHAR* AssetPath)
{
	if (IsRunningDedicatedServer() || !AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	const FString Key(AssetPath);
	if (TWeakObjectPtr<UMaterialInterface>* Found = GCachedRailBridgeMats.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, AssetPath);
	if (IsValid(Loaded))
	{
		FSDBModule::KeepAssetAlive(Loaded);
		GCachedRailBridgeMats.Add(Key, Loaded);
	}
	else
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBBuildableRailDrawbridge: Failed to load material '%s'."), AssetPath);
	}
	return Loaded;
}

void AppendRailSoftClearance(TArray<FFGClearanceData>& OutList, const FVector& MinCm, const FVector& MaxCm)
{
	FFGClearanceData Entry;
	Entry.Type = EClearanceType::CT_Soft;
	Entry.ClearanceBox = FBox(MinCm, MaxCm);
	Entry.RelativeTransform = FTransform::Identity;
	OutList.Add(MoveTemp(Entry));
}

SDBDrawbridgeCore::EDrawbridgeMode DecodeRailMode(uint8 RawValue)
{
	switch (RawValue)
	{
	case 1:
		return SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen;
	case 2:
		return SDBDrawbridgeCore::EDrawbridgeMode::AlwaysClosed;
	case 0:
	default:
		return SDBDrawbridgeCore::EDrawbridgeMode::Auto;
	}
}

void ApplyRailCustomPrimitiveDataToMesh(
	UStaticMeshComponent* MeshComp,
	const FFactoryCustomizationData& EffectiveData,
	uint8 FallbackColorSlot)
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || !IsValid(MeshComp))
	{
		return;
	}
	if (EffectiveData.IsInitialized() && EffectiveData.Data.Num() > 0)
	{
		// Write strictly indices 0..10 (CDI_LastPlusOne = 11); never touch index 19 (spline data range).
		const int32 Count = FMath::Min(EffectiveData.Data.Num(), 11);
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			MeshComp->SetCustomPrimitiveDataFloat(Idx, EffectiveData.Data[Idx]);
		}
	}
	else
	{
		FResolvedFactoryCustomizationData Resolved(EffectiveData, static_cast<int32>(FallbackColorSlot));
		Resolved.ApplyToMeshComponent(MeshComp);
	}
#else
	(void)MeshComp;
	(void)EffectiveData;
	(void)FallbackColorSlot;
#endif
}
} // namespace

// ===========================================================================
// ASDBRailDrawbridgeTrack
// ===========================================================================

ASDBRailDrawbridgeTrack::ASDBRailDrawbridgeTrack()
{
	mMeshLength = 1200.0f;
	mIsOwnedByPlatform = true;
	mCanContainLightweightInstances = false;
	mManagedByLightweightBuildableSubsystem = false;
	mSkipBuildEffect = true;

	// Configure vanilla RailroadTrack query collision before Super::BeginPlay() calls
	// SetupCollisionInfo() + mCollisionComponent->RegisterComponent() -> CreatePhysics().
	ApplyInvisibleTrackCollisionPolicy();
}

void ASDBRailDrawbridgeTrack::ConfigureCDOFromVanillaIntegratedTrack()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet())
	{
		return;
	}

	ASDBRailDrawbridgeTrack* TrackCDO = GetMutableDefault<ASDBRailDrawbridgeTrack>();
	if (!IsValid(TrackCDO))
	{
		return;
	}

	TrackCDO->mMeshLength = 1200.0f;
	TrackCDO->mIsOwnedByPlatform = true;
	TrackCDO->mCanContainLightweightInstances = false;
	TrackCDO->mManagedByLightweightBuildableSubsystem = false;
	TrackCDO->ApplyInvisibleTrackCollisionPolicy();

	if (UClass* VanillaCls = LoadClass<AFGBuildableRailroadTrack>(nullptr, kVanillaIntegratedTrackClassPath))
	{
		FSDBModule::KeepAssetAlive(VanillaCls);
		if (const AFGBuildableRailroadTrack* VanillaCDO = Cast<AFGBuildableRailroadTrack>(VanillaCls->GetDefaultObject()))
		{
			if (IsValid(VanillaCDO->mMesh))
			{
				TrackCDO->mMesh = VanillaCDO->mMesh;
				FSDBModule::KeepAssetAlive(VanillaCDO->mMesh);
			}
			if (IsValid(VanillaCDO->mBlockVisualizationMesh))
			{
				TrackCDO->mBlockVisualizationMesh = VanillaCDO->mBlockVisualizationMesh;
				FSDBModule::KeepAssetAlive(VanillaCDO->mBlockVisualizationMesh);
			}
			TrackCDO->mBlockVisualizationColorDataStartIndex = VanillaCDO->mBlockVisualizationColorDataStartIndex;
			if (IsValid(VanillaCDO->PhysicalMaterial))
			{
				TrackCDO->PhysicalMaterial = VanillaCDO->PhysicalMaterial;
				FSDBModule::KeepAssetAlive(VanillaCDO->PhysicalMaterial);
			}
		}
	}
}

void ASDBRailDrawbridgeTrack::ConfigureStraightSpan(float LengthCm)
{
	mIsOwnedByPlatform = true;
	mSplineData.Reset(2);
	const FVector EndLoc(LengthCm, 0.0f, 0.0f);
	const FVector Tangent(LengthCm, 0.0f, 0.0f);
	mSplineData.Emplace(FVector::ZeroVector, Tangent, Tangent);
	mSplineData.Emplace(EndLoc, Tangent, Tangent);
}

void ASDBRailDrawbridgeTrack::BeginPlay()
{
	mIsOwnedByPlatform = true;
	Super::BeginPlay();
	ApplyInvisibleTrackCollisionAndVisuals();
}

void ASDBRailDrawbridgeTrack::PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion)
{
	mIsOwnedByPlatform = true;
	Super::PostLoadGame_Implementation(saveVersion, gameVersion);
	ApplyInvisibleTrackCollisionAndVisuals();
}

void ASDBRailDrawbridgeTrack::ApplyInvisibleTrackCollisionPolicy()
{
	// Runs on BOTH Server and Client for Dedicated Server snapping parity.
	// Do NOT modify bAutoRegister (UFGSplineCollisionComponent keeps bAutoRegister=false so
	// AFGBuildableRailroadTrack::BeginPlay registers it once after SetupCollisionInfo()).
	if (IsValid(mCollisionComponent))
	{
		// Vanilla Build_RailroadTrack_C / Build_RailroadTrackIntegrated_C override UFGSplineCollisionComponent's
		// C++ default "OverlapAllDynamic" (which only overlaps BuildGun!) to "RailroadTrack" so
		// AFGBuildGun::TraceForBuilding (TC_BuildGun line trace) actually hits the track.
		mCollisionComponent->SetCollisionProfileName(TEXT("RailroadTrack"));
		mCollisionComponent->SetCollisionObjectType(ECC_WorldStatic);
		mCollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

		// Enforce query-hit channels for BuildGun snapping, track connection overlap, signals & locomotives.
		mCollisionComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel5, ECR_Block);   // BuildGun
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel4, ECR_Overlap); // Clearance
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel10, ECR_Overlap);// ClearanceDetector
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel11, ECR_Block);  // RailroadVehicle

		// Ignore physical, camera, weapon & interact channels so Pioneers never walk on air when raised,
		// projectiles never spark on invisible air, and [E] interact always hits ASDBBuildableRailDrawbridge.
		mCollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);  // Projectile
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Ignore);  // Resource
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel6, ECR_Ignore);  // WeaponInstantHit
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Ignore);  // VehicleWheelQuery
		mCollisionComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel13, ECR_Ignore); // Interact

		mCollisionComponent->SetHiddenInGame(true);
	}
}

void ASDBRailDrawbridgeTrack::ApplyInvisibleTrackCollisionAndVisuals()
{
	ApplyInvisibleTrackCollisionPolicy();

	TArray<USplineMeshComponent*> SplineMeshes;
	GetComponents<USplineMeshComponent>(SplineMeshes);
	for (USplineMeshComponent* SMC : SplineMeshes)
	{
		if (IsValid(SMC) && !mBlockVisualizationSplineMeshComponents.Contains(SMC))
		{
			SMC->SetVisibility(false, true);
			SMC->SetHiddenInGame(true);
		}
	}
}

// ===========================================================================
// ASDBRailDrawbridgeHologram
// ===========================================================================

ASDBRailDrawbridgeHologram::ASDBRailDrawbridgeHologram()
{
	mOnlyAllowLineZoop = false;
	mFineTuneRotationStep = 90;
	mSnapVerticalHitZoneRatio = 0.0f;
}

void ASDBRailDrawbridgeHologram::BeginPlay()
{
	Super::BeginPlay();
	mWidth = kRailWidthCm;
	mDepth = kRailDepthCm;
	mHeight = kRailHeightCm;
	mElevation = 0.0f;
	mIsFrame = false;
}

bool ASDBRailDrawbridgeHologram::TrySnapToActor(const FHitResult& hitResult)
{
	AActor* HitActor = hitResult.GetActor();

	// 1. Snap directly onto an open vanilla railroad track endpoint
	if (AFGBuildableRailroadTrack* HitTrack = Cast<AFGBuildableRailroadTrack>(HitActor))
	{
		UFGRailroadTrackConnectionComponent* BestConn = nullptr;
		float BestDistSq = 500.0f * 500.0f;
		for (int32 Idx = 0; Idx < 2; ++Idx)
		{
			UFGRailroadTrackConnectionComponent* Conn = HitTrack->GetConnection(Idx);
			if (!IsValid(Conn) || Conn->IsConnected())
			{
				continue;
			}
			const float DistSq = FVector::DistSquared(Conn->GetConnectorLocation(), hitResult.ImpactPoint);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				BestConn = Conn;
			}
		}

		if (IsValid(BestConn))
		{
			const FVector ConnLoc = BestConn->GetConnectorLocation();
			const FVector OutwardDir = BestConn->GetConnectorNormal().GetSafeNormal2D();
			if (!OutwardDir.IsNearlyZero())
			{
				// Snapping onto the far (+X) open track end of another Railway Drawbridge auto-defaults
				// to 180-degree nose-to-nose 48m twin-leaf pairing with zero scrolling required.
				const bool bSnappingToRailBridgeFarTip =
					HitTrack->IsA<ASDBRailDrawbridgeTrack>() && (BestConn == HitTrack->GetConnection(1));
				const int32 DefaultQuarterTurnOffset = bSnappingToRailBridgeFarTip ? 2 : 0;
				const int32 ScrollQuarterTurns =
					(((FMath::RoundToInt(static_cast<float>(GetScrollRotateValue()) / 90.0f) + DefaultQuarterTurnOffset) % 4) + 4) % 4;
				const bool bFlipTowerToFarBank = (ScrollQuarterTurns == 2 || ScrollQuarterTurns == 3);
				const FVector BridgeForward = bFlipTowerToFarBank ? -OutwardDir : OutwardDir;
				const float FinalYaw = BridgeForward.Rotation().Yaw;

				FVector SnapLoc = ConnLoc + OutwardDir * (mDepth * 0.5f);
				SnapLoc.Z = ConnLoc.Z - kRailTrackSurfaceZCm;

				SetActorLocationAndRotation(SnapLoc, FRotator(0.0f, FinalYaw, 0.0f));
				mSnappedBuilding = HitTrack;
				mIsSnappedVertically = false;
				return true;
			}
		}
	}

	// 2. Snap flush to any Foundation or existing Railway Drawbridge (auto-180 deg nose-to-nose 48m twin-leaf!)
	AFGBuildableFoundation* OtherFound = Cast<AFGBuildableFoundation>(HitActor);
	if (!IsValid(OtherFound))
	{
		return false;
	}

	const FTransform OtherXform = OtherFound->GetActorTransform();
	const FVector LocalHit = OtherXform.InverseTransformPosition(hitResult.ImpactPoint);

	const float OtherHalfX = FMath::Max(OtherFound->mDepth * 0.5f, 400.0f);
	const float OtherHalfY = FMath::Max(OtherFound->mWidth * 0.5f, 400.0f);

	const float NormX = FMath::Abs(LocalHit.X) / OtherHalfX;
	const float NormY = FMath::Abs(LocalHit.Y) / OtherHalfY;

	FVector EdgeDirLocal = FVector::ForwardVector;
	float EdgeHalfExtent = OtherHalfX;
	if (NormX >= NormY)
	{
		EdgeDirLocal = (LocalHit.X >= 0.0f) ? FVector(1.0f, 0.0f, 0.0f) : FVector(-1.0f, 0.0f, 0.0f);
		EdgeHalfExtent = OtherHalfX;
	}
	else
	{
		EdgeDirLocal = (LocalHit.Y >= 0.0f) ? FVector(0.0f, 1.0f, 0.0f) : FVector(0.0f, -1.0f, 0.0f);
		EdgeHalfExtent = OtherHalfY;
	}

	const FVector WorldEdgeDir = OtherXform.TransformVectorNoScale(EdgeDirLocal).GetSafeNormal2D();
	const FRotator BaseEdgeRot = WorldEdgeDir.Rotation();

	const bool bSnappingToRailBridgeFarTip =
		OtherFound->IsA<ASDBBuildableRailDrawbridge>() && EdgeDirLocal.X > 0.5f;
	const int32 DefaultQuarterTurnOffset = bSnappingToRailBridgeFarTip ? 2 : 0;

	const int32 ScrollQuarterTurns =
		(((FMath::RoundToInt(static_cast<float>(GetScrollRotateValue()) / 90.0f) + DefaultQuarterTurnOffset) % 4) + 4) % 4;
	const float FinalYaw = BaseEdgeRot.Yaw + static_cast<float>(ScrollQuarterTurns * 90);
	const bool bSideBySide = (ScrollQuarterTurns == 1 || ScrollQuarterTurns == 3);
	const float MyHalfAlongEdge = bSideBySide ? (mWidth * 0.5f) : (mDepth * 0.5f);

	FVector SnapLoc = OtherFound->GetActorLocation() + WorldEdgeDir * (EdgeHalfExtent + MyHalfAlongEdge);
	const float OtherTopZ = OtherFound->GetActorLocation().Z + OtherFound->mHeight * 0.5f;
	SnapLoc.Z = OtherTopZ - mHeight * 0.5f;

	SetActorLocationAndRotation(SnapLoc, FRotator(0.0f, FinalYaw, 0.0f));
	mSnappedBuilding = OtherFound;
	mIsSnappedVertically = false;
	return true;
}

void ASDBRailDrawbridgeHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
{
	if (TrySnapToActor(hitResult))
	{
		return;
	}

	mSnappedBuilding = nullptr;
	FVector PlaceLoc = hitResult.ImpactPoint;
	PlaceLoc.Z += mHeight * 0.5f;
	float BaseYaw = 0.0f;
	if (const APawn* InstigatorPawn = GetConstructionInstigator())
	{
		BaseYaw = InstigatorPawn->GetActorRotation().Yaw;
	}
	const float Yaw = ApplyScrollRotationTo(BaseYaw, false);
	SetActorLocationAndRotation(PlaceLoc, FRotator(0.0f, Yaw, 0.0f));
}

// ===========================================================================
// ASDBBuildableRailDrawbridge
// ===========================================================================

ASDBBuildableRailDrawbridge::ASDBBuildableRailDrawbridge()
{
	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Build_RailDrawbridge_Name", "Railway Bascule Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Build_RailDrawbridge_Desc",
		"A monumental 16m x 24m passive FICSIT steel-truss and architectural concrete railway bascule drawbridge with a built-in Monorail Track. Snaps directly onto foundations, open railway ends, or nose-to-nose with a second Railway Drawbridge for a synchronized 48m twin-leaf crossing. Uses dynamic speed-scaled train lookahead to lower and lock well ahead of high-speed locomotives and Pioneers, and cycles [E] between Auto, Always Open, and Always Closed.");

	mWidth = kRailWidthCm;
	mDepth = kRailDepthCm;
	mHeight = kRailHeightCm;
	mElevation = 0.0f;
	mIsFrame = false;

	mHologramClass = ASDBRailDrawbridgeHologram::StaticClass();
	mIsUseable = true;
	mInteractWidgetSoftClass = nullptr;
	mAllowColoring = true;
	mAllowPatterning = false;
	mShouldApplyCustomizationData = true;
	mSwatchGroup = UFGSwatchGroup_Standard::StaticClass();
	mCanContainLightweightInstances = false;
	mManagedByLightweightBuildableSubsystem = false;
	mSkipBuildEffect = false;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// Soft clearance strictly below Z=+50cm rail surface so vanilla tracks & Block/Path signals snap cleanly
	mClearanceData.Reset();
	AppendRailSoftClearance(mClearanceData, FVector(-1195.0f, -795.0f, -48.0f), FVector(1195.0f, 795.0f, 36.0f));

	// 1. Fixed Architectural Concrete Bastions, Maintenance Catwalks & FICSIT Steel Counterweight Gantry
	mFrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RailDrawbridgeFrameMesh"));
	mFrameMesh->SetupAttachment(RootComponent);
	mFrameMesh->SetMobility(EComponentMobility::Stationary);

	// 2. Hinge Pivot + Moving Warren-Truss Leaf + Two Real Vanilla SM_TrainTrack_02 Monorail Meshes
	mLeafPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RailDrawbridgeLeafPivot"));
	mLeafPivot->SetupAttachment(RootComponent);
	mLeafPivot->SetRelativeLocation(FVector(kRailPivotXCm, 0.0f, kRailPivotZCm));
	mLeafPivot->SetMobility(EComponentMobility::Movable);

	mLeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RailDrawbridgeLeafMesh"));
	mLeafMesh->SetupAttachment(mLeafPivot);
	mLeafMesh->SetMobility(EComponentMobility::Movable);
	mLeafMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mLeafMesh->SetGenerateOverlapEvents(false);

	auto InitLeafTrackMesh = [this](const TCHAR* CompName, float LocalXCm) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(CompName);
		Comp->SetupAttachment(mLeafPivot);
		Comp->SetRelativeLocation(FVector(LocalXCm, 0.0f, 30.0f)); // Leaf Z=+30cm == Actor Z=+50cm!
		Comp->SetRelativeScale3D(FVector(kRailLeafTrackScaleX, 1.0f, 1.0f));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		return Comp;
	};
	mLeafTrackMeshA = InitLeafTrackMesh(TEXT("RailDrawbridgeLeafTrackA"), 0.0f);
	mLeafTrackMeshB = InitLeafTrackMesh(TEXT("RailDrawbridgeLeafTrackB"), 1130.0f);

	mLeafDeckCollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("RailDrawbridgeLeafCollision"));
	mLeafDeckCollisionBox->SetupAttachment(mLeafPivot);
	mLeafDeckCollisionBox->SetRelativeLocation(FVector(1130.0f, 0.0f, 15.0f));
	mLeafDeckCollisionBox->InitBoxExtent(FVector(1130.0f, 440.0f, 60.0f));
	mLeafDeckCollisionBox->SetMobility(EComponentMobility::Movable);
	mLeafDeckCollisionBox->SetHiddenInGame(true);
	mLeafDeckCollisionBox->SetVisibility(false, false);

	// 3. Overhead Motorized Wire-Rope Hoist Drum + Twin Heavy Braided Steel Cables
	mHoistDrumMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RailDrawbridgeHoistDrum"));
	mHoistDrumMesh->SetupAttachment(RootComponent);
	mHoistDrumMesh->SetRelativeLocation(FVector(kRailHoistXCm, 0.0f, kRailHoistZCm));
	mHoistDrumMesh->SetMobility(EComponentMobility::Movable);
	mHoistDrumMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mHoistDrumMesh->SetGenerateOverlapEvents(false);

	mCableMeshLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RailDrawbridgeCableLeft"));
	mCableMeshLeft->SetupAttachment(RootComponent);
	mCableMeshLeft->SetRelativeLocation(FVector(kRailHoistXCm, -kRailCableYCm, kRailHoistZCm));
	mCableMeshLeft->SetMobility(EComponentMobility::Movable);
	mCableMeshLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mCableMeshLeft->SetGenerateOverlapEvents(false);

	mCableMeshRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RailDrawbridgeCableRight"));
	mCableMeshRight->SetupAttachment(RootComponent);
	mCableMeshRight->SetRelativeLocation(FVector(kRailHoistXCm, kRailCableYCm, kRailHoistZCm));
	mCableMeshRight->SetMobility(EComponentMobility::Movable);
	mCableMeshRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mCableMeshRight->SetGenerateOverlapEvents(false);

	// 4. Portal Mode Status Signal Lights
	auto InitPortalLight = [](UPointLightComponent* Light, float YCm)
	{
		Light->SetRelativeLocation(FVector(-1030.0f, YCm, 680.0f));
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(45.0f);
		Light->SetAttenuationRadius(1100.0f);
		Light->SetSourceRadius(14.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.60f, 0.12f), true);
		Light->bUseInverseSquaredFalloff = true;
		Light->SetCastShadows(false);
	};
	mBeaconLightLeft = CreateDefaultSubobject<UPointLightComponent>(TEXT("RailDrawbridgeBeaconLightL"));
	mBeaconLightLeft->SetupAttachment(RootComponent);
	InitPortalLight(mBeaconLightLeft, -505.0f);

	mBeaconLightRight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RailDrawbridgeBeaconLightR"));
	mBeaconLightRight->SetupAttachment(RootComponent);
	InitPortalLight(mBeaconLightRight, 505.0f);

	// 5. Pawn Overlap Trigger (+12m lead past each end)
	// NOTE: Never use Satisfactory's "OverlapOnlyPawn" profile here — DefaultEngine.ini edits
	// OverlapOnlyPawn to BLOCK BuildGun, Visibility, WorldStatic, and WeaponInstantHit!
	mPawnDetector = CreateDefaultSubobject<UBoxComponent>(TEXT("RailDrawbridgePawnDetector"));
	mPawnDetector->SetupAttachment(RootComponent);
	mPawnDetector->SetRelativeLocation(FVector(0.0f, 0.0f, 260.0f));
	mPawnDetector->InitBoxExtent(FVector(2400.0f, 820.0f, 340.0f));
	mPawnDetector->SetMobility(EComponentMobility::Movable);
	mPawnDetector->SetHiddenInGame(true);
	mPawnDetector->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	mPawnDetector->SetCollisionObjectType(ECC_WorldDynamic);
	mPawnDetector->SetCollisionResponseToAllChannels(ECR_Ignore);
	mPawnDetector->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	mPawnDetector->SetGenerateOverlapEvents(true);

	ApplyCollisionPolicy();
}

void ASDBBuildableRailDrawbridge::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASDBBuildableRailDrawbridge, mRailroadTrack);
	DOREPLIFETIME(ASDBBuildableRailDrawbridge, mDrawbridgeModeRaw);
	DOREPLIFETIME(ASDBBuildableRailDrawbridge, mTargetOpen);
}

void ASDBBuildableRailDrawbridge::ConfigureCDOVisuals()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet())
	{
		return;
	}

	ASDBRailDrawbridgeTrack::ConfigureCDOFromVanillaIntegratedTrack();

	ASDBBuildableRailDrawbridge* TargetCDO = GetMutableDefault<ASDBBuildableRailDrawbridge>();
	if (!IsValid(TargetCDO))
	{
		return;
	}

	UStaticMesh* FrameMesh = LoadAndKeepRailMesh(kRailFrameMeshPath);
	if (IsValid(FrameMesh) && IsValid(TargetCDO->mFrameMesh))
	{
		TargetCDO->mFrameMesh->SetStaticMesh(FrameMesh);
	}

	UStaticMesh* LeafMesh = LoadAndKeepRailMesh(kRailLeafMeshPath);
	if (IsValid(LeafMesh) && IsValid(TargetCDO->mLeafMesh))
	{
		TargetCDO->mLeafMesh->SetStaticMesh(LeafMesh);
	}

	if (!IsRunningDedicatedServer())
	{
		if (UStaticMesh* VanillaTrackMesh = LoadAndKeepRailMesh(kVanillaTrackMeshPath))
		{
			UMaterialInterface* NoDeformMat = LoadAndKeepRailMat(kVanillaTrackNoDeformMatPath);
			auto BindTrackMesh = [VanillaTrackMesh, NoDeformMat](UStaticMeshComponent* Comp)
			{
				if (!IsValid(Comp)) { return; }
				Comp->SetStaticMesh(VanillaTrackMesh);
				if (IsValid(NoDeformMat))
				{
					Comp->SetMaterial(0, NoDeformMat);
				}
			};
			BindTrackMesh(TargetCDO->mLeafTrackMeshA);
			BindTrackMesh(TargetCDO->mLeafTrackMeshB);
		}

		if (UStaticMesh* HoistMesh = LoadAndKeepRailMesh(kRailHoistMeshPath))
		{
			if (IsValid(TargetCDO->mHoistDrumMesh)) { TargetCDO->mHoistDrumMesh->SetStaticMesh(HoistMesh); }
		}
		if (UStaticMesh* CableMesh = LoadAndKeepRailMesh(kRailCableMeshPath))
		{
			if (IsValid(TargetCDO->mCableMeshLeft)) { TargetCDO->mCableMeshLeft->SetStaticMesh(CableMesh); }
			if (IsValid(TargetCDO->mCableMeshRight)) { TargetCDO->mCableMeshRight->SetStaticMesh(CableMesh); }
		}

		LoadAndKeepRailMat(kRailBeaconAutoMatPath);
		LoadAndKeepRailMat(kRailBeaconOpenMatPath);
		LoadAndKeepRailMat(kRailBeaconClosedMatPath);

		// Pose CDO lowered flat (Alpha = 1.0) so placement hologram shows exact 16m x 24m span!
		TargetCDO->ApplyKinematics(1.0f, true);
	}
	else
	{
		if (IsValid(TargetCDO->mBeaconLightLeft))
		{
			TargetCDO->mBeaconLightLeft->SetVisibility(false, false);
			TargetCDO->mBeaconLightLeft->SetIntensity(0.0f);
		}
		if (IsValid(TargetCDO->mBeaconLightRight))
		{
			TargetCDO->mBeaconLightRight->SetVisibility(false, false);
			TargetCDO->mBeaconLightRight->SetIntensity(0.0f);
		}
	}

	UE_LOG(LogSatisfactoryDrawbridge, Log, TEXT("ASDBBuildableRailDrawbridge: Configured CDO visuals (Frame=%s, Leaf=%s)."),
		IsValid(FrameMesh) ? *FrameMesh->GetName() : TEXT("None"),
		IsValid(LeafMesh) ? *LeafMesh->GetName() : TEXT("None"));
}

void ASDBBuildableRailDrawbridge::ApplyCachedVisualMeshes()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet() || !IsInGameThread())
	{
		return;
	}

	if (UStaticMesh* FrameMesh = LoadAndKeepRailMesh(kRailFrameMeshPath))
	{
		if (IsValid(mFrameMesh) && mFrameMesh->GetStaticMesh() != FrameMesh)
		{
			mFrameMesh->SetStaticMesh(FrameMesh);
			if (!IsRunningDedicatedServer())
			{
				mFrameMesh->EmptyOverrideMaterials();
			}
		}
		if (!IsRunningDedicatedServer())
		{
			mBeaconMaterialSlotIndex = INDEX_NONE;
			const TArray<FStaticMaterial>& Slots = FrameMesh->GetStaticMaterials();
			for (int32 Idx = 0; Idx < Slots.Num(); ++Idx)
			{
				const FString SlotName = Slots[Idx].MaterialSlotName.ToString();
				const FString MatName = IsValid(Slots[Idx].MaterialInterface) ? Slots[Idx].MaterialInterface->GetName() : FString();
				if (SlotName.Contains(TEXT("StatusBeacon")) || MatName.Contains(TEXT("StatusBeacon")))
				{
					mBeaconMaterialSlotIndex = Idx;
					break;
				}
			}
		}
	}

	if (UStaticMesh* LeafMesh = LoadAndKeepRailMesh(kRailLeafMeshPath))
	{
		if (IsValid(mLeafMesh) && mLeafMesh->GetStaticMesh() != LeafMesh)
		{
			mLeafMesh->SetStaticMesh(LeafMesh);
			if (!IsRunningDedicatedServer())
			{
				mLeafMesh->EmptyOverrideMaterials();
			}
		}
	}

	if (!IsRunningDedicatedServer())
	{
		if (UStaticMesh* VanillaTrackMesh = LoadAndKeepRailMesh(kVanillaTrackMeshPath))
		{
			UMaterialInterface* NoDeformMat = LoadAndKeepRailMat(kVanillaTrackNoDeformMatPath);
			auto BindTrackMesh = [VanillaTrackMesh, NoDeformMat](UStaticMeshComponent* Comp)
			{
				if (!IsValid(Comp)) { return; }
				if (Comp->GetStaticMesh() != VanillaTrackMesh)
				{
					Comp->SetStaticMesh(VanillaTrackMesh);
				}
				if (IsValid(NoDeformMat) && Comp->GetMaterial(0) != NoDeformMat)
				{
					Comp->SetMaterial(0, NoDeformMat);
				}
			};
			BindTrackMesh(mLeafTrackMeshA);
			BindTrackMesh(mLeafTrackMeshB);
		}

		if (UStaticMesh* HoistMesh = LoadAndKeepRailMesh(kRailHoistMeshPath))
		{
			if (IsValid(mHoistDrumMesh) && mHoistDrumMesh->GetStaticMesh() != HoistMesh)
			{
				mHoistDrumMesh->SetStaticMesh(HoistMesh);
				mHoistDrumMesh->EmptyOverrideMaterials();
			}
		}
		if (UStaticMesh* CableMesh = LoadAndKeepRailMesh(kRailCableMeshPath))
		{
			if (IsValid(mCableMeshLeft) && mCableMeshLeft->GetStaticMesh() != CableMesh)
			{
				mCableMeshLeft->SetStaticMesh(CableMesh);
				mCableMeshLeft->EmptyOverrideMaterials();
			}
			if (IsValid(mCableMeshRight) && mCableMeshRight->GetStaticMesh() != CableMesh)
			{
				mCableMeshRight->SetStaticMesh(CableMesh);
				mCableMeshRight->EmptyOverrideMaterials();
			}
		}
	}
	else
	{
		if (IsValid(mLeafTrackMeshA)) { mLeafTrackMeshA->SetVisibility(false, false); }
		if (IsValid(mLeafTrackMeshB)) { mLeafTrackMeshB->SetVisibility(false, false); }
		if (IsValid(mHoistDrumMesh)) { mHoistDrumMesh->SetVisibility(false, false); }
		if (IsValid(mCableMeshLeft)) { mCableMeshLeft->SetVisibility(false, false); }
		if (IsValid(mCableMeshRight)) { mCableMeshRight->SetVisibility(false, false); }
		if (IsValid(mBeaconLightLeft)) { mBeaconLightLeft->SetVisibility(false, false); mBeaconLightLeft->SetIntensity(0.0f); }
		if (IsValid(mBeaconLightRight)) { mBeaconLightRight->SetVisibility(false, false); mBeaconLightRight->SetIntensity(0.0f); }
	}
}

void ASDBBuildableRailDrawbridge::PushCustomizationToMeshes(const FFactoryCustomizationData& CustomizationData)
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}
	const FFactoryCustomizationData& EffectiveData =
		CustomizationData.IsInitialized() ? CustomizationData : GetCustomizationData_Native();

	// Push Customizer swatch data explicitly onto mFrameMesh and mLeafMesh only
	// (strictly excluding mLeafTrackMeshA/B so vanilla MI_Tack_01_NoDeform stays untainted).
	ApplyRailCustomPrimitiveDataToMesh(mFrameMesh, EffectiveData, mColorSlot);
	ApplyRailCustomPrimitiveDataToMesh(mLeafMesh, EffectiveData, mColorSlot);
#else
	(void)CustomizationData;
#endif
}

void ASDBBuildableRailDrawbridge::ApplyCustomizationData_Native(const FFactoryCustomizationData& customizationData)
{
	Super::ApplyCustomizationData_Native(customizationData);
	PushCustomizationToMeshes(customizationData);
}

void ASDBBuildableRailDrawbridge::ApplyCollisionPolicy()
{
	if (IsValid(mFrameMesh))
	{
		mFrameMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		mFrameMesh->SetCollisionObjectType(ECC_WorldDynamic);
		mFrameMesh->SetCollisionResponseToAllChannels(ECR_Block);
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Ignore);  // Resource
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel4, ECR_Ignore);  // Clearance
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Ignore);  // VehicleWheelQuery
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel10, ECR_Ignore); // ClearanceDetector
	}

	if (IsValid(mLeafDeckCollisionBox))
	{
		mLeafDeckCollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		mLeafDeckCollisionBox->SetCollisionObjectType(ECC_WorldDynamic);
		mLeafDeckCollisionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);  // Projectile
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel6, ECR_Block);  // WeaponInstantHit
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel13, ECR_Block); // Interact
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel5, ECR_Ignore);
	}

	if (IsValid(mPawnDetector))
	{
		mPawnDetector->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		mPawnDetector->SetCollisionObjectType(ECC_WorldDynamic);
		mPawnDetector->SetCollisionResponseToAllChannels(ECR_Ignore);
		mPawnDetector->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		mPawnDetector->SetGenerateOverlapEvents(true);
	}
}

ASDBBuildableRailDrawbridge* ASDBBuildableRailDrawbridge::FindFacingPartnerDrawbridge() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}
	const FVector MyLoc = GetActorLocation();
	const FVector MyFwd = GetActorForwardVector().GetSafeNormal2D();
	for (TActorIterator<ASDBBuildableRailDrawbridge> It(World); It; ++It)
	{
		ASDBBuildableRailDrawbridge* Other = *It;
		if (!IsValid(Other) || Other == this || Other->IsActorBeingDestroyed())
		{
			continue;
		}
		const FVector OtherLoc = Other->GetActorLocation();
		const FVector OtherFwd = Other->GetActorForwardVector().GetSafeNormal2D();
		if (SDBDrawbridgeCore::AreDrawbridgesFacingNoseToNose(
			MyLoc.X, MyLoc.Y, MyLoc.Z, MyFwd.X, MyFwd.Y,
			OtherLoc.X, OtherLoc.Y, OtherLoc.Z, OtherFwd.X, OtherFwd.Y,
			SDBDrawbridgeCore::kRailHalfSpanCm))
		{
			return Other;
		}
	}
	return nullptr;
}

void ASDBBuildableRailDrawbridge::RefreshPartnerLink()
{
	if (!HasAuthority() || IsRunningCommandlet())
	{
		return;
	}
	ASDBBuildableRailDrawbridge* CurrentPartner = mPartnerDrawbridge.Get();
	if (CurrentPartner && (!IsValid(CurrentPartner) || CurrentPartner->IsActorBeingDestroyed()))
	{
		mPartnerDrawbridge.Reset();
		CurrentPartner = nullptr;
	}
	if (!IsValid(CurrentPartner))
	{
		if (ASDBBuildableRailDrawbridge* Found = FindFacingPartnerDrawbridge())
		{
			LinkFacingPartner(Found);
			Found->LinkFacingPartner(this);
			UE_LOG(LogSatisfactoryDrawbridge, Log,
				TEXT("%s: Paired nose-to-nose with '%s' (48m synchronized railway bascule crossing)."),
				*GetName(), *Found->GetName());
		}
	}
}

bool ASDBBuildableRailDrawbridge::HasApproachingOrPresentTrain() const
{
	if (!IsValid(mRailroadTrack))
	{
		return false;
	}

	// 1. Instant O(1) occupancy check
	if (mRailroadTrack->IsOccupied())
	{
		return true;
	}

	// 2. Native track-graph curve-aware check (35m outward along connected splines at each end)
	for (int32 Idx = 0; Idx < 2; ++Idx)
	{
		if (UFGRailroadTrackConnectionComponent* Conn = mRailroadTrack->GetConnection(Idx))
		{
			if (mRailroadTrack->IsConnectionOccupied(Conn, 3500.0f, nullptr))
			{
				return true;
			}
		}
	}

	// 3. Dynamic speed-scaled train lookahead on connected track graph
	//    (clamp(ApproachSpeed * (1.60s + 1.60s), 88m, 180m) -> full lock >=1.60s before arrival!)
	const int32 GraphID = mRailroadTrack->GetTrackGraphID();
	if (GraphID == INDEX_NONE)
	{
		return false;
	}
	AFGRailroadSubsystem* RailSys = AFGRailroadSubsystem::Get(const_cast<ASDBBuildableRailDrawbridge*>(this));
	if (!IsValid(RailSys))
	{
		return false;
	}

	TArray<AFGTrain*> Trains;
	RailSys->GetTrains(GraphID, Trains);
	if (Trains.Num() == 0)
	{
		return false;
	}

	const FVector MyLoc = GetActorLocation();
	const FVector MyFwd = GetActorForwardVector().GetSafeNormal2D();

	auto CheckRailVehicle = [&](AFGRailroadVehicle* Veh) -> bool
	{
		if (!IsValid(Veh) || Veh->IsDerailed())
		{
			return false;
		}
		const FVector VLoc = Veh->GetActorLocation();
		FVector VVel = Veh->GetVelocity();
		if (const UFGRailroadVehicleMovementComponent* MoveComp = Veh->GetRailroadVehicleMovementComponent())
		{
			const float RelSpeed = MoveComp->GetRelativeForwardSpeed();
			VVel = Veh->GetActorForwardVector() * RelSpeed;
		}
		return SDBDrawbridgeCore::ShouldTrainTriggerRailDrawbridge(
			MyLoc.X, MyLoc.Y, MyLoc.Z,
			MyFwd.X, MyFwd.Y,
			VLoc.X, VLoc.Y, VLoc.Z,
			VVel.X, VVel.Y);
	};

	for (AFGTrain* Train : Trains)
	{
		if (!IsValid(Train) || Train->IsDerailed())
		{
			continue;
		}
		// Layer 3 full-consist check: iterate every locomotive AND every freight car so
		// extra-long trains (20+ cars) never have any blind spot between head and tail cars
		// (complementing Layer 1 IsOccupied() on the 24m span, Layer 2 IsConnectionOccupied(35m)
		// past both ends, paired 48m partner sync, and the 2.20s auto-close grace timer).
		if (Train->mConsistData.Vehicles.Num() > 0)
		{
			for (AFGRailroadVehicle* Veh : Train->mConsistData.Vehicles)
			{
				if (CheckRailVehicle(Veh))
				{
					return true;
				}
			}
		}
		else
		{
			int32 CarGuard = 0;
			for (AFGRailroadSubsystem::TTrainIterator It(Train->GetFirstVehicle()); It && CarGuard < 256; ++It, ++CarGuard)
			{
				if (CheckRailVehicle(*It))
				{
					return true;
				}
			}
			if (AFGRailroadVehicle* LastVeh = Train->GetLastVehicle())
			{
				if (CheckRailVehicle(LastVeh))
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool ASDBBuildableRailDrawbridge::IsLocalPresenceDetected() const
{
	if (HasApproachingOrPresentTrain())
	{
		return true;
	}
	for (const TWeakObjectPtr<APawn>& WeakPawn : mOverlappingPawns)
	{
		if (WeakPawn.IsValid())
		{
			return true;
		}
	}
	return false;
}

void ASDBBuildableRailDrawbridge::LinkFacingPartner(ASDBBuildableRailDrawbridge* Partner)
{
	if (!IsValid(Partner) || Partner == this || Partner->IsActorBeingDestroyed())
	{
		return;
	}
	mPartnerDrawbridge = Partner;
}

void ASDBBuildableRailDrawbridge::UnlinkFacingPartner(ASDBBuildableRailDrawbridge* Partner)
{
	if (mPartnerDrawbridge.Get() == Partner)
	{
		mPartnerDrawbridge.Reset();
	}
}

void ASDBBuildableRailDrawbridge::ApplySyncedModeFromPartner(uint8 NewModeRaw)
{
	if (!HasAuthority() || mDrawbridgeModeRaw == NewModeRaw)
	{
		return;
	}
	FlushNetDormancy();
	mDrawbridgeModeRaw = NewModeRaw;
	const auto NextMode = DecodeRailMode(mDrawbridgeModeRaw);

	ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get();
	const bool bAnyPresent = IsLocalPresenceDetected()
		|| (IsValid(Partner) && !Partner->IsActorBeingDestroyed() && Partner->IsLocalPresenceDetected());
	mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
		NextMode, bAnyPresent, 0.0f, mAutoState, SDBDrawbridgeCore::kRailAutoCloseGraceSec);

	const bool bTargetChanged = (mTargetOpen != mAutoState.bDesiredOpen);
	mTargetOpen = mAutoState.bDesiredOpen;
	OnRep_DrawbridgeMode();
	if (bTargetChanged)
	{
		OnRep_TargetOpen();
	}
	ForceNetUpdate();
}

void ASDBBuildableRailDrawbridge::EnsureBuiltInRailroadTrack()
{
	if (!HasAuthority() || IsRunningCommandlet())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	RefreshPartnerLink();

	if (!IsValid(mRailroadTrack))
	{
		const FTransform MyXform = GetActorTransform();
		const FVector FrontWorldLoc = MyXform.TransformPosition(
			FVector(-SDBDrawbridgeCore::kRailHalfSpanCm, 0.0f, kRailTrackSurfaceZCm));
		const FTransform TrackXform(MyXform.GetRotation(), FrontWorldLoc);

		if (ASDBRailDrawbridgeTrack* NewTrack = World->SpawnActorDeferred<ASDBRailDrawbridgeTrack>(
			ASDBRailDrawbridgeTrack::StaticClass(),
			TrackXform,
			this,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			NewTrack->ConfigureStraightSpan(kRailDepthCm);
			NewTrack->FinishSpawning(TrackXform);
			mRailroadTrack = NewTrack;
			OnRep_RailroadTrack();
			ForceNetUpdate();

			const UFGRailroadTrackConnectionComponent* C0 = NewTrack->GetConnection(0);
			const UFGRailroadTrackConnectionComponent* C1 = NewTrack->GetConnection(1);
			const int32 BuildGunResp = IsValid(NewTrack->mCollisionComponent)
				? static_cast<int32>(NewTrack->mCollisionComponent->GetCollisionResponseToChannel(ECC_GameTraceChannel5))
				: -1;
			const int32 WorldDynResp = IsValid(NewTrack->mCollisionComponent)
				? static_cast<int32>(NewTrack->mCollisionComponent->GetCollisionResponseToChannel(ECC_WorldDynamic))
				: -1;
			UE_LOG(LogSatisfactoryDrawbridge, Log,
				TEXT("%s: Spawned invisible built-in 24m ASDBRailDrawbridgeTrack '%s' (Conn0=%s, Conn1=%s, BuildGun=%d, WorldDynamic=%d)."),
				*GetName(),
				*NewTrack->GetName(),
				IsValid(C0) ? *C0->GetConnectorLocation().ToCompactString() : TEXT("None"),
				IsValid(C1) ? *C1->GetConnectorLocation().ToCompactString() : TEXT("None"),
				BuildGunResp,
				WorldDynResp);
		}
	}
	else
	{
		OnRep_RailroadTrack();
	}

	TryConnectTrackEndpoints();
}

void ASDBBuildableRailDrawbridge::TryConnectTrackEndpoints()
{
	if (!HasAuthority() || !IsValid(mRailroadTrack))
	{
		return;
	}

	TSet<UFGRailroadTrackConnectionComponent*> Ignored;
	if (UFGRailroadTrackConnectionComponent* C0 = mRailroadTrack->GetConnection(0)) { Ignored.Add(C0); }
	if (UFGRailroadTrackConnectionComponent* C1 = mRailroadTrack->GetConnection(1)) { Ignored.Add(C1); }

	for (int32 Idx = 0; Idx < 2; ++Idx)
	{
		UFGRailroadTrackConnectionComponent* Conn = mRailroadTrack->GetConnection(Idx);
		if (!IsValid(Conn) || Conn->IsConnected())
		{
			continue;
		}
		UFGRailroadTrackConnectionComponent* OtherConn =
			UFGRailroadTrackConnectionComponent::FindClosestOverlappingConnection(
				Conn, Conn->GetConnectorLocation(), 120.0f, Ignored);
		if (IsValid(OtherConn) && Conn->CanConnectTo(OtherConn))
		{
			Conn->AddConnection(OtherConn);
			UE_LOG(LogSatisfactoryDrawbridge, Log,
				TEXT("%s: Auto-welded track endpoint %d to '%s'."),
				*GetName(), Idx, *GetNameSafe(OtherConn->GetOwner()));
		}
	}
}

void ASDBBuildableRailDrawbridge::CleanupBuiltInTrackOnDismantle()
{
	if (!HasAuthority() || mCleanedUpTrackOnDismantle)
	{
		return;
	}
	mCleanedUpTrackOnDismantle = true;

	if (ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get())
	{
		Partner->UnlinkFacingPartner(this);
	}
	mPartnerDrawbridge.Reset();

	if (IsValid(mRailroadTrack) && !mRailroadTrack->IsActorBeingDestroyed())
	{
		for (int32 Idx = 0; Idx < 2; ++Idx)
		{
			if (UFGRailroadTrackConnectionComponent* Conn = mRailroadTrack->GetConnection(Idx))
			{
				const TArray<UFGRailroadTrackConnectionComponent*> Connected = Conn->GetConnections();
				for (UFGRailroadTrackConnectionComponent* Other : Connected)
				{
					if (IsValid(Other))
					{
						Conn->RemoveConnection(Other);
					}
				}
			}
		}
		mRailroadTrack->Destroy();
	}
	mRailroadTrack = nullptr;
}

bool ASDBBuildableRailDrawbridge::CanDismantle_Implementation() const
{
	if (IsValid(mRailroadTrack) && mRailroadTrack->IsOccupied())
	{
		return false;
	}
	return Super::CanDismantle_Implementation();
}

void ASDBBuildableRailDrawbridge::GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const
{
	Super::GetChildDismantleActors_Implementation(out_ChildDismantleActors);
}

void ASDBBuildableRailDrawbridge::Dismantle_Implementation()
{
	CleanupBuiltInTrackOnDismantle();
	Super::Dismantle_Implementation();
}

void ASDBBuildableRailDrawbridge::ApplyModeVisualFeedback()
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}

	const auto Mode = DecodeRailMode(mDrawbridgeModeRaw);
	const TCHAR* MatPath = kRailBeaconAutoMatPath;
	FLinearColor LightColor(1.0f, 0.60f, 0.12f);
	float Intensity = 45.0f;

	switch (Mode)
	{
	case SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen:
		MatPath = kRailBeaconOpenMatPath;
		LightColor = FLinearColor(0.14f, 0.96f, 0.38f);
		Intensity = 52.0f;
		break;
	case SDBDrawbridgeCore::EDrawbridgeMode::AlwaysClosed:
		MatPath = kRailBeaconClosedMatPath;
		LightColor = FLinearColor(1.0f, 0.16f, 0.12f);
		Intensity = 52.0f;
		break;
	case SDBDrawbridgeCore::EDrawbridgeMode::Auto:
	default:
		break;
	}

	if (IsValid(mFrameMesh) && mBeaconMaterialSlotIndex != INDEX_NONE)
	{
		if (UMaterialInterface* BeaconMat = LoadAndKeepRailMat(MatPath))
		{
			mFrameMesh->SetMaterial(mBeaconMaterialSlotIndex, BeaconMat);
		}
	}
	if (IsValid(mBeaconLightLeft))
	{
		mBeaconLightLeft->SetLightColor(LightColor, true);
		mBeaconLightLeft->SetIntensity(Intensity);
	}
	if (IsValid(mBeaconLightRight))
	{
		mBeaconLightRight->SetLightColor(LightColor, true);
		mBeaconLightRight->SetIntensity(Intensity);
	}
#endif
}

void ASDBBuildableRailDrawbridge::ApplyKinematics(float SmoothedAlpha, bool bUpdateClientCosmetics)
{
	const float LeafPitchDeg = SDBDrawbridgeCore::ComputeLeafPitchDeg(
		SmoothedAlpha, SDBDrawbridgeCore::kRailClosedLeafPitchDeg);
	if (IsValid(mLeafPivot))
	{
		mLeafPivot->SetRelativeRotation(FRotator(LeafPitchDeg, 0.0f, 0.0f));
	}

	if (!bUpdateClientCosmetics || IsRunningDedicatedServer())
	{
		return;
	}

	if (IsValid(mHoistDrumMesh))
	{
		const float HoistAngleDeg = SDBDrawbridgeCore::ComputeWinchAngleDeg(
			SmoothedAlpha, SDBDrawbridgeCore::kRailWinchTotalTurnsDeg);
		mHoistDrumMesh->SetRelativeRotation(FRotator(HoistAngleDeg, 0.0f, 0.0f));
	}

	const auto CablePose = SDBDrawbridgeCore::ComputeCablePoseXZ(
		kRailPivotXCm,
		kRailPivotZCm,
		kRailLeafCableAnchorXCm,
		kRailLeafCableAnchorZCm,
		kRailHoistXCm,
		kRailHoistZCm,
		LeafPitchDeg,
		kRailCableBaseLengthCm);

	const FRotator CableRot(CablePose.PitchDeg, 0.0f, 0.0f);
	const FVector CableScale(CablePose.ScaleX, 1.0f, 1.0f);

	if (IsValid(mCableMeshLeft))
	{
		mCableMeshLeft->SetRelativeRotation(CableRot);
		mCableMeshLeft->SetRelativeScale3D(CableScale);
	}
	if (IsValid(mCableMeshRight))
	{
		mCableMeshRight->SetRelativeRotation(CableRot);
		mCableMeshRight->SetRelativeScale3D(CableScale);
	}
}

void ASDBBuildableRailDrawbridge::PostInitProperties()
{
	Super::PostInitProperties();
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		ApplyCachedVisualMeshes();
		ApplyCollisionPolicy();
	}
}

void ASDBBuildableRailDrawbridge::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
}

void ASDBBuildableRailDrawbridge::BeginPlay()
{
	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();

	Super::BeginPlay();

	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
	PushCustomizationToMeshes(GetCustomizationData_Native());

	if (HasAuthority())
	{
		EnsureBuiltInRailroadTrack();

		if (IsValid(mPawnDetector))
		{
			mPawnDetector->OnComponentBeginOverlap.AddUniqueDynamic(this, &ASDBBuildableRailDrawbridge::HandlePawnOverlapBegin);
			mPawnDetector->OnComponentEndOverlap.AddUniqueDynamic(this, &ASDBBuildableRailDrawbridge::HandlePawnOverlapEnd);

			TArray<AActor*> InitialPawns;
			mPawnDetector->GetOverlappingActors(InitialPawns, APawn::StaticClass());
			for (AActor* PawnActor : InitialPawns)
			{
				if (APawn* P = Cast<APawn>(PawnActor))
				{
					mOverlappingPawns.Add(P);
				}
			}
		}

		const auto Mode = DecodeRailMode(mDrawbridgeModeRaw);
		ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get();
		const bool bAnyPresent = IsLocalPresenceDetected()
			|| (IsValid(Partner) && !Partner->IsActorBeingDestroyed() && Partner->IsLocalPresenceDetected());
		mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
			Mode, bAnyPresent, 0.0f, mAutoState, SDBDrawbridgeCore::kRailAutoCloseGraceSec);
		mTargetOpen = mAutoState.bDesiredOpen;
	}

	if (!mInitializedPose)
	{
		const auto Mode = DecodeRailMode(mDrawbridgeModeRaw);
		mOpenProgress = (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen || mTargetOpen) ? 1.0f : 0.0f;
		mInitializedPose = true;
	}
	ApplyKinematics(SDBDrawbridgeCore::SmoothStep01(mOpenProgress), !IsRunningDedicatedServer());
}

void ASDBBuildableRailDrawbridge::PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion)
{
	Super::PostLoadGame_Implementation(saveVersion, gameVersion);
	const auto Mode = DecodeRailMode(mDrawbridgeModeRaw);
	if (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen)
	{
		mTargetOpen = true;
		mOpenProgress = 1.0f;
	}
	else if (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysClosed)
	{
		mTargetOpen = false;
		mOpenProgress = 0.0f;
	}
	else
	{
		mOpenProgress = mTargetOpen ? 1.0f : 0.0f;
	}
	mInitializedPose = true;

	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
	PushCustomizationToMeshes(GetCustomizationData_Native());
	ApplyKinematics(SDBDrawbridgeCore::SmoothStep01(mOpenProgress), !IsRunningDedicatedServer());

	if (HasAuthority())
	{
		RefreshPartnerLink();
		EnsureBuiltInRailroadTrack();
	}
}

void ASDBBuildableRailDrawbridge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		CleanupBuiltInTrackOnDismantle();
	}
	else if (ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get())
	{
		Partner->UnlinkFacingPartner(this);
		mPartnerDrawbridge.Reset();
	}
	mOverlappingPawns.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASDBBuildableRailDrawbridge::HandlePawnOverlapBegin(
	UPrimitiveComponent* /*OverlappedComp*/,
	AActor* OtherActor,
	UPrimitiveComponent* /*OtherComp*/,
	int32 /*OtherBodyIndex*/,
	bool /*bFromSweep*/,
	const FHitResult& /*SweepResult*/)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		if (!Pawn->IsA<AFGRailroadVehicle>())
		{
			mOverlappingPawns.Add(Pawn);
		}
	}
}

void ASDBBuildableRailDrawbridge::HandlePawnOverlapEnd(
	UPrimitiveComponent* /*OverlappedComp*/,
	AActor* OtherActor,
	UPrimitiveComponent* /*OtherComp*/,
	int32 /*OtherBodyIndex*/)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		mOverlappingPawns.Remove(Pawn);
	}
}

void ASDBBuildableRailDrawbridge::OnUse_Implementation(AFGCharacterPlayer* /*byCharacter*/, const FUseState& /*state*/)
{
	if (!HasAuthority())
	{
		return;
	}

	FlushNetDormancy();
	const auto NextMode = SDBDrawbridgeCore::CycleDrawbridgeMode(DecodeRailMode(mDrawbridgeModeRaw));
	mDrawbridgeModeRaw = static_cast<uint8>(NextMode);

	ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get();
	const bool bAnyPresent = IsLocalPresenceDetected()
		|| (IsValid(Partner) && !Partner->IsActorBeingDestroyed() && Partner->IsLocalPresenceDetected());
	mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
		NextMode, bAnyPresent, 0.0f, mAutoState, SDBDrawbridgeCore::kRailAutoCloseGraceSec);

	const bool bTargetChanged = (mTargetOpen != mAutoState.bDesiredOpen);
	mTargetOpen = mAutoState.bDesiredOpen;

	OnRep_DrawbridgeMode();
	if (bTargetChanged)
	{
		OnRep_TargetOpen();
	}
	ForceNetUpdate();

	if (IsValid(Partner) && !Partner->IsActorBeingDestroyed())
	{
		Partner->ApplySyncedModeFromPartner(mDrawbridgeModeRaw);
	}
}

FText ASDBBuildableRailDrawbridge::GetLookAtDecription_Implementation(
	AFGCharacterPlayer* byCharacter,
	const FUseState& /*state*/) const
{
	AFGPlayerController* PC = Cast<AFGPlayerController>(byCharacter ? byCharacter->GetController() : nullptr);
	const FText KeyText = PC ? PC->GetKeyNameForUseAction() : FText::FromString(TEXT("E"));

	const auto CurMode = DecodeRailMode(mDrawbridgeModeRaw);
	const auto NextMode = SDBDrawbridgeCore::CycleDrawbridgeMode(CurMode);
	const TCHAR* PairSuffix = mPartnerDrawbridge.IsValid() ? TEXT(" [48m Paired]") : TEXT("");

	return FText::FromString(FString::Printf(
		TEXT("Press [%s] to Set %s (Railway Bascule Drawbridge%s — Currently: %s)"),
		*KeyText.ToString(),
		UTF8_TO_TCHAR(SDBDrawbridgeCore::ModeDisplayName(NextMode)),
		PairSuffix,
		UTF8_TO_TCHAR(SDBDrawbridgeCore::ModeDisplayName(CurMode))));
}

void ASDBBuildableRailDrawbridge::OnRep_RailroadTrack()
{
	if (IsValid(mRailroadTrack))
	{
		mRailroadTrack->SetIsOwnedByPlatform(true);
		mRailroadTrack->SetParentBuildableActor(this);
	}
}

void ASDBBuildableRailDrawbridge::OnRep_DrawbridgeMode()
{
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();

	if (!IsRunningDedicatedServer() && mInitializedPose)
	{
#if !UE_SERVER
		if (UWorld* World = GetWorld())
		{
			const FVector SfxLoc = GetActorTransform().TransformPosition(FVector(-1030.0f, 0.0f, 400.0f));
			FSDBAudioHelper::PlayOneShotAtLocation(World, kRailSfxSwitchPath, SfxLoc, true, 0.75f, 0.86f);
		}
#endif
	}
}

void ASDBBuildableRailDrawbridge::OnRep_TargetOpen()
{
	if (!IsRunningDedicatedServer() && mInitializedPose)
	{
#if !UE_SERVER
		if (UWorld* World = GetWorld())
		{
			const double Now = World->GetTimeSeconds();
			if ((Now - mLastHoistSfxSec) >= 0.45)
			{
				mLastHoistSfxSec = Now;
				const FVector HoistWorld = GetActorTransform().TransformPosition(FVector(kRailHoistXCm, 0.0f, kRailHoistZCm));
				// Warm, weighty pitch (0.84x / 0.88x) for heavy steel railway truss & counterweight hoist
				const float Pitch = mTargetOpen ? 0.84f : 0.88f;
				FSDBAudioHelper::PlayOneShotAtLocation(World, kRailSfxHoistPath, HoistWorld, true, 0.82f, Pitch);
			}
		}
#endif
	}
}

void ASDBBuildableRailDrawbridge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		for (auto It = mOverlappingPawns.CreateIterator(); It; ++It)
		{
			if (!It->IsValid())
			{
				It.RemoveCurrent();
			}
		}

		// Immediately clear any stale or destroyed partner pointer
		ASDBBuildableRailDrawbridge* Partner = mPartnerDrawbridge.Get();
		if (mPartnerDrawbridge.IsStale() || (Partner && Partner->IsActorBeingDestroyed()))
		{
			mPartnerDrawbridge.Reset();
			Partner = nullptr;
		}

		const bool bAnyPresent = IsLocalPresenceDetected() || (IsValid(Partner) && Partner->IsLocalPresenceDetected());

		const auto Mode = DecodeRailMode(mDrawbridgeModeRaw);
		mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
			Mode, bAnyPresent, DeltaSeconds, mAutoState, SDBDrawbridgeCore::kRailAutoCloseGraceSec);

		if (mTargetOpen != mAutoState.bDesiredOpen)
		{
			FlushNetDormancy();
			mTargetOpen = mAutoState.bDesiredOpen;
			OnRep_TargetOpen();
			ForceNetUpdate();
		}
	}

	const float PrevProgress = mOpenProgress;
	mOpenProgress = SDBDrawbridgeCore::StepOpenProgress(
		mOpenProgress,
		mTargetOpen,
		DeltaSeconds,
		SDBDrawbridgeCore::kRailLowerDurationSec,
		SDBDrawbridgeCore::kRailRaiseDurationSec);

	if (!FMath::IsNearlyEqual(mOpenProgress, PrevProgress, 1e-5f))
	{
		const float Smoothed = SDBDrawbridgeCore::SmoothStep01(mOpenProgress);
		ApplyKinematics(Smoothed, !IsRunningDedicatedServer());

		if (!IsRunningDedicatedServer())
		{
#if !UE_SERVER
			if (PrevProgress < 1.0f && mOpenProgress >= 1.0f)
			{
				if (UWorld* World = GetWorld())
				{
					const FVector SillWorld = GetActorTransform().TransformPosition(FVector(1100.0f, 0.0f, 50.0f));
					FSDBAudioHelper::PlayOneShotAtLocation(World, kRailSfxLockPath, SillWorld, true, 0.88f, 0.84f);
				}
			}
			else if (PrevProgress > 0.0f && mOpenProgress <= 0.0f)
			{
				if (UWorld* World = GetWorld())
				{
					const FVector LatchWorld = GetActorTransform().TransformPosition(FVector(kRailHoistXCm, 0.0f, 650.0f));
					FSDBAudioHelper::PlayOneShotAtLocation(World, kRailSfxSwitchPath, LatchWorld, true, 0.65f, 0.82f);
				}
			}
#endif
		}
	}
}
