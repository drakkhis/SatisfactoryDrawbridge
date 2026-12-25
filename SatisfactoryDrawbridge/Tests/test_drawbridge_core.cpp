#include "Buildables/SDBDrawbridgeCore.h"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace SDBDrawbridgeCore;

int main()
{
	constexpr auto NearEq = [](float a, float b, float eps = 1e-3f) constexpr noexcept
	{
		return (a >= b ? (a - b) : (b - a)) <= eps;
	};

	// Mode cycling: Auto -> AlwaysOpen -> AlwaysClosed -> Auto
	static_assert(CycleDrawbridgeMode(EDrawbridgeMode::Auto) == EDrawbridgeMode::AlwaysOpen);
	static_assert(CycleDrawbridgeMode(EDrawbridgeMode::AlwaysOpen) == EDrawbridgeMode::AlwaysClosed);
	static_assert(CycleDrawbridgeMode(EDrawbridgeMode::AlwaysClosed) == EDrawbridgeMode::Auto);

	// AlwaysOpen / AlwaysClosed ignore vehicle/pawn presence
	{
		const FDrawbridgeAutoState Init{false, 0.0f};
		const auto OpenRes = EvaluateDrawbridgeTarget(EDrawbridgeMode::AlwaysOpen, false, 0.1f, Init);
		assert(OpenRes.bDesiredOpen && NearEq(OpenRes.CloseDelayRemainingSec, 0.0f));

		const auto ClosedRes = EvaluateDrawbridgeTarget(EDrawbridgeMode::AlwaysClosed, true, 0.1f, OpenRes);
		assert(!ClosedRes.bDesiredOpen && NearEq(ClosedRes.CloseDelayRemainingSec, 0.0f));
	}

	// Auto mode with 1.5s grace delay hysteresis
	{
		FDrawbridgeAutoState State{false, 0.0f};
		State = EvaluateDrawbridgeTarget(EDrawbridgeMode::Auto, true, 0.05f, State, 1.5f);
		assert(State.bDesiredOpen && NearEq(State.CloseDelayRemainingSec, 1.5f));

		State = EvaluateDrawbridgeTarget(EDrawbridgeMode::Auto, false, 1.0f, State, 1.5f);
		assert(State.bDesiredOpen && NearEq(State.CloseDelayRemainingSec, 0.5f));

		State = EvaluateDrawbridgeTarget(EDrawbridgeMode::Auto, true, 0.1f, State, 1.5f);
		assert(State.bDesiredOpen && NearEq(State.CloseDelayRemainingSec, 1.5f));

		State = EvaluateDrawbridgeTarget(EDrawbridgeMode::Auto, false, 1.6f, State, 1.5f);
		assert(!State.bDesiredOpen && NearEq(State.CloseDelayRemainingSec, 0.0f));
	}

	// Linear progress & smoothstep pitch bounds
	{
		float Progress = 0.0f;
		Progress = StepOpenProgress(Progress, true, kLowerDurationSec * 0.5f);
		assert(NearEq(Progress, 0.5f));
		assert(NearEq(SmoothStep01(Progress), 0.5f));
		assert(NearEq(ComputeLeafPitchDeg(SmoothStep01(Progress)), kClosedLeafPitchDeg * 0.5f));

		Progress = StepOpenProgress(Progress, true, kLowerDurationSec);
		assert(NearEq(Progress, 1.0f));
		assert(NearEq(ComputeLeafPitchDeg(SmoothStep01(Progress)), 0.0f));
		assert(NearEq(ComputeWinchAngleDeg(SmoothStep01(Progress)), 0.0f));

		Progress = StepOpenProgress(Progress, false, kRaiseDurationSec * 2.0f);
		assert(NearEq(Progress, 0.0f));
		assert(NearEq(ComputeLeafPitchDeg(SmoothStep01(Progress)), kClosedLeafPitchDeg));
		assert(NearEq(ComputeWinchAngleDeg(SmoothStep01(Progress)), kWinchTotalTurnsDeg));
	}

	// Wire-rope hoist cable kinematics: lowering lengthens cable, raising reels shorter & pitches up
	{
		const auto OpenCable = ComputeCablePoseXZ(-710.0f, 15.0f, 710.0f, 45.0f, -735.0f, 725.0f, 0.0f, 1000.0f);
		const auto ClosedCable = ComputeCablePoseXZ(-710.0f, 15.0f, 710.0f, 45.0f, -735.0f, 725.0f, kClosedLeafPitchDeg, 1000.0f);

		assert(NearEq(OpenCable.AnchorX, 0.0f) && NearEq(OpenCable.AnchorZ, 60.0f));
		assert(ClosedCable.AnchorZ > 680.0f);
		assert(OpenCable.Length > ClosedCable.Length);
		assert(OpenCable.PitchDeg < 0.0f);
		assert(OpenCable.ScaleX > 0.7f && ClosedCable.ScaleX > 0.1f);
	}

	// Collision policy invariants
	{
		const auto AutoPol = ComputeCollisionPolicy(EDrawbridgeMode::Auto);
		assert(AutoPol.bInvisibleFloorBlocksVehiclePaths);
		assert(!AutoPol.bInvisibleFloorBlocksPawn);
		assert(AutoPol.bInvisibleFloorBlocksVehicle);
		assert(AutoPol.bLeafBlocksPawn);
		assert(!AutoPol.bLeafBlocksVehiclePaths);
		assert(!AutoPol.bLeafBlocksVehicle);

		const auto OpenPol = ComputeCollisionPolicy(EDrawbridgeMode::AlwaysOpen);
		assert(OpenPol.bInvisibleFloorBlocksVehiclePaths);
		assert(!OpenPol.bInvisibleFloorBlocksPawn);
		assert(OpenPol.bInvisibleFloorBlocksVehicle);
		assert(!OpenPol.bLeafBlocksVehicle);

		const auto ClosedPol = ComputeCollisionPolicy(EDrawbridgeMode::AlwaysClosed);
		assert(ClosedPol.bInvisibleFloorBlocksVehiclePaths);
		assert(!ClosedPol.bInvisibleFloorBlocksPawn);
		assert(!ClosedPol.bInvisibleFloorBlocksVehicle);
		assert(ClosedPol.bLeafBlocksPawn);
		assert(!ClosedPol.bLeafBlocksVehiclePaths);
		assert(ClosedPol.bLeafBlocksVehicle);
	}

	// Nose-to-nose 32m vehicle drawbridge pairing & paired path direction resolution
	{
		assert(AreDrawbridgesFacingNoseToNose(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1600.0f, 0.0f, 0.0f, -1.0f, 0.0f));
		assert(AreDrawbridgesFacingNoseToNose(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1640.0f, 10.0f, 5.0f, -1.0f, 0.0f));
		assert(!AreDrawbridgesFacingNoseToNose(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1600.0f, 0.0f, 0.0f, 1.0f, 0.0f));
		assert(!AreDrawbridgesFacingNoseToNose(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 800.0f, 0.0f, -1.0f, 0.0f));
		assert(!AreDrawbridgesFacingNoseToNose(1600.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f));

		static_assert(ResolvePairedPathReversed(false, false) == true);
		static_assert(ResolvePairedPathReversed(false, true) == true);
		static_assert(ResolvePairedPathReversed(true, true) == false);
		static_assert(ResolvePairedPathReversed(true, false) == false);

		// Standalone hologram direction reflects [R] directly; paired preview continues partner's flow
		static_assert(ResolveHologramPreviewReversed(false, false, false) == false);
		static_assert(ResolveHologramPreviewReversed(false, false, true) == true);
		static_assert(ResolveHologramPreviewReversed(true, false, false) == true);
		static_assert(ResolveHologramPreviewReversed(true, false, true) == true);
		static_assert(ResolveHologramPreviewReversed(true, true, false) == false);
		static_assert(ResolveHologramPreviewReversed(true, true, true) == false);

		// Synchronously reversing both halves of a 32m paired crossing preserves opposite local directions
		{
			bool bHalfA = false;
			bool bHalfB = ResolvePairedPathReversed(bHalfA, false);
			assert(bHalfA != bHalfB);
			bHalfA = !bHalfA;
			bHalfB = !bHalfB;
			assert(bHalfA != bHalfB && bHalfA == true && bHalfB == false);
		}
	}

	// Dynamic speed-scaled railway lookahead & 48m twin-leaf pairing
	{
		// 48m railway nose-to-nose pairing (centers 2400cm apart, tips meet at +1200cm)
		assert(AreDrawbridgesFacingNoseToNose(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			2400.0f, 0.0f, 0.0f, -1.0f, 0.0f,
			kRailHalfSpanCm));
		assert(!AreDrawbridgesFacingNoseToNose(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			1600.0f, 0.0f, 0.0f, -1.0f, 0.0f,
			kRailHalfSpanCm));

		// Dynamic lead scaling checks:
		// Slow train (500 cm/s = 18 km/h) -> clamped to minimum 88m lead
		assert(NearEq(ComputeDynamicRailLeadCm(500.0f), 8800.0f));
		// 120 km/h (3333.33 cm/s) * (1.60 + 1.60 = 3.20s) = 10666.7 cm (106.7m lead)
		assert(NearEq(ComputeDynamicRailLeadCm(3333.333f), 10666.666f, 2.0f));
		// 180 km/h (5000 cm/s) downhill/modded * 3.20s = 16000 cm (160m lead)
		assert(NearEq(ComputeDynamicRailLeadCm(5000.0f), 16000.0f, 2.0f));
		// 250 km/h (6944 cm/s) -> capped at 180m (18000 cm)
		assert(NearEq(ComputeDynamicRailLeadCm(6944.0f), 18000.0f));

		// 120 km/h train at -115m (-11500 cm; <= 12m + 106.7m = 118.7m) triggers with 3.2s+ lead!
		assert(ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-11500.0f, 0.0f, 50.0f, 3333.3f, 0.0f));
		// 120 km/h train at -130m is outside its 118.7m trigger envelope
		assert(!ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-13000.0f, 0.0f, 50.0f, 3333.3f, 0.0f));
		// 180 km/h downhill train at -165m (<= 12m + 160m = 172m) DOES trigger in time!
		assert(ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-16500.0f, 0.0f, 50.0f, 5000.0f, 0.0f));
		// Receding train at -80m speeding AWAY (-3333 cm/s) does NOT hold bridge open
		assert(!ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-8000.0f, 0.0f, 50.0f, -3333.0f, 0.0f));
		// Train approaching from +105m moving -X (-3333 cm/s) triggers immediately
		assert(ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			10500.0f, 200.0f, 50.0f, -3333.0f, 0.0f));
		// Stopped train right near the portal (-25m, 0 cm/s) holds bridge open
		assert(ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-2500.0f, 0.0f, 50.0f, 0.0f, 0.0f));
		// Parallel track 30m away laterally (Y=3000) does NOT trigger
		assert(!ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-2000.0f, 3000.0f, 50.0f, 3333.0f, 0.0f));
		// Track passing 25m overhead (Z=2500) does NOT trigger
		assert(!ShouldTrainTriggerRailDrawbridge(
			0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
			-2000.0f, 0.0f, 2500.0f, 3333.0f, 0.0f));

		// Extra-long 15-car train (240m total length, 16m per car):
		// Front locomotive at +120m moving away (+3333 cm/s) and rear car at -120m stopped (0 cm/s)
		// do NOT trigger on their own, while middle freight cars over/near the span DO trigger!
		{
			constexpr int kNumCars = 15;
			constexpr float kCarSpacingCm = 1600.0f;
			constexpr float kFrontX = 12000.0f; // +120m past bridge center
			const float RearX = kFrontX - (kNumCars - 1) * kCarSpacingCm; // -104m behind bridge center
			assert(!ShouldTrainTriggerRailDrawbridge(
				0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
				kFrontX, 0.0f, 50.0f, 3333.0f, 0.0f));
			assert(!ShouldTrainTriggerRailDrawbridge(
				0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
				RearX, 0.0f, 50.0f, 0.0f, 0.0f));

			bool bAnyCarTriggered = false;
			int TriggeredCars = 0;
			for (int CarIdx = 0; CarIdx < kNumCars; ++CarIdx)
			{
				const float CarX = kFrontX - CarIdx * kCarSpacingCm;
				if (ShouldTrainTriggerRailDrawbridge(
					0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
					CarX, 0.0f, 50.0f, 0.0f, 0.0f))
				{
					bAnyCarTriggered = true;
					++TriggeredCars;
				}
			}
			// Middle cars within [-40m, +40m] (at -32m, -16m, 0m, +16m, +32m -> ~5 cars) hold bridge open!
			assert(bAnyCarTriggered && TriggeredCars >= 4);
		}
	}

	std::cout << "SDBDrawbridgeCore tests passed!" << std::endl;
	return 0;
}
