#include "AI/Bus/GBusBrain.h"
#include "GBusEnemyDataAsset.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	constexpr float busTestStep = 1.0f / 60.0f;

	// What the stand-in bus can do, roughly what the enemy vehicle manages on the road.
	constexpr float busTestAcceleration = 1500.0f;
	constexpr float busTestBraking = 2500.0f;
	constexpr float busTestLaneChangeSpeed = 300.0f;
	constexpr float busTestSwerveSpeed = 600.0f;

	// The player car changes speed like a car, not in one frame.
	constexpr float busTestPlayerAcceleration = 900.0f;
	constexpr float busTestPlayerBraking = 1200.0f;

	// Contact tolerance for the stand-in geometry.
	constexpr float busTestContactMargin = 35.0f;

	// The pack's rules the stand-in follows: a turn goes to a car this close to the front of its column, this long after its
	// last one, and is lost this far behind the player car.
	constexpr float busTestTurnRows = 2.0f;
	constexpr float busTestTurnRest = 2.0f;
	constexpr float busTestTurnLost = 2500.0f;

	// ...and a car level with another one stops this far short of it when it moves towards it.
	constexpr float busTestMemberLengthMargin = 150.0f;
	constexpr float busTestMemberWidthMargin = 100.0f;

	// A stand-in for the physics and for the pack: a box that follows the brain's wishes with limited acceleration and
	// lane-change speed, next to a player car that drives straight at a set speed. Bodies cannot pass through each other.
	struct FGBusTestRig
	{
		FGBusBrain brain;
		FGChaseProfile profile = GetDefault<UGBusEnemyDataAsset>()->MakeChaseProfile();
		FGChaseSituation situation;
		FRandomStream random = FRandomStream(20261208);

		// Speed the player car is heading for; situation.playerSpeed follows it.
		float playerTargetSpeed = 3000.0f;

		// The side of the player car the pack gives the bus when its turn comes: 1 right, -1 left, 0 never.
		float packSide = 1.0f;

		// A ramming car in the gap between the columns, right behind the player car: cm ahead of the player car (negative
		// when behind it), MAX_flt for none. The bus cannot move across it, and the pack tells the bus that it is there.
		float gapCarLead = MAX_flt;

		float time = 0.0f;
		float lastTurnEnd = -100.0f;

		// What the run showed.
		TArray<EGBusState> stateChanges;
		float stateStart = 0.0f;
		float gunOutTime = 0.0f;
		float firingTime = 0.0f;
		float firstShotTime = -1.0f;
		float largestOffset = 0.0f;
		bool bTouchedPlayer = false;
		bool bFiredWithGunIn = false;

		// On a turn with the player car between the bus and the side it was given.
		bool bTurnAcrossPlayer = false;

		// The closest the bus came to the player car's tail while it was in the player car's lane behind it; a lead, so negative.
		float nearestBehindPlayer = -MAX_flt;

		FGBusTestRig()
		{
			brain.SetCycle(GetDefault<UGBusEnemyDataAsset>()->MakeCycle(1.5f));
			situation.lead = profile.HoldLead;
			situation.ownOffset = profile.LaneSpacing;
			situation.playerSpeed = playerTargetSpeed;
			situation.ownSpeed = playerTargetSpeed;
		}

		float GetAcross() const
		{
			return situation.ownOffset - situation.playerOffset;
		}

		// Seconds the brain has been in its current state.
		float GetStateTime() const
		{
			return time - stateStart;
		}

		void UpdatePack()
		{
			if (brain.IsFallingBack())
			{
				lastTurnEnd = time;
			}

			if (situation.flankSide != 0.0f && (brain.IsFallingBack() || situation.lead < -busTestTurnLost))
			{
				situation.flankSide = 0.0f;
				lastTurnEnd = time;
			}

			const bool bInColumn = situation.flankSide == 0.0f && !brain.IsFallingBack() && situation.lead < 0.0f;
			const bool bAtFront = situation.lead > profile.HoldLead - profile.RowSpacing * busTestTurnRows;
			if (bInColumn && bAtFront && packSide != 0.0f && brain.TakesTurns(profile) && time - lastTurnEnd >= busTestTurnRest)
			{
				situation.flankSide = packSide;
			}
		}

		void Step()
		{
			const float playerRate = playerTargetSpeed > situation.playerSpeed ? busTestPlayerAcceleration : busTestPlayerBraking;
			situation.playerSpeed = FMath::FInterpConstantTo(situation.playerSpeed, playerTargetSpeed, busTestStep, playerRate);

			UpdatePack();

			const bool bGapCar = gapCarLead < MAX_flt;
			situation.bRearBlocked = bGapCar && gapCarLead < 0.0f && gapCarLead > situation.lead - profile.ContactLength * 0.5f;

			const EGBusState stateBefore = brain.GetState();
			const FGChaseCommand command = brain.Update(situation, profile, busTestStep, random);
			largestOffset = FMath::Max(largestOffset, FMath::Abs(command.offset));

			const float acceleration = command.speed > situation.ownSpeed ? busTestAcceleration : busTestBraking;
			situation.ownSpeed = FMath::FInterpConstantTo(situation.ownSpeed, command.speed, busTestStep, acceleration);

			const float oldAcross = GetAcross();
			const float lateralSpeed = FMath::Lerp(busTestLaneChangeSpeed, busTestSwerveSpeed, FMath::Clamp(command.steerUrgency, 0.0f, 1.0f));
			float newOffset = FMath::FInterpConstantTo(situation.ownOffset, command.offset, busTestStep, lateralSpeed);
			float newLead = situation.lead + (situation.ownSpeed - situation.playerSpeed) * busTestStep;

			// The pack does not let a car slide into one that is level with it.
			if (bGapCar && FMath::Abs(gapCarLead - situation.lead) < profile.ContactLength + busTestMemberLengthMargin)
			{
				const float sideGap = profile.ContactWidth + busTestMemberWidthMargin;
				if (oldAcross <= -sideGap)
				{
					newOffset = FMath::Min(newOffset, situation.playerOffset - sideGap);
				}
				else if (oldAcross >= sideGap)
				{
					newOffset = FMath::Max(newOffset, situation.playerOffset + sideGap);
				}
			}

			// Keep the two boxes apart: a bus that was beside the player car stops at its side, any other at its bumper.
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
			situation.bTouchingPlayer = FMath::Abs(newLead) < profile.ContactLength + busTestContactMargin
				&& FMath::Abs(GetAcross()) < profile.ContactWidth + busTestContactMargin;
			bTouchedPlayer |= situation.bTouchingPlayer;
			bTurnAcrossPlayer |= brain.IsOnTurn() && brain.GetAttackSide() * GetAcross() < -profile.ContactWidth;
			if (situation.lead < 0.0f && FMath::Abs(GetAcross()) < profile.ContactWidth)
			{
				nearestBehindPlayer = FMath::Max(nearestBehindPlayer, situation.lead);
			}

			time += busTestStep;
			if (brain.GetState() != stateBefore)
			{
				stateChanges.Add(brain.GetState());
				stateStart = time;
			}

			gunOutTime += brain.IsGunOut() ? busTestStep : 0.0f;
			if (brain.IsFiring())
			{
				firingTime += busTestStep;
				firstShotTime = firstShotTime < 0.0f ? time : firstShotTime;
				bFiredWithGunIn |= !brain.IsGunOut();
			}
		}

		void Run(float seconds)
		{
			for (float elapsed = 0.0f; elapsed < seconds; elapsed += busTestStep)
			{
				Step();
			}
		}

		// Runs until the brain is in that state; false when it did not get there within seconds.
		bool RunUntil(EGBusState wanted, float seconds)
		{
			for (float elapsed = 0.0f; elapsed < seconds && brain.GetState() != wanted; elapsed += busTestStep)
			{
				Step();
			}

			return brain.GetState() == wanted;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusApproachTest, "WhosDriving.AI.Bus.Approach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusApproachTest::RunTest(const FString& parameters)
{
	// Left 50 m behind a player car doing 108 km/h.
	FGBusTestRig rig;
	rig.situation.lead = -5000.0f;

	const FGChaseCommand command = rig.brain.Update(rig.situation, rig.profile, busTestStep, rig.random);
	TestTrue(TEXT("A bus left behind goes faster than the player car"), command.speed > rig.situation.playerSpeed + rig.profile.CatchUpSpeed * 0.5f);
	TestTrue(TEXT("...by no more than its approach speed"), command.speed <= rig.situation.playerSpeed + rig.profile.CatchUpSpeed + 1.0f);

	FGBusTestRig eager;
	eager.situation.lead = -5000.0f;
	eager.profile.CatchUpSpeed = rig.profile.CatchUpSpeed * 2.0f;
	const FGChaseCommand eagerCommand = eager.brain.Update(eager.situation, eager.profile, busTestStep, eager.random);
	TestTrue(TEXT("A higher approach speed closes the gap faster"), eagerCommand.speed > command.speed + rig.profile.CatchUpSpeed * 0.5f);

	TestTrue(TEXT("It catches up, pulls alongside and starts its attack"), rig.RunUntil(EGBusState::Attack, 30.0f));
	TestTrue(TEXT("...level with the player car"), FMath::Abs(rig.situation.lead - rig.profile.FlankLead) < 250.0f);
	TestTrue(TEXT("...at its parallel distance, on the side the pack gave it"), FMath::Abs(rig.GetAcross() - rig.profile.SideClearance) < 160.0f);
	TestTrue(TEXT("...at the player car's speed"), FMath::Abs(rig.situation.ownSpeed - rig.situation.playerSpeed) < 400.0f);
	TestEqual(TEXT("It works on the right side"), rig.brain.GetAttackSide(), 1.0f);
	TestTrue(TEXT("It is on its turn"), rig.brain.IsOnTurn());
	TestFalse(TEXT("It never touches the player car on the way"), rig.bTouchedPlayer);
	TestTrue(TEXT("The door stays shut until it is in place"), rig.gunOutTime <= busTestStep * 1.5f);

	// The other side, further out.
	FGBusTestRig left;
	left.packSide = -1.0f;
	left.profile.SideClearance = 550.0f;
	left.situation.ownOffset = -left.profile.LaneSpacing;
	left.situation.formationLane = -1;
	TestTrue(TEXT("A bus given the left side attacks from there"), left.RunUntil(EGBusState::Attack, 30.0f));
	TestTrue(TEXT("...at the parallel distance it was set"), FMath::Abs(left.GetAcross() + 550.0f) < 160.0f);
	TestEqual(TEXT("It works on the left side"), left.brain.GetAttackSide(), -1.0f);
	TestFalse(TEXT("...without touching the player car"), left.bTouchedPlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusWaitsForSideTest, "WhosDriving.AI.Bus.WaitsForSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusWaitsForSideTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	rig.packSide = 0.0f;
	rig.situation.lead = -4000.0f;
	rig.Run(25.0f);

	TestTrue(TEXT("A bus with no side to go to stays in the approach"), rig.brain.GetState() == EGBusState::Approach && rig.stateChanges.IsEmpty());
	TestTrue(TEXT("...in its place in the column behind the player car"), FMath::Abs(rig.situation.lead - rig.profile.HoldLead) < 150.0f);
	TestTrue(TEXT("...in its lane"), FMath::Abs(rig.GetAcross() - rig.profile.LaneSpacing) < 60.0f);
	TestFalse(TEXT("It is not on a turn"), rig.brain.IsOnTurn());
	TestTrue(TEXT("It is ready to take one"), rig.brain.TakesTurns(rig.profile));
	TestEqual(TEXT("Its door stays shut"), rig.gunOutTime, 0.0f);
	TestEqual(TEXT("It does not shoot"), rig.firingTime, 0.0f);

	// The player car runs along the right edge of the road: there is no room on its right.
	FGBusTestRig edge;
	edge.situation.playerOffset = edge.profile.MaxLaneOffset - 100.0f;
	edge.situation.ownOffset = edge.situation.playerOffset;
	edge.Run(25.0f);
	TestTrue(TEXT("A bus does not take a side that is off the road"), edge.stateChanges.IsEmpty() && !edge.brain.IsOnTurn());
	TestTrue(TEXT("...and never asks for a place off the road"), edge.largestOffset <= edge.profile.MaxLaneOffset + 1.0f);
	TestFalse(TEXT("...or touches the player car"), edge.bTouchedPlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusAttackTest, "WhosDriving.AI.Bus.Attack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusAttackTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	FGBusCycle cycle;
	cycle.attackDuration = 4.0f;
	cycle.cooldownDuration = 5.0f;
	cycle.deployTime = 1.5f;
	rig.brain.SetCycle(cycle);

	TestTrue(TEXT("The bus gets to its attack"), rig.RunUntil(EGBusState::Attack, 30.0f));
	const float attackStart = rig.time;
	TestTrue(TEXT("The door opens with the attack"), rig.brain.IsGunOut());
	TestFalse(TEXT("No shot while the gun is coming out"), rig.brain.IsFiring());

	// Through the attack the bus has to stay where it is.
	float largestDrift = 0.0f;
	float largestGapError = 0.0f;
	while (rig.brain.GetState() == EGBusState::Attack && rig.time - attackStart < 20.0f)
	{
		rig.Step();
		if (rig.brain.GetState() == EGBusState::Attack)
		{
			largestDrift = FMath::Max(largestDrift, FMath::Abs(rig.situation.lead - rig.profile.FlankLead));
			largestGapError = FMath::Max(largestGapError, FMath::Abs(rig.GetAcross() - rig.profile.SideClearance));
		}
	}

	const float attackTime = rig.time - attackStart;
	TestTrue(TEXT("The first shot comes when the gun is out"), FMath::Abs(rig.firstShotTime - attackStart - cycle.deployTime) < 0.05f);
	TestTrue(TEXT("It shoots for the attack duration"), FMath::Abs(rig.firingTime - cycle.attackDuration) < 0.05f);
	TestTrue(TEXT("The attack lasts as long as the gun takes to come out plus the attack duration"),
		FMath::Abs(attackTime - cycle.deployTime - cycle.attackDuration) < 0.05f);
	TestTrue(TEXT("The door is open for the whole attack"), FMath::Abs(rig.gunOutTime - attackTime) < 0.05f);
	TestTrue(TEXT("It stays level with the player car"), largestDrift < 280.0f);
	TestTrue(TEXT("...at its parallel distance"), largestGapError < 160.0f);
	TestTrue(TEXT("Then it retreats"), rig.brain.GetState() == EGBusState::Retreat);
	TestFalse(TEXT("...with its door shut"), rig.brain.IsGunOut() || rig.brain.IsFiring());
	TestFalse(TEXT("It never shoots through a shut door"), rig.bFiredWithGunIn);
	TestFalse(TEXT("It never touches the player car"), rig.bTouchedPlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusHoldsStationTest, "WhosDriving.AI.Bus.HoldsStation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusHoldsStationTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	FGBusCycle cycle;
	cycle.attackDuration = 24.0f;
	cycle.cooldownDuration = 5.0f;
	cycle.deployTime = 1.0f;
	rig.brain.SetCycle(cycle);

	TestTrue(TEXT("The bus gets to its attack"), rig.RunUntil(EGBusState::Attack, 30.0f));
	rig.Run(cycle.deployTime);

	// The player car slows down, speeds up and slows down again under fire.
	const float firingBefore = rig.firingTime;
	for (const float playerSpeed : { 1800.0f, 4200.0f, 2600.0f })
	{
		rig.playerTargetSpeed = playerSpeed;
		rig.Run(7.0f);
	}

	TestTrue(TEXT("The bus keeps up with a player car that changes speed"), rig.brain.GetState() == EGBusState::Attack);
	TestTrue(TEXT("...and keeps it under fire nearly all the time"), rig.firingTime - firingBefore > 21.0f * 0.9f);
	TestFalse(TEXT("...without touching it"), rig.bTouchedPlayer);

	// The player car is suddenly far behind: it braked hard.
	rig.situation.lead = 3000.0f;
	const float firingAtLoss = rig.firingTime;
	rig.Step();
	TestFalse(TEXT("A bus that is not level with the player car holds its fire"), rig.brain.IsFiring());
	TestTrue(TEXT("...with the door still open"), rig.brain.IsGunOut());

	// Kept away from the player car, it gives the attack up.
	for (int32 step = 0; step < 240 && rig.brain.GetState() == EGBusState::Attack; ++step)
	{
		rig.situation.lead = 3000.0f;
		rig.Step();
	}

	TestTrue(TEXT("It gives the attack up when it cannot get level again"), rig.brain.GetState() == EGBusState::Retreat);
	TestTrue(TEXT("...without another shot"), rig.firingTime - firingAtLoss < busTestStep * 1.5f);

	// The pack takes the turn away in the middle of an attack.
	FGBusTestRig robbed;
	TestTrue(TEXT("Another bus gets to its attack"), robbed.RunUntil(EGBusState::Attack, 30.0f));
	robbed.packSide = 0.0f;
	robbed.situation.flankSide = 0.0f;
	robbed.Step();
	TestTrue(TEXT("A bus that loses its turn retreats at once"), robbed.brain.GetState() == EGBusState::Retreat);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusGivesWayTest, "WhosDriving.AI.Bus.GivesWay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusGivesWayTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	TestTrue(TEXT("The bus gets to its attack"), rig.RunUntil(EGBusState::Attack, 30.0f));
	rig.Run(rig.brain.GetCycle().deployTime + 0.5f);
	const float firingBefore = rig.firingTime;

	// The player car swerves three metres towards the bus, faster than the bus changes lanes when nothing hurries it.
	float largestLag = 0.0f;
	float smallestGap = MAX_flt;
	for (int32 step = 0; step < 150; ++step)
	{
		if (step < 36)
		{
			rig.situation.playerOffset += 500.0f * busTestStep;
		}

		rig.Step();
		largestLag = FMath::Max(largestLag, FMath::Abs(rig.situation.lead - rig.profile.FlankLead));
		smallestGap = FMath::Min(smallestGap, rig.GetAcross());
	}

	TestTrue(TEXT("A bus the player car swerves at stays level with it"), largestLag < 250.0f);
	TestTrue(TEXT("...and gives way sideways before the cars meet"), smallestGap > rig.profile.ContactWidth + 50.0f);
	TestFalse(TEXT("...without touching it"), rig.bTouchedPlayer);
	TestTrue(TEXT("It keeps shooting"), rig.firingTime - firingBefore > 2.3f);
	TestTrue(TEXT("...and is back at its parallel distance"), FMath::Abs(rig.GetAcross() - rig.profile.SideClearance) < 100.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusRetreatTest, "WhosDriving.AI.Bus.Retreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusRetreatTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	FGBusCycle cycle;
	cycle.attackDuration = 2.0f;
	cycle.cooldownDuration = 7.0f;
	cycle.deployTime = 1.0f;
	rig.brain.SetCycle(cycle);

	TestTrue(TEXT("The bus gets through its attack"), rig.RunUntil(EGBusState::Attack, 30.0f) && rig.RunUntil(EGBusState::Retreat, 10.0f));
	const float retreatStart = rig.time;
	const float firingBefore = rig.firingTime;
	const float gunOutBefore = rig.gunOutTime;
	TestTrue(TEXT("A retreating bus tells the pack it is on its way back"), rig.brain.IsFallingBack());
	TestFalse(TEXT("...and that it takes no turn for now"), rig.brain.TakesTurns(rig.profile));

	// It leaves along the outside, never across the player car.
	bool bCutIn = false;
	bool bTookTurns = false;
	float behindAfter = -1.0f;
	while (rig.brain.GetState() == EGBusState::Retreat && rig.time - retreatStart < 30.0f)
	{
		rig.Step();
		const bool bBeside = FMath::Abs(rig.situation.lead) < rig.profile.ContactLength;
		bCutIn |= bBeside && rig.GetAcross() < rig.profile.SideClearance - 60.0f;
		bTookTurns |= rig.brain.GetState() == EGBusState::Retreat && rig.brain.TakesTurns(rig.profile);
		if (behindAfter < 0.0f && rig.situation.lead < -rig.profile.ContactLength)
		{
			behindAfter = rig.time - retreatStart;
		}
	}

	TestTrue(TEXT("The retreat lasts the cooldown"), FMath::Abs(rig.time - retreatStart - cycle.cooldownDuration) < 0.05f);
	TestTrue(TEXT("The bus drops behind the player car"), behindAfter > 0.0f && behindAfter < 6.0f);
	TestFalse(TEXT("...without closing in on it"), bCutIn);
	TestFalse(TEXT("...or touching it"), rig.bTouchedPlayer);
	TestFalse(TEXT("It asks for no turn while it rests"), bTookTurns);
	TestEqual(TEXT("Its door stays shut"), rig.gunOutTime, gunOutBefore);
	TestEqual(TEXT("It does not shoot"), rig.firingTime, firingBefore);
	TestTrue(TEXT("After the cooldown it approaches again"), rig.brain.GetState() == EGBusState::Approach);
	TestTrue(TEXT("...from behind the player car"), rig.situation.lead < -rig.profile.ContactLength);
	TestFalse(TEXT("...no longer on its way back"), rig.brain.IsFallingBack());

	// The pack put a bus that got ahead of the player car in its way, as it does with ramming cars.
	FGBusTestRig ahead;
	ahead.packSide = 0.0f;
	ahead.situation.lead = 2000.0f;
	ahead.Step();
	TestFalse(TEXT("A bus ahead of the player car asks for no turn"), ahead.brain.TakesTurns(ahead.profile));
	ahead.situation.bBlocks = true;
	ahead.Step();
	TestTrue(TEXT("A bus the pack put in the player car's way gives that place up"), ahead.brain.IsFallingBack());
	ahead.situation.bBlocks = false;
	ahead.Run(30.0f);
	TestTrue(TEXT("It lets the player car through and takes its place behind"), FMath::Abs(ahead.situation.lead - ahead.profile.HoldLead) < 150.0f);
	TestFalse(TEXT("...going around the player car, not through it"), ahead.bTouchedPlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusChangesColumnTest, "WhosDriving.AI.Bus.ChangesColumn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusChangesColumnTest::RunTest(const FString& parameters)
{
	// Out on the left after an attack there, when the pack moves the bus to the column on the right, whose side is free.
	FGBusTestRig rig;
	rig.situation.ownOffset = -(rig.profile.SideClearance + rig.profile.LaneSpacing);
	rig.situation.formationLane = 1;
	rig.Step();
	TestFalse(TEXT("A bus whose column is across the player car asks for no turn from where it is"), rig.brain.TakesTurns(rig.profile));

	TestTrue(TEXT("It goes over to its column and attacks from that side"), rig.RunUntil(EGBusState::Attack, 30.0f));
	TestEqual(TEXT("...the right one"), rig.brain.GetAttackSide(), 1.0f);
	TestTrue(TEXT("...at its parallel distance"), FMath::Abs(rig.GetAcross() - rig.profile.SideClearance) < 160.0f);
	TestFalse(TEXT("It took no turn with the player car between it and its side"), rig.bTurnAcrossPlayer);
	TestTrue(TEXT("It crossed over well behind the player car"),
		rig.nearestBehindPlayer > -MAX_flt && rig.nearestBehindPlayer < -(rig.profile.ContactLength + 100.0f));
	TestFalse(TEXT("...without touching it"), rig.bTouchedPlayer);

	// A ramming car is lining up its hit in the gap between the columns, level with the bus.
	FGBusTestRig blocked;
	blocked.situation.ownOffset = -(blocked.profile.SideClearance + blocked.profile.LaneSpacing);
	blocked.situation.formationLane = 1;
	blocked.gapCarLead = blocked.profile.HoldLead - 150.0f;
	TestTrue(TEXT("With a car in the gap between the columns the bus still gets to its side and attacks"), blocked.RunUntil(EGBusState::Attack, 40.0f));
	TestEqual(TEXT("...the right one"), blocked.brain.GetAttackSide(), 1.0f);
	TestFalse(TEXT("It took no turn with the player car between it and its side"), blocked.bTurnAcrossPlayer);
	TestTrue(TEXT("It crossed over behind that car"),
		blocked.nearestBehindPlayer > -MAX_flt && blocked.nearestBehindPlayer < blocked.gapCarLead - blocked.profile.ContactLength);
	TestFalse(TEXT("...without touching the player car"), blocked.bTouchedPlayer);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusCycleTest, "WhosDriving.AI.Bus.Cycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusCycleTest::RunTest(const FString& parameters)
{
	FGBusTestRig rig;
	FGBusCycle cycle;
	cycle.attackDuration = 3.0f;
	cycle.cooldownDuration = 4.0f;
	cycle.deployTime = 1.0f;
	rig.brain.SetCycle(cycle);
	rig.Run(90.0f);

	int32 attacks = 0;
	bool bInOrder = true;
	EGBusState previous = EGBusState::Approach;
	for (const EGBusState state : rig.stateChanges)
	{
		attacks += state == EGBusState::Attack ? 1 : 0;
		const EGBusState expected = previous == EGBusState::Approach ? EGBusState::Attack
			: (previous == EGBusState::Attack ? EGBusState::Retreat : EGBusState::Approach);
		bInOrder &= state == expected;
		previous = state;
	}

	TestTrue(TEXT("The bus repeats its cycle"), attacks >= 4);
	TestTrue(TEXT("...always approach, attack, retreat"), bInOrder);

	const int32 finishedAttacks = previous == EGBusState::Attack ? attacks - 1 : attacks;
	TestTrue(TEXT("Every attack shoots for the attack duration"),
		rig.firingTime >= static_cast<float>(finishedAttacks) * cycle.attackDuration - 0.1f
		&& rig.firingTime <= static_cast<float>(attacks) * cycle.attackDuration + 0.1f);
	TestFalse(TEXT("It never touches the player car"), rig.bTouchedPlayer);
	TestFalse(TEXT("It never shoots through a shut door"), rig.bFiredWithGunIn);

	rig.brain.Reset();
	TestTrue(TEXT("A reset bus starts with the approach"), rig.brain.GetState() == EGBusState::Approach && !rig.brain.IsGunOut() && !rig.brain.IsFiring());
	TestEqual(TEXT("...and keeps its timing"), rig.brain.GetCycle().attackDuration, cycle.attackDuration);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBusDataAssetTest, "WhosDriving.AI.Bus.DataAsset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBusDataAssetTest::RunTest(const FString& parameters)
{
	UGBusEnemyDataAsset* data = NewObject<UGBusEnemyDataAsset>();
	data->ParallelDistance = 520.0f;
	data->ApproachSpeed = 900.0f;
	data->AttackDuration = 3.0f;
	data->CooldownDuration = 7.0f;
	data->Chase.MaxSpeed = 7000.0f;

	const FGChaseProfile profile = data->MakeChaseProfile();
	TestEqual(TEXT("The parallel distance is the gap the bus keeps beside the player car"), profile.SideClearance, 520.0f);
	TestEqual(TEXT("The approach speed is the speed it closes in with"), profile.CatchUpSpeed, 900.0f);
	TestEqual(TEXT("The rest of the chase profile is kept"), profile.MaxSpeed, 7000.0f);

	const FGBusCycle cycle = data->MakeCycle(1.25f);
	TestEqual(TEXT("The attack duration reaches the cycle"), cycle.attackDuration, 3.0f);
	TestEqual(TEXT("The cooldown duration reaches the cycle"), cycle.cooldownDuration, 7.0f);
	TestEqual(TEXT("The deploy time reaches the cycle"), cycle.deployTime, 1.25f);
	return true;
}

#endif
