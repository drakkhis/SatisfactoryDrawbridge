#include "Buildables/SDBBuildableDrawbridge.h"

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
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FactoryGame.h"
#include "FGCharacterPlayer.h"
#include "FGFactoryColoringTypes.h"
#include "FGPlayerController.h"
#include "FGSwatchGroup.h"
#include "FGVehicleDetectionComponent.h"
#include "GameFramework/Pawn.h"
#include "Hologram/FGHologramBuildModeDescriptor.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UI/SDBDrawbridgeInteractWidget.h"
#include "WheeledVehicles/FGVehiclePathNode.h"
#include "WheeledVehicles/FGVehiclePathPreset.h"
#include "WheeledVehicles/FGVehiclePathSegment.h"
#include "WheeledVehicles/FGVehicleSubsystem.h"
#include "WheeledVehicles/FGWheeledVehicle.h"

namespace
{
constexpr float kPivotXCm = -710.0f;
constexpr float kPivotZCm = 15.0f;
constexpr float kHoistXCm = -735.0f;
constexpr float kHoistZCm = 725.0f;
constexpr float kCableYCm = 330.0f;
constexpr float kLeafCableAnchorXCm = 710.0f;
constexpr float kLeafCableAnchorZCm = 45.0f;
constexpr float kCableBaseLengthCm = 1000.0f;

constexpr float kFrontPathNodeXCm = -780.0f;
constexpr float kBackPathNodeXCm = 800.0f;
constexpr float kPathNodeSurfaceZCm = 50.0f;

constexpr const TCHAR* kHoistDrumMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_VehicleDrawbridge_HoistDrum.SM_SDB_VehicleDrawbridge_HoistDrum");
constexpr const TCHAR* kCableMeshPath =
	TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_VehicleDrawbridge_Cable.SM_SDB_VehicleDrawbridge_Cable");

constexpr const TCHAR* kBeaconAutoMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Auto.MI_SDB_Beacon_Auto");
constexpr const TCHAR* kBeaconOpenMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Open.MI_SDB_Beacon_Open");
constexpr const TCHAR* kBeaconClosedMatPath =
	TEXT("/SatisfactoryDrawbridge/Materials/MI_SDB_Beacon_Closed.MI_SDB_Beacon_Closed");

constexpr const TCHAR* kSfxHoistMovePath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_HoistMove_01.SW_SDB_HoistMove_01");
constexpr const TCHAR* kSfxDeckLockPath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_DeckLock_01.SW_SDB_DeckLock_01");
constexpr const TCHAR* kSfxModeSwitchPath =
	TEXT("/SatisfactoryDrawbridge/Audio/SW_SDB_ModeSwitch_01.SW_SDB_ModeSwitch_01");

constexpr const TCHAR* kPersistentPathNodeClassPath =
	TEXT("/Game/FactoryGame/Buildable/Vehicle/VehiclePath/Build_VehiclePathNode_DockingStation.Build_VehiclePathNode_DockingStation_C");
constexpr const TCHAR* kUniversalPathSegmentClassPath =
	TEXT("/Game/FactoryGame/Buildable/Vehicle/VehiclePath/Build_VehiclePath_Universal.Build_VehiclePath_Universal_C");
constexpr const TCHAR* kDrawbridgeBuildModeDefaultPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/-Shared/BuildGunModes/BuildMode_Default.BuildMode_Default_C");
constexpr const TCHAR* kDrawbridgeBuildModeReversedPath =
	TEXT("/Game/FactoryGame/Buildable/Factory/-Shared/BuildGunModes/BuildMode_Reversed.BuildMode_Reversed_C");

TMap<FString, TWeakObjectPtr<UStaticMesh>> GCachedVehicleBridgeMeshes;
TMap<FString, TWeakObjectPtr<UMaterialInterface>> GCachedVehicleBridgeMats;
TWeakObjectPtr<UClass> GCachedVehiclePathNodeClass;
TWeakObjectPtr<UClass> GCachedVehiclePathSegmentClass;
TWeakObjectPtr<UClass> GCachedVehicleBuildModeDefault;
TWeakObjectPtr<UClass> GCachedVehicleBuildModeReversed;

UStaticMesh* LoadAndKeepBridgeMesh(const TCHAR* AssetPath)
{
	if (!AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	const FString Key(AssetPath);
	if (TWeakObjectPtr<UStaticMesh>* Found = GCachedVehicleBridgeMeshes.Find(Key))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	UStaticMesh* Loaded = LoadObject<UStaticMesh>(nullptr, AssetPath);
	if (!IsValid(Loaded))
	{
		UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBBuildableDrawbridge: Failed to load mesh '%s'."), AssetPath);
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
	GCachedVehicleBridgeMeshes.Add(Key, Loaded);
	return Loaded;
}

UMaterialInterface* LoadAndKeepBridgeMat(const TCHAR* AssetPath)
{
	if (IsRunningDedicatedServer() || !AssetPath || AssetPath[0] == TEXT('\0'))
	{
		return nullptr;
	}
	const FString Key(AssetPath);
	if (TWeakObjectPtr<UMaterialInterface>* Found = GCachedVehicleBridgeMats.Find(Key))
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
		GCachedVehicleBridgeMats.Add(Key, Loaded);
	}
	return Loaded;
}

TSubclassOf<AFGVehiclePathNode> LoadAndKeepPersistentPathNodeClass()
{
	if (GCachedVehiclePathNodeClass.IsValid())
	{
		return GCachedVehiclePathNodeClass.Get();
	}
	if (UClass* Loaded = LoadClass<AFGVehiclePathNode>(nullptr, kPersistentPathNodeClassPath))
	{
		FSDBModule::KeepAssetAlive(Loaded);
		GCachedVehiclePathNodeClass = Loaded;
		return Loaded;
	}
	UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBBuildableDrawbridge: Failed to load persistent path node class '%s'."), kPersistentPathNodeClassPath);
	return nullptr;
}

TSubclassOf<AFGVehiclePathSegment> LoadAndKeepUniversalPathSegmentClass()
{
	if (GCachedVehiclePathSegmentClass.IsValid())
	{
		return GCachedVehiclePathSegmentClass.Get();
	}
	if (UClass* Loaded = LoadClass<AFGVehiclePathSegment>(nullptr, kUniversalPathSegmentClassPath))
	{
		FSDBModule::KeepAssetAlive(Loaded);
		GCachedVehiclePathSegmentClass = Loaded;
		return Loaded;
	}
	UE_LOG(LogSatisfactoryDrawbridge, Warning, TEXT("SDBBuildableDrawbridge: Failed to load Universal Vehicle Path class '%s'."), kUniversalPathSegmentClassPath);
	return nullptr;
}

TSubclassOf<UFGHologramBuildModeDescriptor> LoadAndKeepDefaultBuildMode()
{
	if (!GCachedVehicleBuildModeDefault.IsValid())
	{
		if (UClass* Loaded = LoadClass<UFGHologramBuildModeDescriptor>(nullptr, kDrawbridgeBuildModeDefaultPath))
		{
			FSDBModule::KeepAssetAlive(Loaded);
			GCachedVehicleBuildModeDefault = Loaded;
		}
		else
		{
			UE_LOG(LogSatisfactoryDrawbridge, Warning,
				TEXT("SDBBuildableDrawbridge: Failed to load Default build mode '%s'."),
				kDrawbridgeBuildModeDefaultPath);
		}
	}
	return GCachedVehicleBuildModeDefault.Get();
}

TSubclassOf<UFGHologramBuildModeDescriptor> LoadAndKeepReversedBuildMode()
{
	if (!GCachedVehicleBuildModeReversed.IsValid())
	{
		if (UClass* Loaded = LoadClass<UFGHologramBuildModeDescriptor>(nullptr, kDrawbridgeBuildModeReversedPath))
		{
			FSDBModule::KeepAssetAlive(Loaded);
			GCachedVehicleBuildModeReversed = Loaded;
		}
		else
		{
			UE_LOG(LogSatisfactoryDrawbridge, Warning,
				TEXT("SDBBuildableDrawbridge: Failed to load Reversed build mode '%s'."),
				kDrawbridgeBuildModeReversedPath);
		}
	}
	return GCachedVehicleBuildModeReversed.Get();
}

void AppendSoftClearance(TArray<FFGClearanceData>& OutList, const FVector& MinCm, const FVector& MaxCm)
{
	FFGClearanceData Entry;
	Entry.Type = EClearanceType::CT_Soft;
	Entry.ClearanceBox = FBox(MinCm, MaxCm);
	Entry.RelativeTransform = FTransform::Identity;
	OutList.Add(MoveTemp(Entry));
}

SDBDrawbridgeCore::EDrawbridgeMode DecodeMode(uint8 RawValue)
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

void ApplyCustomPrimitiveDataToMesh(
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
		// Write strictly indices 0..10 (CDI_LastPlusOne = 11); never touch index 19 (spline data collision).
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

void DetachAndMigrateExternalNodeConnections(AFGVehiclePathNode* Node, AFGBuildable* OwnerBuildable)
{
	if (!IsValid(Node) || Node->IsActorBeingDestroyed() || !IsValid(OwnerBuildable))
	{
		return;
	}
	if (Node->GetArrivingConnections().Num() == 0 && Node->GetLeavingConnections().Num() == 0)
	{
		return;
	}
	AFGVehicleSubsystem* VehicleSys = AFGVehicleSubsystem::Get(OwnerBuildable);
	if (!IsValid(VehicleSys))
	{
		return;
	}

	TSet<TWeakObjectPtr<AFGWheeledVehicle>> AffectedVehicles;
	auto CollectVehicles = [&AffectedVehicles](const TArray<AFGVehiclePathSegment*>& Segments)
	{
		for (AFGVehiclePathSegment* Seg : Segments)
		{
			if (!IsValid(Seg))
			{
				continue;
			}
			for (AFGWheeledVehicle* Veh : Seg->GetVehicles())
			{
				if (IsValid(Veh))
				{
					AffectedVehicles.Add(Veh);
				}
			}
		}
	};
	CollectVehicles(Node->GetArrivingConnections());
	CollectVehicles(Node->GetLeavingConnections());

	AFGVehiclePathNode* PlainNode = VehicleSys->CreateNewVehiclePathNode(Node->GetActorLocation(), OwnerBuildable);
	if (!IsValid(PlainNode))
	{
		return;
	}
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		if (!IsValid(Node) || Node->IsActorBeingDestroyed())
		{
			break;
		}
		if (Node->GetArrivingConnections().Num() == 0 && Node->GetLeavingConnections().Num() == 0)
		{
			break;
		}
		Node->MoveConnectionsToNode(PlainNode);
	}
	for (const TWeakObjectPtr<AFGWheeledVehicle>& WeakVeh : AffectedVehicles)
	{
		if (AFGWheeledVehicle* Veh = WeakVeh.Get())
		{
			if (AFGVehiclePathSegment* NewSeg = Veh->CalculateCurrentVehiclePathSegmentFromVehicleLocation())
			{
				Veh->SetCurrentVehiclePathSegment(NewSeg, false);
			}
		}
	}
}
} // namespace

// ===========================================================================
// ASDBDrawbridgeHologram
// ===========================================================================

ASDBDrawbridgeHologram::ASDBDrawbridgeHologram()
{
	mOnlyAllowLineZoop = false;
	mFineTuneRotationStep = 90;
	mSnapVerticalHitZoneRatio = 0.0f;
}

void ASDBDrawbridgeHologram::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASDBDrawbridgeHologram, mReversedPathDirection);
}

void ASDBDrawbridgeHologram::BeginPlay()
{
	Super::BeginPlay();
	mWidth = 800.0f;
	mDepth = 1600.0f;
	mHeight = 100.0f;
	mElevation = 0.0f;
	mIsFrame = false;

	if (TSubclassOf<UFGHologramBuildModeDescriptor> DefaultMode = LoadAndKeepDefaultBuildMode())
	{
		mDefaultBuildMode = DefaultMode;
	}
	mReversedPathDirection = IsCurrentBuildMode(LoadAndKeepReversedBuildMode());

#if !UE_SERVER
	if (!IsRunningDedicatedServer() && !IsRunningCommandlet())
	{
		if (AFGVehicleSubsystem* VehicleSys = AFGVehicleSubsystem::Get(this))
		{
			mActivePathVisualizationHandle = MakeShared<FVehiclePathVisualizationHandle>();
			mActivePathVisualizationHandle->Priority = 10;
			if (TSubclassOf<AFGVehiclePathSegment> SegClass = LoadAndKeepUniversalPathSegmentClass())
			{
				if (const AFGVehiclePathSegment* SegCDO = Cast<AFGVehiclePathSegment>(SegClass->GetDefaultObject()))
				{
					for (UFGVehiclePathPreset* Preset : SegCDO->GetAllowedVehicleTypes())
					{
						if (IsValid(Preset))
						{
							mActivePathVisualizationHandle->VisualizationPresets.AddUnique(Preset);
						}
					}
				}
			}
			VehicleSys->RequestVehiclePathVisualization(mActivePathVisualizationHandle);
		}
		RebuildDirectionPreview(true);
	}
#endif
}

void ASDBDrawbridgeHologram::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if !UE_SERVER
	if (mActivePathVisualizationHandle.IsValid())
	{
		if (AFGVehicleSubsystem* VehicleSys = AFGVehicleSubsystem::Get(this))
		{
			VehicleSys->RemoveVehiclePathVisualization(mActivePathVisualizationHandle);
		}
		mActivePathVisualizationHandle.Reset();
	}
	for (USplineMeshComponent* SMC : mPreviewSplineMeshes)
	{
		if (IsValid(SMC))
		{
			SMC->DestroyComponent();
		}
	}
	mPreviewSplineMeshes.Reset();
	mPreviewOriginalMaterials.Reset();
#endif
	Super::EndPlay(EndPlayReason);
}

void ASDBDrawbridgeHologram::SetMaterialState(EHologramMaterialState state)
{
	Super::SetMaterialState(state);
#if !UE_SERVER
	if (!IsRunningDedicatedServer())
	{
		const int32 Count = FMath::Min(mPreviewSplineMeshes.Num(), mPreviewOriginalMaterials.Num());
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			USplineMeshComponent* SMC = mPreviewSplineMeshes[Idx];
			UMaterialInterface* OrigMat = mPreviewOriginalMaterials[Idx];
			if (IsValid(SMC))
			{
				if (IsValid(OrigMat))
				{
					SMC->SetMaterial(0, OrigMat);
				}
				SMC->SetRenderCustomDepth(false);
			}
		}
	}
#endif
}

bool ASDBDrawbridgeHologram::ComputeEffectivePreviewReversed() const
{
	bool bHasFacingPartner = false;
	bool bPartnerReversed = false;
	if (const ASDBBuildableDrawbridgeBase* Partner = Cast<ASDBBuildableDrawbridgeBase>(mSnappedBuilding))
	{
		const FVector MyLoc = GetActorLocation();
		const FVector MyFwd = GetActorForwardVector().GetSafeNormal2D();
		const FVector OtherLoc = Partner->GetActorLocation();
		const FVector OtherFwd = Partner->GetActorForwardVector().GetSafeNormal2D();
		if (SDBDrawbridgeCore::AreDrawbridgesFacingNoseToNose(
			MyLoc.X, MyLoc.Y, MyLoc.Z, MyFwd.X, MyFwd.Y,
			OtherLoc.X, OtherLoc.Y, OtherLoc.Z, OtherFwd.X, OtherFwd.Y))
		{
			bHasFacingPartner = true;
			bPartnerReversed = Partner->IsPathDirectionReversed();
		}
	}
	return SDBDrawbridgeCore::ResolveHologramPreviewReversed(
		bHasFacingPartner, bPartnerReversed, mReversedPathDirection);
}

void ASDBDrawbridgeHologram::RebuildDirectionPreview(bool bForce)
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet() || !IsValid(RootComponent))
	{
		return;
	}

	const bool bPreviewReversed = ComputeEffectivePreviewReversed();
	if (!bForce && mHasBuiltDirectionPreview && bPreviewReversed == mLastPreviewReversed)
	{
		return;
	}

	for (USplineMeshComponent* SMC : mPreviewSplineMeshes)
	{
		if (IsValid(SMC))
		{
			SMC->DestroyComponent();
		}
	}
	mPreviewSplineMeshes.Reset();
	mPreviewOriginalMaterials.Reset();

	if (!IsValid(mPathPreviewSpline))
	{
		mPathPreviewSpline = NewObject<USplineComponent>(this, TEXT("DrawbridgePathPreviewSpline"));
		if (IsValid(mPathPreviewSpline))
		{
			mPathPreviewSpline->SetMobility(EComponentMobility::Movable);
			mPathPreviewSpline->SetupAttachment(RootComponent);
			mPathPreviewSpline->RegisterComponent();
		}
	}
	if (!IsValid(mPathPreviewSpline))
	{
		return;
	}

	const float StartX = bPreviewReversed ? kBackPathNodeXCm : kFrontPathNodeXCm;
	const float EndX = bPreviewReversed ? kFrontPathNodeXCm : kBackPathNodeXCm;
	const FVector LocalStart(StartX, 0.0f, kPathNodeSurfaceZCm);
	const FVector LocalEnd(EndX, 0.0f, kPathNodeSurfaceZCm);
	const FVector LocalTangent(EndX - StartX, 0.0f, 0.0f);

	mPathPreviewSpline->ClearSplinePoints(false);
	mPathPreviewSpline->AddSplinePoint(LocalStart, ESplineCoordinateSpace::Local, false);
	mPathPreviewSpline->AddSplinePoint(LocalEnd, ESplineCoordinateSpace::Local, false);
	mPathPreviewSpline->SetTangentAtSplinePoint(0, LocalTangent, ESplineCoordinateSpace::Local, false);
	mPathPreviewSpline->SetTangentAtSplinePoint(1, LocalTangent, ESplineCoordinateSpace::Local, false);
	mPathPreviewSpline->UpdateSpline();

	if (TSubclassOf<AFGVehiclePathSegment> SegClass = LoadAndKeepUniversalPathSegmentClass())
	{
		if (const AFGVehiclePathSegment* SegCDO = Cast<AFGVehiclePathSegment>(SegClass->GetDefaultObject()))
		{
			FVehiclePathVisualizationInfo VisInfo;
			VisInfo.bIsSegmentRelevant = true;
			VisInfo.bIsSegmentDeadEnd = false;
			VisInfo.bIsSegmentAnIntersection = false;

			SegCDO->CreateSplineMeshComponents(
				mPathPreviewSpline,
				VisInfo,
				mPreviewSplineMeshes,
				[this](UStaticMesh* StaticMesh) -> USplineMeshComponent*
				{
					USplineMeshComponent* SMC = NewObject<USplineMeshComponent>(this);
					if (IsValid(SMC))
					{
						SMC->SetMobility(EComponentMobility::Movable);
						SMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
						SMC->SetGenerateOverlapEvents(false);
						SMC->SetCastShadow(false);
						if (IsValid(StaticMesh))
						{
							SMC->SetStaticMesh(StaticMesh);
						}
						SMC->SetupAttachment(RootComponent);
						SMC->RegisterComponent();
					}
					return SMC;
				});

			mPreviewOriginalMaterials.Reserve(mPreviewSplineMeshes.Num());
			for (USplineMeshComponent* SMC : mPreviewSplineMeshes)
			{
				UMaterialInterface* Mat = IsValid(SMC) ? SMC->GetMaterial(0) : nullptr;
				mPreviewOriginalMaterials.Add(Mat);
				if (IsValid(SMC))
				{
					SMC->SetRenderCustomDepth(false);
				}
			}
		}
	}

	mLastPreviewReversed = bPreviewReversed;
	mHasBuiltDirectionPreview = true;
#else
	(void)bForce;
#endif
}

void ASDBDrawbridgeHologram::GetSupportedBuildModes_Implementation(
	TArray<TSubclassOf<UFGBuildGunModeDescriptor>>& out_buildmodes) const
{
	out_buildmodes.Reset();
	if (TSubclassOf<UFGHologramBuildModeDescriptor> DefaultMode = LoadAndKeepDefaultBuildMode())
	{
		out_buildmodes.Add(DefaultMode);
	}
	else if (IsValid(GetDefaultBuildGunMode()))
	{
		out_buildmodes.Add(GetDefaultBuildGunMode());
	}
	if (TSubclassOf<UFGHologramBuildModeDescriptor> ReversedMode = LoadAndKeepReversedBuildMode())
	{
		out_buildmodes.Add(ReversedMode);
	}
}

void ASDBDrawbridgeHologram::OnBuildModeChanged(TSubclassOf<UFGHologramBuildModeDescriptor> buildMode)
{
	Super::OnBuildModeChanged(buildMode);
	mReversedPathDirection = (buildMode == LoadAndKeepReversedBuildMode());
	RebuildDirectionPreview(false);
}

TSubclassOf<UFGHologramBuildModeDescriptor> ASDBDrawbridgeHologram::SampleBuildGunMode(AFGBuildable* buildable) const
{
	if (const ASDBBuildableDrawbridgeBase* Bridge = Cast<ASDBBuildableDrawbridgeBase>(buildable))
	{
		return Bridge->IsPathDirectionReversed()
			? LoadAndKeepReversedBuildMode()
			: LoadAndKeepDefaultBuildMode();
	}
	return Super::SampleBuildGunMode(buildable);
}

void ASDBDrawbridgeHologram::ConfigureActor(AFGBuildable* inBuildable) const
{
	Super::ConfigureActor(inBuildable);
	if (ASDBBuildableDrawbridgeBase* Bridge = Cast<ASDBBuildableDrawbridgeBase>(inBuildable))
	{
		Bridge->SetPathDirectionReversed(mReversedPathDirection);
	}
}

void ASDBDrawbridgeHologram::SerializeConstructMessage(FArchive& ar, FNetConstructionID id)
{
	Super::SerializeConstructMessage(ar, id);
	ar << mReversedPathDirection;
}

bool ASDBDrawbridgeHologram::TrySnapToActor(const FHitResult& hitResult)
{
	AActor* HitActor = hitResult.GetActor();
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

	// Snapping onto the far (+X) tip of an existing Vehicle Drawbridge defaults to 180 deg
	// (nose-to-nose 32m synchronized double-leaf crossing) with zero scrolling required.
	const bool bSnappingToDrawbridgeFarTip =
		OtherFound->IsA<ASDBBuildableDrawbridgeBase>() && EdgeDirLocal.X > 0.5f;
	const int32 DefaultQuarterTurnOffset = bSnappingToDrawbridgeFarTip ? 2 : 0;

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
	RebuildDirectionPreview(false);
	return true;
}

void ASDBDrawbridgeHologram::SetHologramLocationAndRotation(const FHitResult& hitResult)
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
	RebuildDirectionPreview(false);
}

// ===========================================================================
// ASDBBuildableDrawbridgeBase
// ===========================================================================

ASDBBuildableDrawbridgeBase::ASDBBuildableDrawbridgeBase()
{
	mWidth = 800.0f;
	mDepth = 1600.0f;
	mHeight = 100.0f;
	mElevation = 0.0f;
	mIsFrame = false;

	mHologramClass = ASDBDrawbridgeHologram::StaticClass();
	mIsUseable = true;
#if !UE_SERVER
	if (!IsRunningDedicatedServer())
	{
		mInteractWidgetSoftClass = TSoftClassPtr<UFGInteractWidget>(USDBDrawbridgeInteractWidget::StaticClass());
	}
#else
	mInteractWidgetSoftClass = nullptr;
#endif
	mAllowColoring = true;
	mAllowPatterning = false;
	mShouldApplyCustomizationData = true;
	mSwatchGroup = UFGSwatchGroup_Standard::StaticClass();
	mCanContainLightweightInstances = false;
	mManagedByLightweightBuildableSubsystem = false;
	mSkipBuildEffect = false;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// Keep soft clearance strictly below Z=+50 cm deck plane so Vehicle Paths never warn of overlap.
	mClearanceData.Reset();
	AppendSoftClearance(mClearanceData, FVector(-795.0f, -395.0f, -48.0f), FVector(795.0f, 395.0f, 36.0f));

	// 1. Fixed Gantry Arch, Apron & Far-Bank Abutment
	mFrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawbridgeFrameMesh"));
	mFrameMesh->SetupAttachment(RootComponent);
	mFrameMesh->SetMobility(EComponentMobility::Stationary);

	// 2. Permanent Invisible WorldStatic Roadway Floor (confined strictly to Z=[-50..+50] cm deck slab)
	mVehiclePathFloorBox = CreateDefaultSubobject<UBoxComponent>(TEXT("VehiclePathInvisibleFloor"));
	mVehiclePathFloorBox->SetupAttachment(RootComponent);
	mVehiclePathFloorBox->SetRelativeLocation(FVector::ZeroVector);
	mVehiclePathFloorBox->InitBoxExtent(FVector(800.0f, 400.0f, 50.0f));
	mVehiclePathFloorBox->SetMobility(EComponentMobility::Static);
	mVehiclePathFloorBox->SetHiddenInGame(true);
	mVehiclePathFloorBox->SetVisibility(false, false);
	mVehiclePathFloorBox->SetCanEverAffectNavigation(true);

	// 3. Hinge Pivot + Moving Visual Leaf + Moving WorldDynamic Deck/Barrier Collider
	mLeafPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DrawbridgeLeafPivot"));
	mLeafPivot->SetupAttachment(RootComponent);
	mLeafPivot->SetRelativeLocation(FVector(kPivotXCm, 0.0f, kPivotZCm));
	mLeafPivot->SetMobility(EComponentMobility::Movable);

	mLeafMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawbridgeLeafMesh"));
	mLeafMesh->SetupAttachment(mLeafPivot);
	mLeafMesh->SetMobility(EComponentMobility::Movable);
	mLeafMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mLeafMesh->SetGenerateOverlapEvents(false);

	mLeafDeckCollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("DrawbridgeLeafCollision"));
	mLeafDeckCollisionBox->SetupAttachment(mLeafPivot);
	mLeafDeckCollisionBox->SetRelativeLocation(FVector(743.0f, 0.0f, -8.0f));
	mLeafDeckCollisionBox->InitBoxExtent(FVector(743.0f, 336.0f, 43.0f));
	mLeafDeckCollisionBox->SetMobility(EComponentMobility::Movable);
	mLeafDeckCollisionBox->SetHiddenInGame(true);
	mLeafDeckCollisionBox->SetVisibility(false, false);

	// 4. Overhead Motorized Hoist Drum + Dynamically Aimed Braided Steel Wire-Rope Cables
	mHoistDrumMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawbridgeHoistDrum"));
	mHoistDrumMesh->SetupAttachment(RootComponent);
	mHoistDrumMesh->SetRelativeLocation(FVector(kHoistXCm, 0.0f, kHoistZCm));
	mHoistDrumMesh->SetMobility(EComponentMobility::Movable);
	mHoistDrumMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mHoistDrumMesh->SetGenerateOverlapEvents(false);

	mCableMeshLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawbridgeCableLeft"));
	mCableMeshLeft->SetupAttachment(RootComponent);
	mCableMeshLeft->SetRelativeLocation(FVector(kHoistXCm, -kCableYCm, kHoistZCm));
	mCableMeshLeft->SetMobility(EComponentMobility::Movable);
	mCableMeshLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mCableMeshLeft->SetGenerateOverlapEvents(false);

	mCableMeshRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DrawbridgeCableRight"));
	mCableMeshRight->SetupAttachment(RootComponent);
	mCableMeshRight->SetRelativeLocation(FVector(kHoistXCm, kCableYCm, kHoistZCm));
	mCableMeshRight->SetMobility(EComponentMobility::Movable);
	mCableMeshRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	mCableMeshRight->SetGenerateOverlapEvents(false);

	// 5. Subtle Diegetic FICSIT LED Status Beacon Lights
	auto InitPierLight = [](UPointLightComponent* Light, float YCm)
	{
		Light->SetRelativeLocation(FVector(-664.0f, YCm, 385.0f));
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(28.0f);
		Light->SetAttenuationRadius(700.0f);
		Light->SetSourceRadius(10.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.60f, 0.12f), true);
		Light->bUseInverseSquaredFalloff = true;
		Light->SetCastShadows(false);
	};
	mBeaconLightLeft = CreateDefaultSubobject<UPointLightComponent>(TEXT("DrawbridgeBeaconLightL"));
	mBeaconLightLeft->SetupAttachment(RootComponent);
	InitPierLight(mBeaconLightLeft, -372.0f);

	mBeaconLightRight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DrawbridgeBeaconLightR"));
	mBeaconLightRight->SetupAttachment(RootComponent);
	InitPierLight(mBeaconLightRight, 372.0f);

	// 6. Dual Proximity Detection (16m vehicle approach lead & 9m Pioneer lead past EACH end)
	mVehicleDetector = CreateDefaultSubobject<UFGVehicleDetectionComponent>(TEXT("DrawbridgeVehicleDetector"));
	mVehicleDetector->SetupAttachment(RootComponent);
	mVehicleDetector->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
	mVehicleDetector->InitBoxExtent(FVector(2400.0f, 500.0f, 420.0f));
	mVehicleDetector->SetMobility(EComponentMobility::Movable);
	mVehicleDetector->SetHiddenInGame(true);

	// NOTE: Never use Satisfactory's "OverlapOnlyPawn" profile here — DefaultEngine.ini edits
	// OverlapOnlyPawn to BLOCK BuildGun, Visibility, WorldStatic, and WeaponInstantHit!
	mPawnDetector = CreateDefaultSubobject<UBoxComponent>(TEXT("DrawbridgePawnDetector"));
	mPawnDetector->SetupAttachment(RootComponent);
	mPawnDetector->SetRelativeLocation(FVector(0.0f, 0.0f, 180.0f));
	mPawnDetector->InitBoxExtent(FVector(1700.0f, 440.0f, 240.0f));
	mPawnDetector->SetMobility(EComponentMobility::Movable);
	mPawnDetector->SetHiddenInGame(true);
	mPawnDetector->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	mPawnDetector->SetCollisionObjectType(ECC_WorldDynamic);
	mPawnDetector->SetCollisionResponseToAllChannels(ECR_Ignore);
	mPawnDetector->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	mPawnDetector->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	mPawnDetector->SetGenerateOverlapEvents(true);

	ApplyCollisionPolicy();
}

void ASDBBuildableDrawbridgeBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mFrontPathNode);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mBackPathNode);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mBuiltInPathSegment);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mReversedPathDirection);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mDrawbridgeModeRaw);
	DOREPLIFETIME(ASDBBuildableDrawbridgeBase, mTargetOpen);
}

void ASDBBuildableDrawbridgeBase::ConfigureCDOVisualsFor(ASDBBuildableDrawbridgeBase* TargetCDO)
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet() || !IsValid(TargetCDO))
	{
		return;
	}

	LoadAndKeepPersistentPathNodeClass();
	LoadAndKeepUniversalPathSegmentClass();
	LoadAndKeepDefaultBuildMode();
	LoadAndKeepReversedBuildMode();

	UStaticMesh* FrameMesh = LoadAndKeepBridgeMesh(TargetCDO->mFrameMeshAssetPath);
	if (IsValid(FrameMesh) && IsValid(TargetCDO->mFrameMesh))
	{
		TargetCDO->mFrameMesh->SetStaticMesh(FrameMesh);
	}

	UStaticMesh* LeafMesh = LoadAndKeepBridgeMesh(TargetCDO->mLeafMeshAssetPath);
	if (IsValid(LeafMesh) && IsValid(TargetCDO->mLeafMesh))
	{
		TargetCDO->mLeafMesh->SetStaticMesh(LeafMesh);
	}

	if (!IsRunningDedicatedServer())
	{
		if (UStaticMesh* HoistMesh = LoadAndKeepBridgeMesh(kHoistDrumMeshPath))
		{
			if (IsValid(TargetCDO->mHoistDrumMesh))
			{
				TargetCDO->mHoistDrumMesh->SetStaticMesh(HoistMesh);
			}
		}
		if (UStaticMesh* CableMesh = LoadAndKeepBridgeMesh(kCableMeshPath))
		{
			if (IsValid(TargetCDO->mCableMeshLeft)) { TargetCDO->mCableMeshLeft->SetStaticMesh(CableMesh); }
			if (IsValid(TargetCDO->mCableMeshRight)) { TargetCDO->mCableMeshRight->SetStaticMesh(CableMesh); }
		}

		LoadAndKeepBridgeMat(kBeaconAutoMatPath);
		LoadAndKeepBridgeMat(kBeaconOpenMatPath);
		LoadAndKeepBridgeMat(kBeaconClosedMatPath);

		// Pose CDO lowered flat (Alpha = 1.0) so placement hologram shows exact 8m x 16m span!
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

	UE_LOG(LogSatisfactoryDrawbridge, Log, TEXT("%s: Configured CDO visuals (Frame=%s, Leaf=%s)."),
		*TargetCDO->GetClass()->GetName(),
		IsValid(FrameMesh) ? *FrameMesh->GetName() : TEXT("None"),
		IsValid(LeafMesh) ? *LeafMesh->GetName() : TEXT("None"));
}

void ASDBBuildableDrawbridgeBase::ConfigureCDOVisuals()
{
	ConfigureCDOVisualsFor(GetMutableDefault<ASDBBuildableSteelDrawbridge>());
	ConfigureCDOVisualsFor(GetMutableDefault<ASDBBuildableAsphaltDrawbridge>());
}

void ASDBBuildableDrawbridgeBase::ApplyCachedVisualMeshes()
{
	constexpr bool bIsEditorBuild = (WITH_EDITOR != 0);
	if (bIsEditorBuild || GIsEditor || IsRunningCommandlet() || !IsInGameThread())
	{
		return;
	}

	if (UStaticMesh* FrameMesh = LoadAndKeepBridgeMesh(mFrameMeshAssetPath))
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

	if (UStaticMesh* LeafMesh = LoadAndKeepBridgeMesh(mLeafMeshAssetPath))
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
		if (UStaticMesh* HoistMesh = LoadAndKeepBridgeMesh(kHoistDrumMeshPath))
		{
			if (IsValid(mHoistDrumMesh) && mHoistDrumMesh->GetStaticMesh() != HoistMesh)
			{
				mHoistDrumMesh->SetStaticMesh(HoistMesh);
				mHoistDrumMesh->EmptyOverrideMaterials();
			}
		}
		if (UStaticMesh* CableMesh = LoadAndKeepBridgeMesh(kCableMeshPath))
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
		if (IsValid(mHoistDrumMesh)) { mHoistDrumMesh->SetVisibility(false, false); }
		if (IsValid(mCableMeshLeft)) { mCableMeshLeft->SetVisibility(false, false); }
		if (IsValid(mCableMeshRight)) { mCableMeshRight->SetVisibility(false, false); }
		if (IsValid(mBeaconLightLeft)) { mBeaconLightLeft->SetVisibility(false, false); mBeaconLightLeft->SetIntensity(0.0f); }
		if (IsValid(mBeaconLightRight)) { mBeaconLightRight->SetVisibility(false, false); mBeaconLightRight->SetIntensity(0.0f); }
	}
}

void ASDBBuildableDrawbridgeBase::PushCustomizationToMeshes(const FFactoryCustomizationData& CustomizationData)
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}
	const FFactoryCustomizationData& EffectiveData =
		CustomizationData.IsInitialized() ? CustomizationData : GetCustomizationData_Native();

	ApplyMeshPrimitiveData(EffectiveData);
	ApplyCustomPrimitiveDataToMesh(mFrameMesh, EffectiveData, mColorSlot);
	ApplyCustomPrimitiveDataToMesh(mLeafMesh, EffectiveData, mColorSlot);
#else
	(void)CustomizationData;
#endif
}

void ASDBBuildableDrawbridgeBase::ApplyCustomizationData_Native(const FFactoryCustomizationData& customizationData)
{
	Super::ApplyCustomizationData_Native(customizationData);
	PushCustomizationToMeshes(customizationData);
}

void ASDBBuildableDrawbridgeBase::ApplyCollisionPolicy()
{
	const auto Policy = SDBDrawbridgeCore::ComputeCollisionPolicy(DecodeMode(mDrawbridgeModeRaw));

	// 1. Fixed Gantry Frame: ECC_WorldDynamic so Satisfactory 1.2's WheeledVehicle path obstacle
	//    sweeps (which block only ECC_WorldStatic) never reject paths passing through the 8m portal,
	//    while still blocking Pioneers, live vehicles, weapons, BuildGun, and [E] interaction.
	if (IsValid(mFrameMesh))
	{
		mFrameMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		mFrameMesh->SetCollisionObjectType(ECC_WorldDynamic);
		mFrameMesh->SetCollisionResponseToAllChannels(ECR_Block);
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Ignore);  // Resource
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel4, ECR_Ignore);  // Clearance
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Ignore);  // VehicleWheelQuery
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel10, ECR_Ignore); // ClearanceDetector
		mFrameMesh->SetCollisionResponseToChannel(ECC_GameTraceChannel15, ECR_Ignore); // VehiclePath
	}

	// 2. Permanent Invisible Roadway Floor (confined strictly to the Z=[-50..+50] cm deck slab):
	//    - VehicleWheelQuery (Channel 7) intentionally stays ECR_Block EVEN WHEN RAISED so
	//      Satisfactory 1.2 Vehicle Path projection, spline validation, save reloads, and autopilot
	//      never suffer NoFloor failures while the drawbridge is idling upright.
	//    - BuildGun (Channel 5) & WorldGrid (Channel 9) stay ECR_Block on this deck plane so adjacent
	//      foundations and Vehicle Path Nodes snap flush to Z=+50cm even when raised; mFrameMesh also
	//      blocks BuildGun so targeting piers/gantry selects the bridge cleanly.
	//    - ECC_Pawn is ALWAYS ECR_Ignore so Pioneers cannot walk on invisible air when raised.
	//    - ECC_Vehicle blocks in Auto/AlwaysOpen (prevents high-speed/proxied vehicles from dropping)
	//      and releases in AlwaysClosed (where the raised leaf blocks manually driven vehicles instead).
	if (IsValid(mVehiclePathFloorBox))
	{
		mVehiclePathFloorBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		mVehiclePathFloorBox->SetCollisionObjectType(ECC_WorldStatic);
		mVehiclePathFloorBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		mVehiclePathFloorBox->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		mVehiclePathFloorBox->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Block); // VehicleWheelQuery
		mVehiclePathFloorBox->SetCollisionResponseToChannel(ECC_GameTraceChannel5, ECR_Block); // BuildGun
		mVehiclePathFloorBox->SetCollisionResponseToChannel(ECC_GameTraceChannel9, ECR_Block); // WorldGrid
		mVehiclePathFloorBox->SetCollisionResponseToChannel(
			ECC_Vehicle, Policy.bInvisibleFloorBlocksVehicle ? ECR_Block : ECR_Ignore);
		mVehiclePathFloorBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}

	// 3. Moving Leaf Deck/Barrier Collider:
	//    - Ignores VehicleWheelQuery (Channel 7) so a raised leaf never triggers StaticObstacle on paths.
	//    - Ignores BuildGun (Channel 5) so the raised leaf never hijacks BuildGun aiming or snapping.
	if (IsValid(mLeafDeckCollisionBox))
	{
		mLeafDeckCollisionBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		mLeafDeckCollisionBox->SetCollisionObjectType(ECC_WorldDynamic);
		mLeafDeckCollisionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Pawn, Policy.bLeafBlocksPawn ? ECR_Block : ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);  // Projectile
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel6, ECR_Block);  // WeaponInstantHit
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel13, ECR_Block); // Interact
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(
			ECC_Vehicle, Policy.bLeafBlocksVehicle ? ECR_Block : ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel7, ECR_Ignore);
		mLeafDeckCollisionBox->SetCollisionResponseToChannel(ECC_GameTraceChannel5, ECR_Ignore);
	}

	// 4. Pawn/Vehicle Overlap Trigger: strictly overlap-only on Pawn + Vehicle so it NEVER
	//    blocks BuildGun, Visibility, WorldStatic, or WeaponInstantHit traces!
	if (IsValid(mPawnDetector))
	{
		mPawnDetector->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		mPawnDetector->SetCollisionObjectType(ECC_WorldDynamic);
		mPawnDetector->SetCollisionResponseToAllChannels(ECR_Ignore);
		mPawnDetector->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		mPawnDetector->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
		mPawnDetector->SetGenerateOverlapEvents(true);
	}
}

ASDBBuildableDrawbridgeBase* ASDBBuildableDrawbridgeBase::FindFacingPartnerDrawbridge() const
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}
	const FVector MyLoc = GetActorLocation();
	const FVector MyFwd = GetActorForwardVector().GetSafeNormal2D();
	for (TActorIterator<ASDBBuildableDrawbridgeBase> It(World); It; ++It)
	{
		ASDBBuildableDrawbridgeBase* Other = *It;
		if (!IsValid(Other) || Other == this || Other->IsActorBeingDestroyed())
		{
			continue;
		}
		const FVector OtherLoc = Other->GetActorLocation();
		const FVector OtherFwd = Other->GetActorForwardVector().GetSafeNormal2D();
		if (SDBDrawbridgeCore::AreDrawbridgesFacingNoseToNose(
			MyLoc.X, MyLoc.Y, MyLoc.Z, MyFwd.X, MyFwd.Y,
			OtherLoc.X, OtherLoc.Y, OtherLoc.Z, OtherFwd.X, OtherFwd.Y))
		{
			return Other;
		}
	}
	return nullptr;
}

void ASDBBuildableDrawbridgeBase::RefreshPartnerLink()
{
	if (!HasAuthority() || IsRunningCommandlet())
	{
		return;
	}
	ASDBBuildableDrawbridgeBase* CurrentPartner = mPartnerDrawbridge.Get();
	if (CurrentPartner && (!IsValid(CurrentPartner) || CurrentPartner->IsActorBeingDestroyed()))
	{
		mPartnerDrawbridge.Reset();
		CurrentPartner = nullptr;
	}
	if (!IsValid(CurrentPartner))
	{
		if (ASDBBuildableDrawbridgeBase* Found = FindFacingPartnerDrawbridge())
		{
			LinkFacingPartner(Found);
			Found->LinkFacingPartner(this);
			UE_LOG(LogSatisfactoryDrawbridge, Log,
				TEXT("%s: Paired nose-to-nose with '%s' (32m synchronized bascule crossing)."),
				*GetName(), *Found->GetName());
		}
	}
}

bool ASDBBuildableDrawbridgeBase::IsLocalPresenceDetected() const
{
	const bool bVehicleNow =
		mVehicleOverlappingFlag || (IsValid(mVehicleDetector) && mVehicleDetector->IsOverlappingAnyVehicles());
	if (bVehicleNow)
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

void ASDBBuildableDrawbridgeBase::LinkFacingPartner(ASDBBuildableDrawbridgeBase* Partner)
{
	if (!IsValid(Partner) || Partner == this || Partner->IsActorBeingDestroyed())
	{
		return;
	}
	mPartnerDrawbridge = Partner;
}

void ASDBBuildableDrawbridgeBase::UnlinkFacingPartner(ASDBBuildableDrawbridgeBase* Partner, bool bTransferBackNodeOwnership)
{
	if (mPartnerDrawbridge.Get() == Partner)
	{
		mPartnerDrawbridge.Reset();
	}
	if (bTransferBackNodeOwnership && IsValid(mBackPathNode))
	{
		mOwnsBackPathNode = true;
	}
}

void ASDBBuildableDrawbridgeBase::ApplySyncedModeFromPartner(uint8 NewModeRaw)
{
	if (!HasAuthority() || mDrawbridgeModeRaw == NewModeRaw)
	{
		return;
	}
	FlushNetDormancy();
	mDrawbridgeModeRaw = NewModeRaw;
	const auto NextMode = DecodeMode(mDrawbridgeModeRaw);

	ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get();
	const bool bAnyPresent = IsLocalPresenceDetected()
		|| (IsValid(Partner) && !Partner->IsActorBeingDestroyed() && Partner->IsLocalPresenceDetected());
	mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(NextMode, bAnyPresent, 0.0f, mAutoState);

	const bool bTargetChanged = (mTargetOpen != mAutoState.bDesiredOpen);
	mTargetOpen = mAutoState.bDesiredOpen;
	OnRep_DrawbridgeMode();
	if (bTargetChanged)
	{
		OnRep_TargetOpen();
	}
	ForceNetUpdate();
}

void ASDBBuildableDrawbridgeBase::EnsureBuiltInVehiclePath()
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
	ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get();

	TSubclassOf<AFGVehiclePathNode> NodeClass = LoadAndKeepPersistentPathNodeClass();
	if (!IsValid(NodeClass))
	{
		return;
	}

	const FTransform MyXform = GetActorTransform();
	const FVector FrontWorldLoc = MyXform.TransformPosition(FVector(kFrontPathNodeXCm, 0.0f, kPathNodeSurfaceZCm));
	const FVector BackWorldLoc = MyXform.TransformPosition(FVector(kBackPathNodeXCm, 0.0f, kPathNodeSurfaceZCm));

	auto SpawnPersistentNode = [&](const FVector& WorldLoc) -> AFGVehiclePathNode*
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.Owner = this;
		const FTransform NodeXform(MyXform.GetRotation(), WorldLoc);
		return World->SpawnActor<AFGVehiclePathNode>(NodeClass, NodeXform, SpawnParams);
	};

	bool bSpawnedAnyNode = false;
	if (!IsValid(mFrontPathNode))
	{
		mFrontPathNode = SpawnPersistentNode(FrontWorldLoc);
		bSpawnedAnyNode = IsValid(mFrontPathNode);
	}
	if (!IsValid(mBackPathNode))
	{
		if (IsValid(Partner) && IsValid(Partner->GetBackPathNode()))
		{
			mBackPathNode = Partner->GetBackPathNode();
			mOwnsBackPathNode = false;
			mReversedPathDirection = SDBDrawbridgeCore::ResolvePairedPathReversed(
				Partner->IsPathDirectionReversed(), mReversedPathDirection);
		}
		else
		{
			mBackPathNode = SpawnPersistentNode(BackWorldLoc);
			mOwnsBackPathNode = true;
			bSpawnedAnyNode = bSpawnedAnyNode || IsValid(mBackPathNode);
		}
	}

	if (!IsValid(mFrontPathNode) || !IsValid(mBackPathNode))
	{
		return;
	}

	if (!IsValid(mBuiltInPathSegment))
	{
		CreateOrAdoptBuiltInSegment(false);
	}

	if (bSpawnedAnyNode || IsValid(mBuiltInPathSegment))
	{
		ForceNetUpdate();
	}
}

void ASDBBuildableDrawbridgeBase::CreateOrAdoptBuiltInSegment(bool bRefreshVisualization)
{
	if (!HasAuthority() || !IsValid(mFrontPathNode) || !IsValid(mBackPathNode))
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	AFGVehiclePathNode* DesiredStart = mReversedPathDirection ? mBackPathNode.Get() : mFrontPathNode.Get();
	AFGVehiclePathNode* DesiredEnd = mReversedPathDirection ? mFrontPathNode.Get() : mBackPathNode.Get();

	if (AFGVehiclePathSegment* ExistingDesired = DesiredStart->FindConnectionArrivingToNode(DesiredEnd))
	{
		mBuiltInPathSegment = ExistingDesired;
	}
	else if (!bRefreshVisualization)
	{
		// On initial load / adoption, respect an opposite manually-redrawn segment if one already exists
		if (AFGVehiclePathSegment* ExistingOpposite = DesiredEnd->FindConnectionArrivingToNode(DesiredStart))
		{
			mBuiltInPathSegment = ExistingOpposite;
			mReversedPathDirection = !mReversedPathDirection;
		}
	}

	if (!IsValid(mBuiltInPathSegment))
	{
		if (TSubclassOf<AFGVehiclePathSegment> SegClass = LoadAndKeepUniversalPathSegmentClass())
		{
			const FVector StartLoc = DesiredStart->GetActorLocation();
			const FVector EndLoc = DesiredEnd->GetActorLocation();
			const FVector WorldDelta = EndLoc - StartLoc;

			const FTransform SegTransform(FQuat::Identity, StartLoc);
			if (AFGVehiclePathSegment* NewSeg = World->SpawnActorDeferred<AFGVehiclePathSegment>(
				SegClass, SegTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
			{
				TArray<FSplinePointData> Points;
				Points.Reserve(2);
				Points.Emplace(FVector::ZeroVector, WorldDelta, WorldDelta);
				Points.Emplace(WorldDelta, WorldDelta, WorldDelta);

				NewSeg->SetNodeConnections(DesiredStart, DesiredEnd);
				NewSeg->SetSplinePointsAndValidatePath(Points);
				NewSeg->FinishSpawning(SegTransform);
				mBuiltInPathSegment = NewSeg;

				UE_LOG(LogSatisfactoryDrawbridge, Log,
					TEXT("%s: Created built-in Universal Vehicle Path segment (Reversed=%d, SharedCenter=%d)."),
					*GetName(), mReversedPathDirection ? 1 : 0, mOwnsBackPathNode ? 0 : 1);
			}
		}
	}

	if (bRefreshVisualization)
	{
		if (AFGVehicleSubsystem* VehicleSys = AFGVehicleSubsystem::Get(this))
		{
			VehicleSys->RequestFullVisualizationUpdate();
		}
	}
}

void ASDBBuildableDrawbridgeBase::SetDrawbridgeModeAuthoritative(uint8 NewModeRaw, bool bSyncPartner)
{
	if (!HasAuthority())
	{
		return;
	}
	const uint8 ClampedRaw = static_cast<uint8>(DecodeMode(NewModeRaw));
	if (mDrawbridgeModeRaw != ClampedRaw)
	{
		FlushNetDormancy();
		mDrawbridgeModeRaw = ClampedRaw;
		const auto NextMode = DecodeMode(mDrawbridgeModeRaw);

		ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get();
		const bool bPartnerPresent = IsValid(Partner) && !Partner->IsActorBeingDestroyed() && Partner->IsLocalPresenceDetected();
		const bool bAnyPresent = IsLocalPresenceDetected() || bPartnerPresent;
		mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(NextMode, bAnyPresent, 0.0f, mAutoState);

		const bool bTargetChanged = (mTargetOpen != mAutoState.bDesiredOpen);
		mTargetOpen = mAutoState.bDesiredOpen;

		OnRep_DrawbridgeMode();
		if (bTargetChanged)
		{
			OnRep_TargetOpen();
		}
		ForceNetUpdate();
	}

	if (bSyncPartner)
	{
		RefreshPartnerLink();
		if (ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get())
		{
			if (IsValid(Partner) && !Partner->IsActorBeingDestroyed())
			{
				Partner->SetDrawbridgeModeAuthoritative(ClampedRaw, false);
			}
		}
	}
}

void ASDBBuildableDrawbridgeBase::ReverseRoadDirectionAuthoritative(bool bSyncPartner)
{
	if (!HasAuthority())
	{
		return;
	}
	RefreshPartnerLink();
	if (!IsValid(mFrontPathNode) || !IsValid(mBackPathNode))
	{
		EnsureBuiltInVehiclePath();
	}
	if (!IsValid(mFrontPathNode) || !IsValid(mBackPathNode))
	{
		return;
	}

	TArray<TWeakObjectPtr<AFGWheeledVehicle>> AffectedVehicles;
	if (IsValid(mBuiltInPathSegment) && !mBuiltInPathSegment->IsActorBeingDestroyed())
	{
		for (AFGWheeledVehicle* Veh : mBuiltInPathSegment->GetVehicles())
		{
			if (IsValid(Veh))
			{
				AffectedVehicles.AddUnique(Veh);
			}
		}
		mBuiltInPathSegment->Destroy();
	}
	mBuiltInPathSegment = nullptr;

	FlushNetDormancy();
	mReversedPathDirection = !mReversedPathDirection;
	CreateOrAdoptBuiltInSegment(true);

	for (const TWeakObjectPtr<AFGWheeledVehicle>& WeakVeh : AffectedVehicles)
	{
		if (AFGWheeledVehicle* Veh = WeakVeh.Get())
		{
			if (AFGVehiclePathSegment* NewSeg = Veh->CalculateCurrentVehiclePathSegmentFromVehicleLocation())
			{
				Veh->SetCurrentVehiclePathSegment(NewSeg, false);
			}
		}
	}

	OnRep_ReversedPathDirection();
	ForceNetUpdate();

	UE_LOG(LogSatisfactoryDrawbridge, Log,
		TEXT("%s: Reversed built-in Vehicle Path direction (Reversed=%d, SyncPartner=%d)."),
		*GetName(), mReversedPathDirection ? 1 : 0, bSyncPartner ? 1 : 0);

	if (bSyncPartner)
	{
		if (ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get())
		{
			if (IsValid(Partner) && !Partner->IsActorBeingDestroyed())
			{
				Partner->ReverseRoadDirectionAuthoritative(false);
			}
		}
	}
}

void ASDBBuildableDrawbridgeBase::CleanupBuiltInVehiclePathOnDismantle()
{
	if (!HasAuthority() || mCleanedUpPathOnDismantle)
	{
		return;
	}
	mCleanedUpPathOnDismantle = true;

	if (IsValid(mBuiltInPathSegment) && !mBuiltInPathSegment->IsActorBeingDestroyed())
	{
		mBuiltInPathSegment->Destroy();
	}
	mBuiltInPathSegment = nullptr;

	DetachAndMigrateExternalNodeConnections(mFrontPathNode, this);
	if (IsValid(mFrontPathNode) && !mFrontPathNode->IsActorBeingDestroyed())
	{
		mFrontPathNode->Destroy();
	}
	mFrontPathNode = nullptr;

	ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get();
	const bool bPartnerSharesBackNode =
		IsValid(Partner) && !Partner->IsActorBeingDestroyed() && (Partner->GetBackPathNode() == mBackPathNode);
	if (IsValid(Partner))
	{
		Partner->UnlinkFacingPartner(this, bPartnerSharesBackNode && mOwnsBackPathNode);
	}
	mPartnerDrawbridge.Reset();

	if (!bPartnerSharesBackNode && mOwnsBackPathNode)
	{
		DetachAndMigrateExternalNodeConnections(mBackPathNode, this);
		if (IsValid(mBackPathNode) && !mBackPathNode->IsActorBeingDestroyed())
		{
			mBackPathNode->Destroy();
		}
	}
	mBackPathNode = nullptr;
}

void ASDBBuildableDrawbridgeBase::GetChildDismantleActors_Implementation(TArray<AActor*>& out_ChildDismantleActors) const
{
	Super::GetChildDismantleActors_Implementation(out_ChildDismantleActors);
	if (IsValid(mBuiltInPathSegment))
	{
		out_ChildDismantleActors.AddUnique(mBuiltInPathSegment);
	}
}

void ASDBBuildableDrawbridgeBase::Dismantle_Implementation()
{
	CleanupBuiltInVehiclePathOnDismantle();
	Super::Dismantle_Implementation();
}

void ASDBBuildableDrawbridgeBase::ApplyModeVisualFeedback()
{
#if !UE_SERVER
	if (IsRunningDedicatedServer() || IsRunningCommandlet())
	{
		return;
	}

	const auto Mode = DecodeMode(mDrawbridgeModeRaw);
	const TCHAR* MatPath = kBeaconAutoMatPath;
	FLinearColor LightColor(1.0f, 0.60f, 0.12f); // FICSIT Amber = Auto
	if (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen)
	{
		MatPath = kBeaconOpenMatPath;
		LightColor = FLinearColor(0.14f, 0.96f, 0.38f); // FICSIT Green = Always Open
	}
	else if (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysClosed)
	{
		MatPath = kBeaconClosedMatPath;
		LightColor = FLinearColor(1.0f, 0.16f, 0.12f); // Signal Red = Always Closed
	}

	if (mBeaconMaterialSlotIndex != INDEX_NONE && IsValid(mFrameMesh))
	{
		if (UMaterialInterface* BeaconMat = LoadAndKeepBridgeMat(MatPath))
		{
			mFrameMesh->SetMaterial(mBeaconMaterialSlotIndex, BeaconMat);
		}
	}
	if (IsValid(mBeaconLightLeft))
	{
		mBeaconLightLeft->SetLightColor(LightColor, true);
	}
	if (IsValid(mBeaconLightRight))
	{
		mBeaconLightRight->SetLightColor(LightColor, true);
	}
#endif
}

void ASDBBuildableDrawbridgeBase::ApplyKinematics(float SmoothedAlpha, bool bUpdateClientCosmetics)
{
	const float LeafPitchDeg = SDBDrawbridgeCore::ComputeLeafPitchDeg(SmoothedAlpha);
	if (IsValid(mLeafPivot))
	{
		mLeafPivot->SetRelativeRotation(FRotator(LeafPitchDeg, 0.0f, 0.0f));
	}

	if (!bUpdateClientCosmetics || IsRunningDedicatedServer())
	{
		return;
	}

	const float HoistAngleDeg = SDBDrawbridgeCore::ComputeWinchAngleDeg(SmoothedAlpha);
	if (IsValid(mHoistDrumMesh))
	{
		mHoistDrumMesh->SetRelativeRotation(FRotator(HoistAngleDeg, 0.0f, 0.0f));
	}

	const auto CablePose = SDBDrawbridgeCore::ComputeCablePoseXZ(
		kPivotXCm,
		kPivotZCm,
		kLeafCableAnchorXCm,
		kLeafCableAnchorZCm,
		kHoistXCm,
		kHoistZCm,
		LeafPitchDeg,
		kCableBaseLengthCm);

	const FRotator CableRot(CablePose.PitchDeg, 0.0f, 0.0f);
	const FVector CableScale(CablePose.ScaleX, 1.0f, 1.0f);
	if (IsValid(mCableMeshLeft))
	{
		mCableMeshLeft->SetRelativeLocationAndRotation(FVector(kHoistXCm, -kCableYCm, kHoistZCm), CableRot);
		mCableMeshLeft->SetRelativeScale3D(CableScale);
	}
	if (IsValid(mCableMeshRight))
	{
		mCableMeshRight->SetRelativeLocationAndRotation(FVector(kHoistXCm, kCableYCm, kHoistZCm), CableRot);
		mCableMeshRight->SetRelativeScale3D(CableScale);
	}
}

void ASDBBuildableDrawbridgeBase::PostInitProperties()
{
	Super::PostInitProperties();
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		ApplyCachedVisualMeshes();
		ApplyCollisionPolicy();
	}
}

void ASDBBuildableDrawbridgeBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
}

void ASDBBuildableDrawbridgeBase::BeginPlay()
{
	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();

	Super::BeginPlay();

	// Re-apply after Super::BeginPlay and push Customizer swatch data onto both mFrameMesh & mLeafMesh
	ApplyCachedVisualMeshes();
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
	PushCustomizationToMeshes(GetCustomizationData_Native());

	if (HasAuthority())
	{
		if (IsValid(mVehicleDetector))
		{
			mVehicleDetector->OnOverlappingAnyVehiclesChanged.AddUObject(
				this, &ASDBBuildableDrawbridgeBase::HandleVehicleOverlapChanged);
			mVehicleOverlappingFlag = mVehicleDetector->IsOverlappingAnyVehicles();
		}
		if (IsValid(mPawnDetector))
		{
			mPawnDetector->OnComponentBeginOverlap.AddDynamic(
				this, &ASDBBuildableDrawbridgeBase::HandlePawnOverlapBegin);
			mPawnDetector->OnComponentEndOverlap.AddDynamic(
				this, &ASDBBuildableDrawbridgeBase::HandlePawnOverlapEnd);

			TArray<AActor*> InitialActors;
			mPawnDetector->GetOverlappingActors(InitialActors, APawn::StaticClass());
			for (AActor* Overlapping : InitialActors)
			{
				if (APawn* Pawn = Cast<APawn>(Overlapping))
				{
					mOverlappingPawns.Add(Pawn);
				}
			}
		}

		const bool bAnyPresent = mVehicleOverlappingFlag || (mOverlappingPawns.Num() > 0);
		mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
			DecodeMode(mDrawbridgeModeRaw), bAnyPresent, 0.0f, mAutoState);
		mTargetOpen = mAutoState.bDesiredOpen;

		EnsureBuiltInVehiclePath();
	}

	if (!mInitializedPose)
	{
		const auto Mode = DecodeMode(mDrawbridgeModeRaw);
		mOpenProgress = (Mode == SDBDrawbridgeCore::EDrawbridgeMode::AlwaysOpen || mTargetOpen) ? 1.0f : 0.0f;
		mInitializedPose = true;
	}
	ApplyKinematics(SDBDrawbridgeCore::SmoothStep01(mOpenProgress), !IsRunningDedicatedServer());
}

void ASDBBuildableDrawbridgeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		CleanupBuiltInVehiclePathOnDismantle();
	}
	else if (ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get())
	{
		Partner->UnlinkFacingPartner(this, false);
		mPartnerDrawbridge.Reset();
	}
	if (IsValid(mVehicleDetector))
	{
		mVehicleDetector->OnOverlappingAnyVehiclesChanged.RemoveAll(this);
	}
	mOverlappingPawns.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASDBBuildableDrawbridgeBase::PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion)
{
	Super::PostLoadGame_Implementation(saveVersion, gameVersion);
	const auto Mode = DecodeMode(mDrawbridgeModeRaw);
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
		// Re-link any 32m nose-to-nose partner cleanly across save/load regardless of actor load order
		RefreshPartnerLink();
		EnsureBuiltInVehiclePath();
	}
}

void ASDBBuildableDrawbridgeBase::HandleVehicleOverlapChanged(bool bIsOverlapping)
{
	mVehicleOverlappingFlag = bIsOverlapping;
}

void ASDBBuildableDrawbridgeBase::HandlePawnOverlapBegin(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	(void)OverlappedComp;
	(void)OtherComp;
	(void)OtherBodyIndex;
	(void)bFromSweep;
	(void)SweepResult;
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		mOverlappingPawns.Add(Pawn);
	}
}

void ASDBBuildableDrawbridgeBase::HandlePawnOverlapEnd(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	(void)OverlappedComp;
	(void)OtherComp;
	(void)OtherBodyIndex;
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		mOverlappingPawns.Remove(Pawn);
	}
}

void ASDBBuildableDrawbridgeBase::Tick(float DeltaSeconds)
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
		ASDBBuildableDrawbridgeBase* Partner = mPartnerDrawbridge.Get();
		if (mPartnerDrawbridge.IsStale() || (Partner && Partner->IsActorBeingDestroyed()))
		{
			mPartnerDrawbridge.Reset();
			Partner = nullptr;
		}

		const bool bPartnerPresent = IsValid(Partner) && Partner->IsLocalPresenceDetected();
		const bool bAnyPresent = IsLocalPresenceDetected() || bPartnerPresent;

		mAutoState = SDBDrawbridgeCore::EvaluateDrawbridgeTarget(
			DecodeMode(mDrawbridgeModeRaw), bAnyPresent, DeltaSeconds, mAutoState);

		if (mTargetOpen != mAutoState.bDesiredOpen)
		{
			FlushNetDormancy();
			mTargetOpen = mAutoState.bDesiredOpen;
			OnRep_TargetOpen();
			ForceNetUpdate();
		}
	}

	const float PrevProgress = mOpenProgress;
	mOpenProgress = SDBDrawbridgeCore::StepOpenProgress(mOpenProgress, mTargetOpen, DeltaSeconds);

	if (!FMath::IsNearlyEqual(PrevProgress, mOpenProgress, KINDA_SMALL_NUMBER))
	{
		ApplyKinematics(SDBDrawbridgeCore::SmoothStep01(mOpenProgress), !IsRunningDedicatedServer());

#if !UE_SERVER
		if (!IsRunningDedicatedServer())
		{
			if (PrevProgress < 0.99f && mOpenProgress >= 0.99f)
			{
				const FVector FarSillWorld = GetActorTransform().TransformPosition(FVector(760.0f, 0.0f, 50.0f));
				FSDBAudioHelper::PlayOneShotAtLocation(GetWorld(), kSfxDeckLockPath, FarSillWorld, false, 0.80f, 0.96f);
			}
		}
#endif
	}
}

void ASDBBuildableDrawbridgeBase::OnUse_Implementation(AFGCharacterPlayer* byCharacter, const FUseState& state)
{
	// Opens the compact FICSIT Drawbridge Control Panel (USDBDrawbridgeInteractWidget)
	// so players can set Mode or Reverse Road Direction anytime (standing, crouched, or flying).
	Super::OnUse_Implementation(byCharacter, state);
}

void ASDBBuildableDrawbridgeBase::OnRep_ReversedPathDirection()
{
#if !UE_SERVER
	if (!IsRunningDedicatedServer() && mInitializedPose && GetWorld())
	{
		if (AFGVehicleSubsystem* VehicleSys = AFGVehicleSubsystem::Get(this))
		{
			VehicleSys->RequestFullVisualizationUpdate();
		}
		const FVector GantryWorld = GetActorTransform().TransformPosition(FVector(kHoistXCm, 0.0f, 220.0f));
		FSDBAudioHelper::PlayOneShotAtLocation(GetWorld(), kSfxModeSwitchPath, GantryWorld, false, 0.75f, 0.92f);
	}
#endif
}

void ASDBBuildableDrawbridgeBase::OnRep_DrawbridgeMode()
{
	ApplyCollisionPolicy();
	ApplyModeVisualFeedback();
#if !UE_SERVER
	if (!IsRunningDedicatedServer() && mInitializedPose && GetWorld())
	{
		const FVector GantryWorld = GetActorTransform().TransformPosition(FVector(kHoistXCm, 0.0f, 220.0f));
		FSDBAudioHelper::PlayOneShotAtLocation(GetWorld(), kSfxModeSwitchPath, GantryWorld, false, 0.75f, 0.95f);
	}
#endif
}

void ASDBBuildableDrawbridgeBase::OnRep_TargetOpen()
{
#if !UE_SERVER
	if (!IsRunningDedicatedServer() && mInitializedPose && GetWorld())
	{
		const double Now = FPlatformTime::Seconds();
		if ((Now - mLastHoistSfxSec) > 0.35)
		{
			mLastHoistSfxSec = Now;
			const FVector HoistWorld = GetActorTransform().TransformPosition(FVector(kHoistXCm, 0.0f, 520.0f));
			const float Pitch = mTargetOpen ? 0.92f : 0.98f;
			FSDBAudioHelper::PlayOneShotAtLocation(GetWorld(), kSfxHoistMovePath, HoistWorld, false, 0.72f, Pitch);
		}
	}
#endif
}

FText ASDBBuildableDrawbridgeBase::GetLookAtDecription_Implementation(
	AFGCharacterPlayer* byCharacter,
	const FUseState& state) const
{
	(void)state;
	AFGPlayerController* PC = Cast<AFGPlayerController>(byCharacter ? byCharacter->GetController() : nullptr);
	const FText KeyText = PC ? PC->GetKeyNameForUseAction() : FText::FromString(TEXT("E"));

	const auto CurMode = DecodeMode(mDrawbridgeModeRaw);
	const TCHAR* PairSuffix = mPartnerDrawbridge.IsValid() ? TEXT(" [32m Paired]") : TEXT("");
	const TCHAR* RoadDirLabel = mReversedPathDirection ? TEXT("Reversed") : TEXT("Outward");

	// Single-line formatting required by Satisfactory's 3-column Look-At HorizontalBox
	const FString Desc = FString::Printf(
		TEXT("Press [%s] to Configure (%s%s — Mode: %s | Road: %s)"),
		*KeyText.ToString(),
		mDrawbridgeLabel,
		PairSuffix,
		UTF8_TO_TCHAR(SDBDrawbridgeCore::ModeDisplayName(CurMode)),
		RoadDirLabel);
	return FText::FromString(Desc);
}

// ===========================================================================
// Concrete Vehicle Drawbridge Variants
// ===========================================================================

ASDBBuildableSteelDrawbridge::ASDBBuildableSteelDrawbridge()
{
	mFrameMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Steel_Frame.SM_SDB_Drawbridge_Steel_Frame");
	mLeafMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Steel_Leaf.SM_SDB_Drawbridge_Steel_Leaf");
	mDrawbridgeLabel = TEXT("FICSIT Steel Drawbridge");

	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Build_SteelDrawbridge_Name", "FICSIT Steel Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Build_SteelDrawbridge_Desc",
		"An 8m x 16m passive FICSIT industrial steel drawbridge with a grip-metal deck, overhead motorized wire-rope hoist, and reversible built-in Universal Vehicle Path (press [R] while placing to reverse direction). Snaps nose-to-nose for a synchronized 32m twin-leaf crossing; press [E] anytime to configure Mode or Reverse Road Direction.");
}

ASDBBuildableAsphaltDrawbridge::ASDBBuildableAsphaltDrawbridge()
{
	mFrameMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Asphalt_Frame.SM_SDB_Drawbridge_Asphalt_Frame");
	mLeafMeshAssetPath = TEXT("/SatisfactoryDrawbridge/Meshes/SM_SDB_Drawbridge_Asphalt_Leaf.SM_SDB_Drawbridge_Asphalt_Leaf");
	mDrawbridgeLabel = TEXT("Asphalt Road Drawbridge");

	mDisplayName = NSLOCTEXT("SatisfactoryDrawbridge", "Build_AsphaltDrawbridge_Name", "Asphalt Road Drawbridge");
	mDescription = NSLOCTEXT(
		"SatisfactoryDrawbridge",
		"Build_AsphaltDrawbridge_Desc",
		"An 8m x 16m passive architectural concrete and weathered asphalt road drawbridge with an overhead motorized wire-rope hoist and reversible built-in Universal Vehicle Path (press [R] while placing to reverse direction). Snaps nose-to-nose for a synchronized 32m twin-leaf highway crossing; press [E] anytime to configure Mode or Reverse Road Direction.");
}
