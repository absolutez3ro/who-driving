#include "AI/Chase/GChaseTrail.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGChaseTrailTest, "WhosDriving.AI.Chase.Trail",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGChaseTrailTest::RunTest(const FString& parameters)
{
	const float roadLength = 100000.0f;
	const float frameAdvance = 50.0f;

	FGChaseTrail trail;
	TestTrue(TEXT("An empty trail knows nothing"), trail.GetSpeedAt(500.0f, roadLength, false) < 0.0f);

	// The player car brakes from 60 to 30 m/s over 150 m of road and holds 30 m/s for another 150 m.
	for (float distance = 1000.0f; distance <= 31000.0f; distance += frameAdvance)
	{
		const float speed = FMath::GetMappedRangeValueClamped(FVector2f(1000.0f, 16000.0f), FVector2f(6000.0f, 3000.0f), distance);

		// Every chasing car reports the player car once a frame.
		trail.Record(distance, speed, roadLength, false);
		trail.Record(distance, speed, roadLength, false);
	}

	TestTrue(TEXT("Remembers the speed where the trail began"), FMath::Abs(trail.GetSpeedAt(1000.0f, roadLength, false) - 6000.0f) < 50.0f);
	TestTrue(TEXT("...half way through the braking"), FMath::Abs(trail.GetSpeedAt(8500.0f, roadLength, false) - 4500.0f) < 50.0f);
	TestTrue(TEXT("...and after it"), FMath::Abs(trail.GetSpeedAt(20000.0f, roadLength, false) - 3000.0f) < 1.0f);
	TestTrue(TEXT("Right behind the player car it is the speed the player car has now"),
		FMath::Abs(trail.GetSpeedAt(30990.0f, roadLength, false) - 3000.0f) < 1.0f);
	TestTrue(TEXT("Knows nothing about the road ahead of the player car"), trail.GetSpeedAt(31500.0f, roadLength, false) < 0.0f);
	TestTrue(TEXT("...or about the road before the trail began"), trail.GetSpeedAt(500.0f, roadLength, false) < 0.0f);

	// A long drive.
	for (float distance = 31000.0f; distance <= 90000.0f; distance += frameAdvance)
	{
		trail.Record(distance, 3000.0f, roadLength, false);
	}

	TestTrue(TEXT("Forgets the road far behind"), trail.GetSpeedAt(20000.0f, roadLength, false) < 0.0f);
	TestTrue(TEXT("...and keeps the road right behind"), trail.GetSpeedAt(80000.0f, roadLength, false) > 0.0f);
	TestTrue(TEXT("...in a bounded number of samples"), trail.Num() < 200);

	// The player car is put back on the road somewhere else.
	trail.Record(5000.0f, 1000.0f, roadLength, false);
	TestTrue(TEXT("A jump along the road starts the trail anew"), trail.GetSpeedAt(80000.0f, roadLength, false) < 0.0f && trail.Num() == 1);
	TestTrue(TEXT("...from where the player car is now"), FMath::Abs(trail.GetSpeedAt(5000.0f, roadLength, false) - 1000.0f) < 1.0f);

	// A closed loop, across the seam.
	const float loopLength = 10000.0f;
	FGChaseTrail loop;
	for (float travelled = 0.0f; travelled <= 1500.0f; travelled += frameAdvance)
	{
		loop.Record(FMath::Fmod(9000.0f + travelled, loopLength), 2000.0f + travelled, loopLength, true);
	}

	TestTrue(TEXT("On a loop the trail runs across the seam"), FMath::Abs(loop.GetSpeedAt(9500.0f, loopLength, true) - 2500.0f) < 50.0f);
	TestTrue(TEXT("...and stops at the player car"), loop.GetSpeedAt(1000.0f, loopLength, true) < 0.0f);
	return true;
}

#endif
