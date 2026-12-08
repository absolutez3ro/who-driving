#include "AI/Chase/GChaseBrain.h"
#include "AI/Chase/GChaseVehicleDriver.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	constexpr float testStep = 1.0f / 60.0f;

	// What the stand-in car can do, roughly what the enemy vehicle manages on the road.
	constexpr float testAcceleration = 1500.0f;
	constexpr float testBraking = 2500.0f;
	constexpr float testLaneChangeSpeed = 300.0f;
	constexpr float testSwerveSpeed = 700.0f;

	// The player car changes speed like a car, not in one frame.
	constexpr float testPlayerAcceleration = 900.0f;
	constexpr float testPlayerBraking = 1200.0f;

	// Contact tolerance for the stand-in geometry.
	constexpr float testContactMargin = 35.0f;

	// A stand-in for the physics: a box that follows the brain's wishes with limited acceleration and lane-change speed,
	// next to a player car that drives straight at a set speed. Bodies cannot pass through each other.
	// The pack's side of the situation (place in a column, turn beside the player car) is set by the test.
	struct FGChaseTestRig
	{
		FGChaseBrain brain;
		FGChaseProfile profile;
		FGChaseSituation situation;
		FRandomStream random = FRandomStream(20261207);

		// Speed the player car is heading for; situation.playerSpeed follows it.
		float playerTargetSpeed = 3000.0f;

		TSet<EGChaseState> visitedStates;
		int32 hits = 0;
		bool bTouchedOutsideAttack = false;
		bool bLastStepTouched = false;

		FGChaseTestRig()
		{
			situation.bHasAttackSlot = true;
			situation.bRoadAllowsAttack = true;
			situation.lead = profile.HoldLead;
			situation.playerSpeed = playerTargetSpeed;
			situation.ownSpeed = playerTargetSpeed;
		}

		float GetAcross() const
		{
			return situation.ownOffset - situation.playerOffset;
		}

		void SetPlayerSpeed(float speed)
		{
			playerTargetSpeed = speed;
			situation.playerSpeed = speed;
		}

		void Step()
		{
			const float playerRate = playerTargetSpeed > situation.playerSpeed ? testPlayerAcceleration : testPlayerBraking;
			situation.playerSpeed = FMath::FInterpConstantTo(situation.playerSpeed, playerTargetSpeed, testStep, playerRate);

			const EGChaseState stateBefore = brain.GetState();
			const FGChaseCommand command = brain.Update(situation, profile, testStep, random);
			visitedStates.Add(brain.GetState());

			const float acceleration = command.speed > situation.ownSpeed ? testAcceleration : testBraking;
			situation.ownSpeed = FMath::FInterpConstantTo(situation.ownSpeed, command.speed, testStep, acceleration);

			const float oldAcross = GetAcross();
			const float lateralSpeed = FMath::Lerp(testLaneChangeSpeed, testSwerveSpeed, command.steerUrgency);
			float newOffset = FMath::FInterpConstantTo(situation.ownOffset, command.offset, testStep, lateralSpeed);
			float newLead = situation.lead + (situation.ownSpeed - situation.playerSpeed) * testStep;

			// Keep the two boxes apart: a car that was beside the player car stops at its side, any other at its bumper.
			const float newAcross = newOffset - situation.playerOffset;
			if (FMath::Abs(newLead) < profile.ContactLength && FMath::Abs(newAcross) < profile.ContactWidth)
			{
				if (FMath::Abs(oldAcross) >= profile.ContactWidth)
				{
					newOffset = situation.playerOffset + (oldAcross >= 0.0f ? profile.ContactWidth : -profile.ContactWidth);
				}
				else
				{
					newLead = situation.lead >= 0.0f ? profile.ContactLength : -profile.ContactLength;
					situation.ownSpeed = situation.playerSpeed;
				}
			}

			situation.ownOffset = newOffset;
			situation.lead = newLead;
			situation.bTouchingPlayer = FMath::Abs(newLead) < profile.ContactLength + testContactMargin
				&& FMath::Abs(GetAcross()) < profile.ContactWidth + testContactMargin;

			if (situation.bTouchingPlayer && !bLastStepTouched)
			{
				const auto meansToHit = [](EGChaseState state)
				{
					return state == EGChaseState::AttackSlam || state == EGChaseState::AttackShunt || state == EGChaseState::BrakeCheck;
				};

				const bool bMeantToHit = meansToHit(stateBefore) || meansToHit(brain.GetState());
				hits += bMeantToHit ? 1 : 0;
				bTouchedOutsideAttack |= !bMeantToHit;
			}

			bLastStepTouched = situation.bTouchingPlayer;
		}

		void Run(float seconds)
		{
			for (float time = 0.0f; time < seconds; time += testStep)
			{
				Step();
			}
		}

		// Runs until the car commits to an attack; false when it did not within seconds.
		bool RunUntilAttacking(float seconds)
		{
			for (float time = 0.0f; time < seconds && !brain.IsAttacking(); time += testStep)
			{
				Step();
			}

			return brain.IsAttacking();
		}

		// Runs until the car starts for the back of the pack; false when it did not within seconds.
		bool RunUntilFallingBack(float seconds)
		{
			for (float time = 0.0f; time < seconds && !brain.IsFallingBack(); time += testStep)
			{
				Step();
			}

			return brain.IsFallingBack();
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseRoadGapTest, "WhosDriving.AI.Chase.RoadGap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseRoadGapTest::RunTest(const FString& parameters)
{
	TestEqual(TEXT("Open road keeps the plain difference"), FGChaseVehicleDriver::GetRoadGap(9900.0f, 200.0f, 10000.0f, false), -9700.0f);
	TestEqual(TEXT("Loop: just past the seam is ahead"), FGChaseVehicleDriver::GetRoadGap(9900.0f, 200.0f, 10000.0f, true), 300.0f);
	TestEqual(TEXT("Loop: just before the seam is behind"), FGChaseVehicleDriver::GetRoadGap(200.0f, 9900.0f, 10000.0f, true), -300.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChasePaceTest, "WhosDriving.AI.Chase.Pace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChasePaceTest::RunTest(const FString& parameters)
{
	FGChaseTestRig rig;
	rig.profile.AttackStyle = EGChaseAttackStyle::None;

	// Left 150 m behind a player car doing 108 km/h.
	rig.situation.lead = -15000.0f;
	rig.situation.ownSpeed = 0.0f;
	FGChaseCommand command = rig.brain.Update(rig.situation, rig.profile, testStep, rig.random);
	TestTrue(TEXT("A car left behind is asked to go faster than the player car"), command.speed > rig.situation.playerSpeed + rig.profile.CatchUpSpeed);
	TestTrue(TEXT("...but never faster than its top speed"), command.speed <= rig.profile.MaxSpeed);

	rig.Run(40.0f);
	TestTrue(TEXT("It catches up and takes its place"), FMath::Abs(rig.situation.lead - rig.profile.HoldLead) < 100.0f);
	TestTrue(TEXT("...at the player car's speed"), FMath::Abs(rig.situation.ownSpeed - rig.situation.playerSpeed) < 60.0f);
	TestTrue(TEXT("...and settles into the pack"), rig.brain.GetState() == EGChaseState::Shadow);

	for (const float playerSpeed : { 1200.0f, 4500.0f, 2600.0f })
	{
		rig.playerTargetSpeed = playerSpeed;
		rig.Run(25.0f);
		TestTrue(*FString::Printf(TEXT("Holds its place at %.0f cm/s"), playerSpeed), FMath::Abs(rig.situation.lead - rig.profile.HoldLead) < 150.0f);
	}

	rig.playerTargetSpeed = 0.0f;
	rig.Run(15.0f);
	TestTrue(TEXT("Stops when the player car stops"), rig.situation.ownSpeed < 30.0f);
	TestTrue(TEXT("...without driving past it"), rig.situation.lead < -rig.profile.ContactLength);
	TestFalse(TEXT("A car that only keeps pace never touches the player car"), rig.bTouchedOutsideAttack);

	// Ended up 90 m ahead in the player car's own lane.
	FGChaseTestRig ahead;
	ahead.profile.AttackStyle = EGChaseAttackStyle::None;
	ahead.situation.lead = 9000.0f;
	command = ahead.brain.Update(ahead.situation, ahead.profile, testStep, ahead.random);
	TestTrue(TEXT("A car too far ahead is asked to go slower than the player car"), command.speed < ahead.situation.playerSpeed);

	ahead.Run(40.0f);
	TestTrue(TEXT("It lets the player car through and takes its place behind"), FMath::Abs(ahead.situation.lead - ahead.profile.HoldLead) < 150.0f);
	TestFalse(TEXT("...going around the player car, not through it"), ahead.bTouchedOutsideAttack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseSideSlamTest, "WhosDriving.AI.Chase.SideSlam",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseSideSlamTest::RunTest(const FString& parameters)
{
	// The pack has given the car the player car's right side.
	FGChaseTestRig rig;
	rig.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	rig.profile.Aggression = 1.0f;
	rig.situation.flankSide = 1.0f;

	rig.Run(20.0f);
	TestTrue(TEXT("Pulls alongside first"), rig.visitedStates.Contains(EGChaseState::Flank));
	TestTrue(TEXT("Swerves into the player car"), rig.visitedStates.Contains(EGChaseState::AttackSlam));
	TestTrue(TEXT("The swerve lands"), rig.hits >= 1);
	TestTrue(TEXT("Pulls away after the hit"), rig.visitedStates.Contains(EGChaseState::Veer));
	TestFalse(TEXT("Stays beside the player car between hits"), rig.visitedStates.Contains(EGChaseState::Wait));

	rig.Run(60.0f);
	TestTrue(TEXT("Attacks again and again while its turn lasts"), rig.hits >= 3);
	TestFalse(TEXT("Never touches the player car by accident"), rig.bTouchedOutsideAttack);

	// Starts ahead of the player car, in the lane to its right.
	FGChaseTestRig ahead;
	ahead.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	ahead.profile.Aggression = 1.0f;
	ahead.situation.flankSide = 1.0f;
	ahead.situation.lead = 2000.0f;
	ahead.situation.ownOffset = ahead.profile.SideClearance;
	ahead.Run(20.0f);
	TestTrue(TEXT("A car ahead eases back to the player car and hits it"), ahead.hits >= 1 && !ahead.bTouchedOutsideAttack);
	TestEqual(TEXT("...from the side it was on"), ahead.brain.GetAttackSide(), 1.0f);

	// The pack has given the car the left side.
	FGChaseTestRig left;
	left.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	left.profile.Aggression = 1.0f;
	left.situation.flankSide = -1.0f;
	TestTrue(TEXT("Attacks from the left when that is its side"), left.RunUntilAttacking(10.0f));
	TestEqual(TEXT("...and from no other"), left.brain.GetAttackSide(), -1.0f);

	// Another pack car is still in the way on that side.
	FGChaseTestRig blocked;
	blocked.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	blocked.profile.Aggression = 1.0f;
	blocked.situation.flankSide = 1.0f;
	blocked.situation.bRightBlocked = true;
	blocked.Run(5.0f);
	TestTrue(TEXT("Waits in its column while its side is not clear"), blocked.brain.GetState() == EGChaseState::Shadow && blocked.hits == 0);
	blocked.situation.bRightBlocked = false;
	blocked.Run(10.0f);
	TestTrue(TEXT("...and goes once it is"), blocked.hits >= 1);

	// The player car hugs the right edge of the road.
	FGChaseTestRig edge;
	edge.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	edge.profile.Aggression = 1.0f;
	edge.situation.playerOffset = edge.profile.MaxLaneOffset - 100.0f;
	edge.situation.ownOffset = edge.situation.playerOffset;
	edge.situation.flankSide = 1.0f;
	edge.Run(10.0f);
	TestTrue(TEXT("Does not go for a side that is off the road"), !edge.visitedStates.Contains(EGChaseState::Flank) && edge.hits == 0);

	edge.situation.flankSide = -1.0f;
	TestTrue(TEXT("Still attacks when the player car is at the road edge"), edge.RunUntilAttacking(10.0f));
	TestEqual(TEXT("...from the inside"), edge.brain.GetAttackSide(), -1.0f);
	edge.Run(15.0f);
	TestTrue(TEXT("...and the hit lands"), edge.hits >= 1 && !edge.bTouchedOutsideAttack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseRearShuntTest, "WhosDriving.AI.Chase.RearShunt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseRearShuntTest::RunTest(const FString& parameters)
{
	FGChaseTestRig rig;
	rig.profile.AttackStyle = EGChaseAttackStyle::RearShunt;
	rig.profile.Aggression = 1.0f;

	rig.Run(15.0f);
	TestTrue(TEXT("Lines up behind the player car"), rig.visitedStates.Contains(EGChaseState::LineUpShunt));
	TestTrue(TEXT("Drives into its bumper"), rig.visitedStates.Contains(EGChaseState::AttackShunt) && rig.hits >= 1);
	TestFalse(TEXT("Falls back straight, without a swerve"), rig.visitedStates.Contains(EGChaseState::Veer));

	rig.Run(60.0f);
	TestTrue(TEXT("Attacks again after resting"), rig.hits >= 3);
	TestFalse(TEXT("Never touches the player car by accident"), rig.bTouchedOutsideAttack);

	// A car that can do both, waiting in its column for a turn beside the player car.
	FGChaseTestRig mixed;
	mixed.profile.AttackStyle = EGChaseAttackStyle::Mixed;
	mixed.profile.Aggression = 1.0f;
	mixed.Run(30.0f);
	TestTrue(TEXT("From its column a car only hits from behind"), mixed.hits >= 1 && !mixed.visitedStates.Contains(EGChaseState::AttackSlam));
	TestFalse(TEXT("...and does not go beside the player car before its turn"), mixed.visitedStates.Contains(EGChaseState::Flank));

	// Another pack car has moved in behind the player car.
	mixed.situation.bRearBlocked = true;
	mixed.Run(15.0f);
	const int32 hitsBefore = mixed.hits;
	mixed.Run(20.0f);
	TestEqual(TEXT("No new hit from behind while another car is in the way"), mixed.hits, hitsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseTurnTest, "WhosDriving.AI.Chase.Turn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseTurnTest::RunTest(const FString& parameters)
{
	// A car on its turn, with no other car to take over.
	FGChaseTestRig alone;
	alone.profile.AttackStyle = EGChaseAttackStyle::None;
	alone.situation.flankSide = -1.0f;
	alone.Run(alone.profile.StintTime + 15.0f);
	TestTrue(TEXT("A car on its turn runs beside the player car"), alone.brain.GetState() == EGChaseState::Flank
		&& FMath::Abs(alone.situation.lead - alone.profile.FlankLead) < 100.0f
		&& FMath::Abs(alone.GetAcross() + alone.profile.SideClearance) < 30.0f);
	TestFalse(TEXT("...for as long as nobody is waiting behind it"), alone.visitedStates.Contains(EGChaseState::FallBack));
	TestFalse(TEXT("...without touching the player car"), alone.bTouchedOutsideAttack);

	// Another car is waiting in the column.
	FGChaseTestRig relieved;
	relieved.profile.AttackStyle = EGChaseAttackStyle::None;
	relieved.situation.flankSide = 1.0f;
	relieved.situation.bReliefWaiting = true;

	float turnLength = 0.0f;
	for (float time = 0.0f; time < relieved.profile.StintTime + 15.0f && !relieved.brain.IsFallingBack(); time += testStep)
	{
		relieved.Step();
		turnLength += relieved.brain.IsOnTurn() ? testStep : 0.0f;
	}

	TestTrue(TEXT("With a car waiting, the turn ends"), relieved.brain.IsFallingBack() && !relieved.brain.IsOnTurn());
	TestTrue(TEXT("...when its time is up, not before"), FMath::Abs(turnLength - relieved.profile.StintTime) < 0.5f);

	// The pack takes the side back and points the car at the back of its column, behind the car that is moving up.
	relieved.situation.flankSide = 0.0f;
	relieved.situation.formationRow = 1;

	bool bClearOfColumn = true;
	for (float time = 0.0f; time < 15.0f && relieved.brain.IsFallingBack(); time += testStep)
	{
		relieved.Step();
		if (FMath::Abs(relieved.situation.lead - relieved.profile.HoldLead) < relieved.profile.ContactLength)
		{
			bClearOfColumn &= relieved.GetAcross() > relieved.profile.LaneSpacing + relieved.profile.ContactWidth;
		}
	}

	TestTrue(TEXT("Drops back down the outside, clear of the car that moves up"), bClearOfColumn && !relieved.brain.IsFallingBack());

	relieved.Run(15.0f);
	const float backRow = relieved.profile.HoldLead - relieved.profile.RowSpacing;
	TestTrue(TEXT("...and takes its place at the back of the column"), relieved.brain.GetState() == EGChaseState::Shadow
		&& FMath::Abs(relieved.situation.lead - backRow) < 150.0f
		&& FMath::Abs(relieved.GetAcross() - relieved.profile.LaneSpacing) < 30.0f);
	TestFalse(TEXT("...without touching the player car"), relieved.bTouchedOutsideAttack);

	// A car that rams keeps its turn between hits and still leaves on time.
	FGChaseTestRig rammer;
	rammer.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	rammer.profile.Aggression = 1.0f;
	rammer.situation.flankSide = 1.0f;
	rammer.situation.bReliefWaiting = true;
	TestTrue(TEXT("A car that rams leaves when its time is up all the same"), rammer.RunUntilFallingBack(rammer.profile.StintTime + 15.0f));
	TestTrue(TEXT("...with more than one hit landed on its turn"), rammer.hits >= 2);

	// A car that took a beating on its turn.
	FGChaseTestRig hurt;
	hurt.profile.AttackStyle = EGChaseAttackStyle::None;
	hurt.situation.flankSide = 1.0f;
	hurt.Run(8.0f);
	TestTrue(TEXT("Holds its side while it is in one piece"), hurt.brain.GetState() == EGChaseState::Flank);
	hurt.situation.bHurt = true;
	hurt.Step();
	TestTrue(TEXT("A car that is hurt leaves its side at once"), hurt.brain.IsFallingBack());

	// The pack takes the turn away, as it does from a car that has dropped far behind.
	FGChaseTestRig recalled;
	recalled.profile.AttackStyle = EGChaseAttackStyle::None;
	recalled.situation.flankSide = 1.0f;
	recalled.Run(8.0f);
	recalled.situation.flankSide = 0.0f;
	recalled.Run(15.0f);
	TestTrue(TEXT("A car whose turn is taken away goes back to its column"), recalled.brain.GetState() == EGChaseState::Shadow
		&& FMath::Abs(recalled.GetAcross() - recalled.profile.LaneSpacing) < 30.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseRestraintTest, "WhosDriving.AI.Chase.Restraint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseRestraintTest::RunTest(const FString& parameters)
{
	// In its column, or beside the player car on its turn: the car is in place to hit and has to hold back.
	const auto holdsBack = [](float flankSide, TFunctionRef<void(FGChaseTestRig&)> setUp)
	{
		FGChaseTestRig rig;
		rig.profile.Aggression = 1.0f;
		rig.situation.flankSide = flankSide;
		setUp(rig);
		rig.Run(30.0f);
		const EGChaseState place = flankSide != 0.0f ? EGChaseState::Flank : EGChaseState::Shadow;
		return rig.hits == 0 && !rig.bTouchedOutsideAttack && rig.brain.GetState() == place;
	};

	for (const float flankSide : { 0.0f, 1.0f })
	{
		const TCHAR* place = flankSide != 0.0f ? TEXT("beside the player car") : TEXT("in the column");
		TestTrue(*FString::Printf(TEXT("No attack without an attack slot, %s"), place),
			holdsBack(flankSide, [](FGChaseTestRig& rig) { rig.situation.bHasAttackSlot = false; }));
		TestTrue(*FString::Printf(TEXT("No attack on a road that does not allow it, %s"), place),
			holdsBack(flankSide, [](FGChaseTestRig& rig) { rig.situation.bRoadAllowsAttack = false; }));
		TestTrue(*FString::Printf(TEXT("No attack at aggression 0, %s"), place),
			holdsBack(flankSide, [](FGChaseTestRig& rig) { rig.profile.Aggression = 0.0f; }));
		TestTrue(*FString::Printf(TEXT("No attack with the attack style switched off, %s"), place),
			holdsBack(flankSide, [](FGChaseTestRig& rig) { rig.profile.AttackStyle = EGChaseAttackStyle::None; }));
		TestTrue(*FString::Printf(TEXT("A crawling player car is left alone, %s"), place), holdsBack(flankSide, [](FGChaseTestRig& rig)
		{
			rig.SetPlayerSpeed(rig.profile.MinPlayerSpeedToAttack * 0.5f);
			rig.situation.ownSpeed = rig.situation.playerSpeed;
		}));
	}

	TestTrue(TEXT("A car that only hits from behind does not swerve in from the side"),
		holdsBack(1.0f, [](FGChaseTestRig& rig) { rig.profile.AttackStyle = EGChaseAttackStyle::RearShunt; }));

	// The player car has braked into the car behind it.
	FGChaseTestRig braked;
	braked.profile.AttackStyle = EGChaseAttackStyle::None;
	braked.situation.lead = -(braked.profile.ContactLength + 10.0f);
	braked.Run(15.0f);
	TestTrue(TEXT("A car that got hit backs off to its place"), FMath::Abs(braked.situation.lead - braked.profile.HoldLead) < 150.0f && !braked.situation.bTouchingPlayer);

	// The car is pinned against the side of the player car and cannot get away by itself.
	FGChaseBrain pinned;
	FGChaseProfile pinnedProfile;
	FGChaseSituation pinnedSituation;
	FRandomStream pinnedRandom(7);
	pinnedSituation.lead = 0.0f;
	pinnedSituation.ownOffset = pinnedProfile.ContactWidth;
	pinnedSituation.playerSpeed = 3000.0f;
	pinnedSituation.ownSpeed = 3000.0f;
	pinnedSituation.bTouchingPlayer = true;

	// One physics callback is enough to finish a confirmed slam, even if the bodies separate immediately.
	FGChaseTestRig struck;
	struck.profile.AttackStyle = EGChaseAttackStyle::SideSlam;
	struck.profile.Aggression = 1.0f;
	struck.situation.flankSide = 1.0f;
	TestTrue(TEXT("The car commits to a side ram"), struck.RunUntilAttacking(10.0f));
	struck.situation.bTouchingPlayer = true;
	struck.situation.bRamLanded = true;
	struck.brain.Update(struck.situation, struck.profile, testStep, struck.random);
	TestTrue(TEXT("A confirmed ram peels away on the first update"), struck.brain.GetState() == EGChaseState::Veer);

	FGChaseCommand pinnedCommand;
	for (float time = 0.0f; time < 0.5f; time += testStep)
	{
		pinnedCommand = pinned.Update(pinnedSituation, pinnedProfile, testStep, pinnedRandom);
	}

	TestTrue(TEXT("A car that touches the player car pulls away to the side"),
		pinned.GetState() == EGChaseState::Veer && pinnedCommand.offset > pinnedSituation.ownOffset + pinnedProfile.ContactWidth);

	for (float time = 0.0f; time < 1.0f; time += testStep)
	{
		pinnedCommand = pinned.Update(pinnedSituation, pinnedProfile, testStep, pinnedRandom);
	}

	TestTrue(TEXT("A car that keeps grinding slows down to peel off"),
		pinned.GetState() == EGChaseState::VeerExtreme && pinnedCommand.speed < pinnedSituation.playerSpeed);

	// Places in the pack: two columns behind the player car's sides, rows stacking backwards.
	for (const int32 lane : { 1, -1 })
	{
		FGChaseTestRig second;
		second.profile.AttackStyle = EGChaseAttackStyle::None;
		second.situation.formationLane = lane;
		second.situation.formationRow = 1;
		second.Run(30.0f);
		TestTrue(*FString::Printf(TEXT("Second row of column %d keeps a row further back"), lane),
			FMath::Abs(second.situation.lead - (second.profile.HoldLead - second.profile.RowSpacing)) < 150.0f);
		TestTrue(*FString::Printf(TEXT("Column %d runs a lane to the side of the player car"), lane),
			FMath::Abs(second.GetAcross() - static_cast<float>(lane) * second.profile.LaneSpacing) < 30.0f);
		TestFalse(*FString::Printf(TEXT("Column %d is reached without touching the player car"), lane), second.bTouchedOutsideAttack);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseBlockTest, "WhosDriving.AI.Chase.Block",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseBlockTest::RunTest(const FString& parameters)
{
	// A car on its turn beside the player car that never rams.
	FGChaseTestRig blocker;
	blocker.profile.AttackStyle = EGChaseAttackStyle::None;
	blocker.situation.flankSide = 1.0f;
	blocker.Run(blocker.profile.BlockAfter * 0.5f);
	TestFalse(TEXT("A car that has only just come up beside the player car stays there"), blocker.brain.WantsBlock(blocker.profile));
	blocker.Run(blocker.profile.BlockAfter + 6.0f);
	TestTrue(TEXT("After a while beside it the car asks for the place ahead of it"), blocker.brain.WantsBlock(blocker.profile));

	// The pack gives it the place and takes its side back.
	blocker.situation.flankSide = 0.0f;
	blocker.situation.bBlocks = true;

	float reachTime = 0.0f;
	for (; reachTime < 10.0f && blocker.situation.lead < blocker.profile.BlockLead - 100.0f; reachTime += testStep)
	{
		blocker.Step();
	}

	TestTrue(TEXT("The car goes ahead of the player car"), blocker.brain.GetState() == EGChaseState::Block && reachTime < 10.0f);
	blocker.Run(2.0f);
	TestTrue(TEXT("...and holds a place right in front of it"), FMath::Abs(blocker.situation.lead - blocker.profile.BlockLead) < 100.0f
		&& FMath::Abs(blocker.GetAcross()) < 30.0f);
	TestFalse(TEXT("...having gone around it, not through it"), blocker.bTouchedOutsideAttack);

	// The player car changes lanes.
	blocker.situation.playerOffset = 350.0f;
	blocker.Run(1.5f);
	TestTrue(TEXT("It follows the player car across the road"), blocker.brain.GetState() == EGChaseState::Block
		&& FMath::Abs(blocker.GetAcross()) < 30.0f);
	TestFalse(TEXT("A car that never rams does not lean back on the player car either"), blocker.visitedStates.Contains(EGChaseState::BrakeCheck));

	TestTrue(TEXT("Its time in front runs out"), blocker.RunUntilFallingBack(blocker.profile.BlockTime));

	// The pack takes the place back and sends the car to the back of the column on the side it drops down.
	blocker.situation.bBlocks = false;
	blocker.Run(1.5f);
	const float columnSide = blocker.GetAcross() >= 0.0f ? 1.0f : -1.0f;
	blocker.situation.formationLane = columnSide > 0.0f ? 1 : -1;
	blocker.Run(20.0f);
	TestTrue(TEXT("...and it goes back to its column"), blocker.brain.GetState() == EGChaseState::Shadow
		&& FMath::Abs(blocker.situation.lead - blocker.profile.HoldLead) < 150.0f
		&& FMath::Abs(blocker.GetAcross() - columnSide * blocker.profile.LaneSpacing) < 30.0f);
	TestFalse(TEXT("...down the side of the player car, not through it"), blocker.bTouchedOutsideAttack);

	// A car that rams, sent ahead straight from its column.
	FGChaseTestRig checker;
	checker.profile.Aggression = 1.0f;
	checker.situation.bBlocks = true;
	TestTrue(TEXT("A car in front that rams leans back on the player car"), checker.RunUntilAttacking(15.0f)
		&& checker.brain.GetState() == EGChaseState::BrakeCheck);
	checker.Run(4.0f);
	TestTrue(TEXT("...until the two cars touch"), checker.hits >= 1);
	TestTrue(TEXT("Its time in front runs out all the same"), checker.RunUntilFallingBack(checker.profile.BlockTime + 6.0f));
	TestFalse(TEXT("It touches the player car only when it means to"), checker.bTouchedOutsideAttack);

	// A profile that does not lean on the player car.
	FGChaseTestRig polite;
	polite.profile.Aggression = 1.0f;
	polite.profile.BrakeCheckSpeed = 0.0f;
	polite.situation.bBlocks = true;
	polite.Run(polite.profile.BlockTime);
	TestTrue(TEXT("With no brake check speed the car in front only gets in the way"), polite.brain.GetState() == EGChaseState::Block
		&& !polite.visitedStates.Contains(EGChaseState::BrakeCheck) && polite.hits == 0 && !polite.bTouchedOutsideAttack);

	// The place is given just as the road goes into a bend.
	FGChaseTestRig bend;
	bend.profile.AttackStyle = EGChaseAttackStyle::None;
	bend.situation.flankSide = 1.0f;
	bend.Run(6.0f);
	bend.situation.flankSide = 0.0f;
	bend.situation.bBlocks = true;
	bend.situation.bRoadAllowsAttack = false;
	bend.Run(3.0f);
	TestTrue(TEXT("In a bend the car waits beside the player car instead of passing it"), bend.brain.GetState() == EGChaseState::Block
		&& bend.situation.lead < bend.profile.ContactLength && FMath::Abs(bend.GetAcross()) > bend.profile.ContactWidth);
	bend.situation.bRoadAllowsAttack = true;
	bend.Run(2.5f);
	TestTrue(TEXT("...and goes ahead once the road is straight"), bend.brain.GetState() == EGChaseState::Block
		&& bend.situation.lead > bend.profile.ContactLength);
	TestFalse(TEXT("...without touching the player car"), bend.bTouchedOutsideAttack);

	// A second car in front.
	FGChaseTestRig queued;
	queued.profile.Aggression = 1.0f;
	queued.situation.bBlocks = true;
	queued.situation.formationRow = 1;
	queued.Run(queued.profile.BlockTime);
	TestTrue(TEXT("A second car in front runs a row ahead of the first"),
		FMath::Abs(queued.situation.lead - (queued.profile.BlockLead + queued.profile.RowSpacing)) < 100.0f);
	TestFalse(TEXT("...and leaves the leaning to the first"), queued.visitedStates.Contains(EGChaseState::BrakeCheck));

	// A profile that never goes ahead.
	FGChaseTestRig follower;
	follower.profile.AttackStyle = EGChaseAttackStyle::None;
	follower.profile.BlockTime = 0.0f;
	follower.situation.bBlocks = true;
	follower.Run(10.0f);
	TestFalse(TEXT("With no time allowed in front the car stays behind the player car"), follower.visitedStates.Contains(EGChaseState::Block));
	TestTrue(TEXT("...in its column"), follower.brain.GetState() == EGChaseState::Shadow
		&& FMath::Abs(follower.situation.lead - follower.profile.HoldLead) < 150.0f);
	return true;
}

#endif
