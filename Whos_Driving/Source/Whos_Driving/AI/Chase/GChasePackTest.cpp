#include "AI/Chase/GChasePack.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	constexpr int32 testMaxAttackers = 2;
	constexpr int32 testMaxFlankers = 2;

	FGChasePackReport MakePackReport(float lead, float across, float speed = 3000.0f)
	{
		FGChasePackReport report;
		report.lead = lead;
		report.across = across;
		report.speed = speed;
		return report;
	}

	// Cars far enough behind the player car that nobody is handed a turn beside it.
	constexpr float farBehind = -4500.0f;

	// Cars report more often than the pack forgets them.
	constexpr double testReportInterval = 0.4;

	struct FGChasePackTestCar
	{
		float lead = 0.0f;
		float across = 0.0f;
		bool bFallingBack = false;
		bool bWantsBlock = false;
		FGChasePackSlot slot;
	};

	// A handful of cars that all report to one pack, the way the cars of a chase do every frame.
	struct FGChasePackTestChase
	{
		FGChasePack pack;
		FGChaseProfile profile;
		TArray<FGChasePackTestCar> cars;
		double time = 0.0;
		int32 maxFlankers = testMaxFlankers;
		int32 maxBlockers = 0;

		// Every car reports twice, so that each slot reflects what the others have just reported.
		void Report()
		{
			for (int32 pass = 0; pass < 2; ++pass)
			{
				for (int32 index = 0; index < cars.Num(); ++index)
				{
					FGChasePackReport report = MakePackReport(cars[index].lead, cars[index].across);
					report.bFallingBack = cars[index].bFallingBack;
					report.bWantsBlock = cars[index].bWantsBlock;
					cars[index].slot = pack.Report(static_cast<uint32>(index + 1), report, profile, time, testMaxAttackers, maxFlankers, maxBlockers);
				}
			}
		}

		void Advance()
		{
			time += testReportInterval;
			Report();
		}

		void Place(int32 index, float lead, float across, bool bFallingBack = false)
		{
			cars[index].lead = lead;
			cars[index].across = across;
			cars[index].bFallingBack = bFallingBack;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChasePackPlacesTest, "WhosDriving.AI.Chase.PackPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChasePackPlacesTest::RunTest(const FString& parameters)
{
	const FGChaseProfile profile;
	FGChasePack pack;

	const auto report = [&pack, &profile](uint32 car, float lead, float across, double time)
	{
		return pack.Report(car, MakePackReport(lead, across), profile, time, testMaxAttackers, testMaxFlankers);
	};

	// Four cars arrive behind the player car, all on its right, one after another.
	const FGChasePackSlot first = report(1, farBehind, 50.0f, 0.0);
	const FGChasePackSlot second = report(2, farBehind - 1000.0f, 50.0f, 0.0);
	const FGChasePackSlot third = report(3, farBehind - 2000.0f, 50.0f, 0.0);
	const FGChasePackSlot fourth = report(4, farBehind - 3000.0f, 50.0f, 0.0);
	TestTrue(TEXT("The first car takes the column on its side"), first.lane == 1 && first.row == 0);
	TestTrue(TEXT("The second one starts the other column"), second.lane == -1 && second.row == 0);
	TestTrue(TEXT("The next two queue behind them"), third.lane == 1 && third.row == 1 && fourth.lane == -1 && fourth.row == 1);
	TestTrue(TEXT("Nobody gets a turn beside the player car from that far back"),
		first.flankSide == 0.0f && second.flankSide == 0.0f && third.flankSide == 0.0f && fourth.flankSide == 0.0f);

	// Rows follow the order the cars are really in.
	TestEqual(TEXT("A car keeps its row while the car behind is only level with it"), report(3, farBehind + 100.0f, 380.0f, 0.1).row, 1);
	TestEqual(TEXT("...and takes the front row once it is clearly ahead"), report(3, farBehind + 900.0f, 380.0f, 0.1).row, 0);
	TestEqual(TEXT("...which moves the other car back"), report(1, farBehind, 380.0f, 0.1).row, 1);

	// A car that stops reporting (car 3 here) leaves its place to the next one.
	for (const double time : { 0.4, 0.8 })
	{
		report(1, farBehind, 380.0f, time);
		report(2, farBehind - 1000.0f, -380.0f, time);
		report(4, farBehind - 3000.0f, -380.0f, time);
	}

	TestEqual(TEXT("A car moves up when the one ahead of it is gone"), report(1, farBehind, 380.0f, 0.8).row, 0);
	TestEqual(TEXT("...and the pack is one car smaller"), pack.Num(), 3);

	// The columns stay even.
	for (const double time : { 1.2, 1.6 })
	{
		report(2, farBehind - 1000.0f, -380.0f, time);
		report(4, farBehind - 3000.0f, -380.0f, time);
	}

	TestEqual(TEXT("With one column empty the last car of the other moves over"), report(4, farBehind - 3000.0f, -380.0f, 1.6).lane, 1);
	TestEqual(TEXT("...while the car at its front stays"), report(2, farBehind - 1000.0f, -380.0f, 1.6).lane, -1);

	TestTrue(TEXT("A full pack has no room for a new car"), !pack.HasRoom(9, 2, 1.6));
	TestTrue(TEXT("...but a car that is in it already stays in"), pack.HasRoom(2, 2, 1.6));
	TestTrue(TEXT("...and a larger limit lets the new car in"), pack.HasRoom(9, 3, 1.6));

	FGChasePackReport wreck = MakePackReport(farBehind - 3000.0f, 380.0f, 0.0f);
	wreck.bObstacle = true;
	pack.Report(4, wreck, profile, 1.6, testMaxAttackers, testMaxFlankers);
	TestTrue(TEXT("A wreck does not take up a place in the chase"), pack.HasRoom(9, 2, 1.6));

	// A car still parked on the road is known to the pack, but only as something in the way.
	FGChasePack parking;
	FGChasePackReport parked = MakePackReport(2000.0f, 50.0f, 0.0f);
	parked.bObstacle = true;
	parking.Report(1, MakePackReport(farBehind, 380.0f), profile, 0.0, testMaxAttackers, testMaxFlankers);
	parking.Report(7, parked, profile, 0.0, testMaxAttackers, testMaxFlankers);
	TestTrue(TEXT("A parked car has to wait for room like any other"), !parking.HasRoom(7, 1, 0.0));
	TestTrue(TEXT("...and gets it when the chase is not full"), parking.HasRoom(7, 2, 0.0));
	TestTrue(TEXT("...without counting as a chasing car itself"), parking.HasRoom(9, 2, 0.0));
	TestEqual(TEXT("Once it wakes up it joins the shorter column"),
		parking.Report(7, MakePackReport(2000.0f, 50.0f, 0.0f), profile, 0.0, testMaxAttackers, testMaxFlankers).lane, -1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChasePackTurnsTest, "WhosDriving.AI.Chase.PackTurns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChasePackTurnsTest::RunTest(const FString& parameters)
{
	// Right column: cars 0, 2 and 4, front to back. Left column: cars 1 and 3.
	FGChasePackTestChase chase;
	const FGChaseProfile& profile = chase.profile;
	const float front = profile.HoldLead;
	const float second = profile.HoldLead - profile.RowSpacing;
	const float third = profile.HoldLead - profile.RowSpacing * 2.0f;
	const float lane = profile.LaneSpacing;
	const float beside = profile.SideClearance;
	const float outside = profile.SideClearance + profile.LaneSpacing;
	TArray<FGChasePackTestCar>& cars = chase.cars;

	cars.SetNum(5);
	chase.Place(0, front, lane);
	chase.Place(1, front, -lane);
	chase.Place(2, second, lane);
	chase.Place(3, second, -lane);
	chase.Place(4, third, lane);
	chase.Report();

	TestEqual(TEXT("The front car of the right column gets the player car's right side"), cars[0].slot.flankSide, 1.0f);
	TestEqual(TEXT("The front car of the left column gets its left side"), cars[1].slot.flankSide, -1.0f);
	TestTrue(TEXT("The cars behind them wait"), cars[2].slot.flankSide == 0.0f && cars[3].slot.flankSide == 0.0f && cars[4].slot.flankSide == 0.0f);
	TestTrue(TEXT("...and move up a row"), cars[2].slot.row == 0 && cars[3].slot.row == 0 && cars[4].slot.row == 1);
	TestTrue(TEXT("A car on its turn knows that others are waiting"), cars[0].slot.bReliefWaiting && cars[1].slot.bReliefWaiting);
	TestTrue(TEXT("The cars beside the player car may ram it"), cars[0].slot.bHasAttackSlot && cars[1].slot.bHasAttackSlot);

	// Everybody is where the pack wants them.
	chase.Place(0, profile.FlankLead, beside);
	chase.Place(1, profile.FlankLead, -beside);
	chase.Place(2, front, lane);
	chase.Place(3, front, -lane);
	chase.Place(4, second, lane);
	chase.Advance();
	TestTrue(TEXT("A turn is kept for as long as its car stays beside the player car"), cars[0].slot.flankSide == 1.0f && cars[1].slot.flankSide == -1.0f);

	// Car 0 has had its turn and starts for the back.
	chase.Place(0, profile.FlankLead, beside, true);
	chase.Advance();
	TestEqual(TEXT("A car that falls back gives its side up"), cars[0].slot.flankSide, 0.0f);
	TestEqual(TEXT("...to the car that waited behind it"), cars[2].slot.flankSide, 1.0f);
	TestTrue(TEXT("...and is sent to the back of its own column"), cars[0].slot.lane == 1 && cars[0].slot.row == 1);
	TestTrue(TEXT("The car behind the new one moves up to the front"), cars[4].slot.row == 0 && cars[4].slot.flankSide == 0.0f);

	// Car 0 drops down the outside and moves in behind car 4.
	chase.Place(0, second, outside, true);
	chase.Place(2, profile.FlankLead, beside);
	chase.Place(4, front, lane);
	chase.Advance();
	chase.Place(0, second, lane);
	chase.Advance();
	TestTrue(TEXT("Back in its column, the car queues behind the one that moved up"), cars[0].slot.row == 1 && cars[0].slot.flankSide == 0.0f);

	// Car 2 falls back: the turn goes to the car that has waited longest.
	chase.Place(2, profile.FlankLead, beside, true);
	chase.Advance();
	TestEqual(TEXT("The next turn goes to the front car of the column"), cars[4].slot.flankSide, 1.0f);
	TestTrue(TEXT("...and the car behind it moves up and waits"), cars[0].slot.row == 0 && cars[0].slot.flankSide == 0.0f);

	// Car 4 is shot up at once and leaves; car 0 is at the front, but has only just come back.
	chase.Place(0, front, lane);
	chase.Place(2, second, outside, true);
	chase.Place(4, profile.FlankLead, beside, true);
	chase.Advance();
	TestEqual(TEXT("A car that has just come back rests before its next turn"), cars[0].slot.flankSide, 0.0f);
	for (int32 step = 0; step < 3; ++step)
	{
		chase.Advance();
	}

	TestEqual(TEXT("...and goes again once it has rested"), cars[0].slot.flankSide, 1.0f);

	// A car that loses touch with the player car loses its turn.
	chase.Place(1, -4000.0f, -beside);
	chase.Advance();
	TestEqual(TEXT("A car left far behind gives its side up"), cars[1].slot.flankSide, 0.0f);
	TestEqual(TEXT("...to the car that kept up"), cars[3].slot.flankSide, -1.0f);

	// With the limit at one car, only one side is taken at a time.
	FGChasePackTestChase single;
	single.maxFlankers = 1;
	single.cars.SetNum(2);
	single.Place(0, front, lane);
	single.Place(1, front, -lane);
	single.Report();
	TestTrue(TEXT("With one turn at a time only one car goes"), single.cars[0].slot.flankSide == 1.0f && single.cars[1].slot.flankSide == 0.0f);
	single.Place(0, profile.FlankLead, beside, true);
	single.Advance();
	TestTrue(TEXT("...and the next turn goes to the other side"), single.cars[0].slot.flankSide == 0.0f && single.cars[1].slot.flankSide == -1.0f);

	// With the limit at zero nobody leaves the columns.
	FGChasePackTestChase none;
	none.maxFlankers = 0;
	none.cars.SetNum(2);
	none.Place(0, front, lane);
	none.Place(1, front, -lane);
	none.Report();
	TestTrue(TEXT("With no turns allowed everybody stays in the columns"), none.cars[0].slot.flankSide == 0.0f && none.cars[1].slot.flankSide == 0.0f);
	TestTrue(TEXT("...from where the front cars may still ram"), none.cars[0].slot.bHasAttackSlot && none.cars[1].slot.bHasAttackSlot);

	// A car that only rams from behind never leaves its column.
	FGChasePack shunters;
	FGChasePackReport shunter = MakePackReport(front, lane);
	shunter.bTakesTurns = false;
	shunters.Report(1, shunter, profile, 0.0, testMaxAttackers, testMaxFlankers);
	const FGChasePackSlot shunterSlot = shunters.Report(1, shunter, profile, 0.0, testMaxAttackers, testMaxFlankers);
	TestTrue(TEXT("A car that does not take turns stays at the front of its column"), shunterSlot.flankSide == 0.0f && shunterSlot.row == 0);
	TestTrue(TEXT("...from where it may ram"), shunterSlot.bHasAttackSlot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChasePackTrafficTest, "WhosDriving.AI.Chase.PackTraffic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChasePackTrafficTest::RunTest(const FString& parameters)
{
	const FGChaseProfile profile;
	const float chaseSpeed = 3000.0f;
	const float leftEdge = -profile.MaxLaneOffset;
	const float rightEdge = profile.MaxLaneOffset;
	FGChasePack pack;

	const auto report = [&pack, &profile](uint32 car, const FGChasePackReport& carReport, int32 maxAttackers = testMaxAttackers)
	{
		return pack.Report(car, carReport, profile, 0.0, maxAttackers, 0);
	};

	// Two columns far behind the player car; the front car of the right one is slow. Nobody takes a turn here.
	report(1, MakePackReport(-3000.0f, 380.0f, 2500.0f));
	report(2, MakePackReport(-3000.0f, -380.0f));
	report(3, MakePackReport(-3800.0f, 380.0f));
	report(4, MakePackReport(-3050.0f, 0.0f));

	// Sideways: a car beside is not driven into, a free side stays free.
	TestTrue(TEXT("A car does not move into the car beside it"), pack.LimitSideways(4, 380.0f, profile) < 380.0f - profile.ContactWidth);
	TestEqual(TEXT("A car in the next row is free to change lane behind the others"), pack.LimitSideways(3, -380.0f, profile), -380.0f);
	TestEqual(TEXT("A car may always move away from its neighbour"), pack.LimitSideways(1, 900.0f, profile), 900.0f);

	// A neighbour that has slid right up against this car.
	report(4, MakePackReport(-3050.0f, 200.0f));
	TestEqual(TEXT("A car holds its line when a neighbour slides into it, without backing away"), pack.LimitSideways(1, 300.0f, profile), 380.0f);
	TestEqual(TEXT("...and is still free to move away"), pack.LimitSideways(1, 700.0f, profile), 700.0f);
	report(4, MakePackReport(-3050.0f, 0.0f));

	// Along the road: only a slower car ahead in the same lane holds a car back.
	TestTrue(TEXT("A car slows for a slower car ahead in its lane"), pack.GetFollowingSpeedLimit(3) < chaseSpeed);
	TestTrue(TEXT("...but not below that car's own speed while the gap is there"), pack.GetFollowingSpeedLimit(3) >= 2500.0f);
	TestEqual(TEXT("The front car has a free road"), pack.GetFollowingSpeedLimit(1), MAX_flt);
	TestEqual(TEXT("A car in another lane is not followed"), pack.GetFollowingSpeedLimit(2), MAX_flt);
	TestEqual(TEXT("A car a little slower than the chase is followed, not passed"),
		pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile).across, 380.0f);

	// A wreck in the lane ahead.
	FGChasePackReport wreck = MakePackReport(-3000.0f, 380.0f, 500.0f);
	wreck.bObstacle = true;
	report(1, wreck);
	TestEqual(TEXT("A wreck is not queued behind"), pack.GetFollowingSpeedLimit(3), MAX_flt);

	report(3, MakePackReport(-5000.0f, 380.0f));
	TestTrue(TEXT("A wreck right ahead is passed on the side that has road"),
		pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, 500.0f, profile).across < 380.0f - profile.ContactWidth);
	report(3, MakePackReport(-5000.0f, 500.0f));
	const FGChaseDodge aroundWreck = pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile);
	TestTrue(TEXT("...or on the side the car is on already"), aroundWreck.across > 380.0f + profile.ContactWidth);
	TestTrue(TEXT("...and the car knows how far it has to move over, how far off the wreck is and how fast it goes"),
		aroundWreck.sideways > 0.0f && aroundWreck.sideways < profile.ContactWidth + 200.0f
		&& FMath::IsNearlyEqual(aroundWreck.ahead, 2000.0f) && FMath::IsNearlyEqual(aroundWreck.speed, 500.0f));
	TestTrue(TEXT("A car busy hitting the player car still goes around a wreck"),
		pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile, true).across > 380.0f + profile.ContactWidth);
	report(3, MakePackReport(-5000.0f, 380.0f + profile.ContactWidth + 250.0f));
	TestEqual(TEXT("A car that is clear of the wreck already has nowhere to move"),
		pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile).sideways, 0.0f);
	report(2, MakePackReport(-5000.0f, -380.0f));
	TestEqual(TEXT("A wreck in another lane changes nothing"), pack.SteerAround(2, -380.0f, chaseSpeed, leftEdge, rightEdge, profile).across, -380.0f);
	report(3, MakePackReport(-13000.0f, 380.0f));
	TestEqual(TEXT("...nor does one that is still far ahead"), pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile).across, 380.0f);

	// A car much slower than the chase in the lane ahead.
	report(1, MakePackReport(-3000.0f, 380.0f, 1500.0f));
	report(3, MakePackReport(-5000.0f, 380.0f));
	TestTrue(TEXT("A car much slower than the chase is passed"),
		FMath::Abs(pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile).across - 380.0f) > profile.ContactWidth);
	TestEqual(TEXT("...but not by a car busy hitting the player car"),
		pack.SteerAround(3, 380.0f, chaseSpeed, leftEdge, rightEdge, profile, true).across, 380.0f);

	// Three parked cars standing at an angle, side by side: together they close the right half of the road.
	FGChasePack roadblock;
	for (const uint32 parkedCar : { 11u, 12u, 13u })
	{
		FGChasePackReport parked = MakePackReport(2000.0f, 590.0f + static_cast<float>(parkedCar - 11) * 650.0f, 0.0f);
		parked.bObstacle = true;
		parked.width = 510.0f;
		roadblock.Report(parkedCar, parked, profile, 0.0, testMaxAttackers, 0);
	}

	roadblock.Report(1, MakePackReport(-1000.0f, 1100.0f), profile, 0.0, testMaxAttackers, 0);
	const float roadblockLeft = 590.0f - (510.0f + profile.ContactWidth) * 0.5f;
	const FGChaseDodge around = roadblock.SteerAround(1, 1100.0f, chaseSpeed, leftEdge, rightEdge, profile);
	TestTrue(TEXT("A car goes around a row of parked cars, not for a gap between them that it does not fit"), around.across < roadblockLeft);
	TestTrue(TEXT("...and has the whole way to its end to move over"), around.sideways > 1100.0f - roadblockLeft);
	roadblock.Report(2, MakePackReport(-1000.0f, -900.0f), profile, 0.0, testMaxAttackers, 0);
	TestEqual(TEXT("...and a car that is clear of them keeps its line"), roadblock.SteerAround(2, -900.0f, chaseSpeed, leftEdge, rightEdge, profile).across, -900.0f);
	const FGChaseDodge behindThem = roadblock.SteerAround(2, 1100.0f, chaseSpeed, leftEdge, rightEdge, profile);
	TestTrue(TEXT("...and waits on its side of them for a place behind them"), behindThem.across < roadblockLeft && behindThem.sideways == 0.0f);

	// The same row with the rest of the road closed too.
	TestTrue(TEXT("A car with no way around has the whole road to cross, which stops it"),
		roadblock.SteerAround(1, 1100.0f, chaseSpeed, 300.0f, rightEdge, profile).sideways >= rightEdge - 300.0f);

	// A car that drives outside the edge it was told about, beside the row.
	roadblock.Report(3, MakePackReport(-1000.0f, 2600.0f), profile, 0.0, testMaxAttackers, 0);
	const FGChaseDodge outside = roadblock.SteerAround(3, 1100.0f, chaseSpeed, leftEdge, rightEdge, profile);
	TestTrue(TEXT("A car outside the road edge passes the row where it is, since there is road there"),
		outside.across > 1890.0f + (510.0f + profile.ContactWidth) * 0.5f && outside.sideways == 0.0f);

	// Which hits are open to whom.
	FGChasePack close;
	const auto reportClose = [&close, &profile](uint32 car, const FGChasePackReport& carReport, int32 maxAttackers = testMaxAttackers)
	{
		return close.Report(car, carReport, profile, 0.0, maxAttackers, 0);
	};

	reportClose(1, MakePackReport(profile.HoldLead, 380.0f));
	reportClose(2, MakePackReport(profile.HoldLead, -380.0f));
	reportClose(3, MakePackReport(profile.HoldLead - profile.RowSpacing, 380.0f));

	FGChasePackSlot rightFront = reportClose(1, MakePackReport(profile.HoldLead, 380.0f));
	FGChasePackSlot leftFront = reportClose(2, MakePackReport(profile.HoldLead, -380.0f));
	FGChasePackSlot rightBack = reportClose(3, MakePackReport(profile.HoldLead - profile.RowSpacing, 380.0f));
	TestTrue(TEXT("The gap between the columns is open for a hit from behind"), !rightFront.bRearBlocked && !leftFront.bRearBlocked);
	TestTrue(TEXT("The front cars may ram"), rightFront.bHasAttackSlot && leftFront.bHasAttackSlot);
	TestTrue(TEXT("...the car behind them waits"), !rightBack.bHasAttackSlot);
	TestTrue(TEXT("A car has its own side of the player car free"), !rightFront.bRightBlocked && !leftFront.bLeftBlocked);
	TestTrue(TEXT("...while the car behind has the front car in its way"), rightBack.bRightBlocked);

	// The front car of the left column decides to hit from behind and has not left its column yet.
	FGChasePackReport startingAttack = MakePackReport(profile.HoldLead, -380.0f);
	startingAttack.bAttacking = true;
	reportClose(2, startingAttack);
	TestTrue(TEXT("The gap behind the player car takes one car at a time"), reportClose(1, MakePackReport(profile.HoldLead, 380.0f)).bRearBlocked);
	TestTrue(TEXT("...and the car that goes for it is not in its own way"), !reportClose(2, startingAttack).bRearBlocked);

	// That car is lining up behind the player car.
	FGChasePackReport attacking = MakePackReport(-1100.0f, 0.0f);
	attacking.bAttacking = true;
	reportClose(2, attacking, 1);
	rightFront = reportClose(1, MakePackReport(profile.HoldLead, 380.0f), 1);
	TestTrue(TEXT("With the only slot taken by an attacking car nobody else attacks"), !rightFront.bHasAttackSlot);
	TestTrue(TEXT("...while the attacker keeps its slot"), reportClose(2, attacking, 1).bHasAttackSlot);
	rightBack = reportClose(3, MakePackReport(-1800.0f, 380.0f), 1);
	TestTrue(TEXT("A car behind the attacker has it in the way of its own hit"), rightBack.bRearBlocked);

	TestTrue(TEXT("A place among the cars is not free"), !close.IsSpotFree(9, -1000.0f, 100.0f, 700.0f));
	TestTrue(TEXT("...a place far behind them is"), close.IsSpotFree(9, -7000.0f, 0.0f, 700.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChasePackBlockTest, "WhosDriving.AI.Chase.PackBlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChasePackBlockTest::RunTest(const FString& parameters)
{
	// A car on each side of the player car and one waiting behind each: cars 0 and 2 on the right, 1 and 3 on the left.
	FGChasePackTestChase chase;
	chase.maxBlockers = 1;
	const FGChaseProfile& profile = chase.profile;
	const float front = profile.HoldLead;
	const float second = profile.HoldLead - profile.RowSpacing;
	const float lane = profile.LaneSpacing;
	const float beside = profile.SideClearance;
	const float outside = profile.SideClearance + profile.LaneSpacing;
	TArray<FGChasePackTestCar>& cars = chase.cars;

	cars.SetNum(4);
	chase.Place(0, front, lane);
	chase.Place(1, front, -lane);
	chase.Place(2, second, lane);
	chase.Place(3, second, -lane);
	chase.Report();
	chase.Place(0, profile.FlankLead, beside);
	chase.Place(1, profile.FlankLead, -beside);
	chase.Place(2, front, lane);
	chase.Place(3, front, -lane);
	chase.Advance();
	TestTrue(TEXT("Nobody is sent ahead of the player car unasked"),
		!cars[0].slot.bBlocks && !cars[1].slot.bBlocks && !cars[2].slot.bBlocks && !cars[3].slot.bBlocks);

	// Both cars beside the player car have had their time there.
	cars[0].bWantsBlock = true;
	cars[1].bWantsBlock = true;
	chase.Advance();
	TestTrue(TEXT("A car that has had its time beside the player car gets the place ahead of it, one car at a time"),
		cars[0].slot.bBlocks != cars[1].slot.bBlocks);

	const int32 blocker = cars[0].slot.bBlocks ? 0 : 1;
	const int32 flanker = 1 - blocker;
	const int32 relief = blocker + 2;
	const float blockerSide = blocker == 0 ? 1.0f : -1.0f;
	TestEqual(TEXT("...and gives its side up"), cars[blocker].slot.flankSide, 0.0f);
	TestEqual(TEXT("...to the car that waited behind it"), cars[relief].slot.flankSide, blockerSide);
	TestEqual(TEXT("The other car stays beside the player car"), cars[flanker].slot.flankSide, -blockerSide);

	// The car is in its place ahead, the next one beside the player car.
	chase.Place(blocker, profile.BlockLead, 0.0f);
	chase.Place(relief, profile.FlankLead, blockerSide * beside);
	chase.Advance();
	TestTrue(TEXT("The car in front keeps its place"), cars[blocker].slot.bBlocks && cars[blocker].slot.row == 0);
	TestTrue(TEXT("...from where it may lean on the player car"), cars[blocker].slot.bHasAttackSlot);
	TestTrue(TEXT("...while nobody else is sent there"), !cars[flanker].slot.bBlocks && !cars[relief].slot.bBlocks);

	// Its time is up: it starts for the back of the pack.
	chase.Place(blocker, profile.BlockLead, blockerSide * outside, true);
	chase.Advance();
	TestFalse(TEXT("A car that falls back gives the place ahead up"), cars[blocker].slot.bBlocks);
	TestTrue(TEXT("...to the next car that has had its time beside the player car"), cars[flanker].slot.bBlocks);

	// A car that gets clean away from the player car.
	chase.Place(flanker, profile.EngageRangeAhead + 500.0f, 0.0f);
	cars[flanker].bWantsBlock = false;
	chase.Advance();
	TestFalse(TEXT("A car that has left the player car far behind loses the place"), cars[flanker].slot.bBlocks);

	// Two cars are ahead of the player car already, a third is beside it and has had its time there.
	FGChasePackTestChase ahead;
	ahead.cars.SetNum(3);
	ahead.Place(0, front, lane);
	ahead.Place(1, 2500.0f, -lane);
	ahead.Place(2, 1800.0f, lane);
	ahead.Report();
	ahead.Place(0, profile.FlankLead, beside);
	ahead.cars[0].bWantsBlock = true;
	ahead.Advance();
	TestTrue(TEXT("With no car allowed in front nobody is sent there"),
		!ahead.cars[0].slot.bBlocks && !ahead.cars[1].slot.bBlocks && !ahead.cars[2].slot.bBlocks);
	TestEqual(TEXT("...and the car beside the player car keeps its side"), ahead.cars[0].slot.flankSide, 1.0f);

	ahead.maxBlockers = 1;
	ahead.Advance();
	TestTrue(TEXT("Of the cars ahead of the player car the nearest takes the place in front"),
		ahead.cars[2].slot.bBlocks && !ahead.cars[1].slot.bBlocks);
	TestTrue(TEXT("...before a car that would have to pass the player car for it"),
		!ahead.cars[0].slot.bBlocks && ahead.cars[0].slot.flankSide == 1.0f);

	ahead.maxBlockers = 2;
	ahead.Advance();
	TestTrue(TEXT("With two cars allowed in front the second queues ahead of the first"),
		ahead.cars[1].slot.bBlocks && ahead.cars[1].slot.row == 1 && ahead.cars[2].slot.row == 0);
	TestTrue(TEXT("...and only the first may lean on the player car"), ahead.cars[2].slot.bHasAttackSlot && !ahead.cars[1].slot.bHasAttackSlot);
	return true;
}

#endif
