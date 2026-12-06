#include "AI/GCarPursuit.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarPursuitTest, "WhosDriving.AI.Pursuit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarPursuitTest::RunTest(const FString& Parameters)
{
	using EPhase = FGCarPursuit::EPhase;
	FGCarPursuit Driver;
	FGCarPursuitSettings Settings;
	FGPursuitFrame Frame;
	Frame.PlayerSpeed = 2300.f;
	auto Step = [&](float Gap, float Time = 0.1f)
	{
		Frame.Gap = Gap;
		return Driver.Update(Frame, Settings, Time);
	};

	TestEqual(TEXT("Loop seam behind"), FGCarPursuit::RoadGap(9900, 200, 10000, true), 300.f);
	TestEqual(TEXT("Loop seam ahead"), FGCarPursuit::RoadGap(200, 9900, 10000, true), -300.f);
	TestEqual(TEXT("Open road"), FGCarPursuit::RoadGap(9900, 200, 10000, false), -9700.f);
	FGCarPursuit Left;
	FGCarPursuit Right;
	TestTrue(TEXT("Opposite spawns use separate approaches"),
		Left.Update({3500.f, 2500.f, 0.f, -750.f, false}, Settings, 0.1f).Offset < 0.f
		&& Right.Update({3500.f, 2500.f, 0.f, 750.f, false}, Settings, 0.1f).Offset > 0.f);
	TestEqual(TEXT("Wait for player"), Step(-9000).Speed, 0.f);
	TestTrue(TEXT("Yield when ahead"), Step(-800).Speed < Frame.PlayerSpeed);
	TestEqual(TEXT("Match pace"), Step(Settings.FollowDistance).Speed, Frame.PlayerSpeed);
	TestEqual(TEXT("Catch up within budget"), Step(6000).Speed, Frame.PlayerSpeed + Settings.CatchUpSpeed);
	Frame.PlayerSpeed = 0.f;
	TestEqual(TEXT("Stop behind stationary car"), Step(850).Speed, 0.f);
	Frame.PlayerSpeed = 2300.f;
	Step(1150, 1.f);
	TestTrue(TEXT("Unsafe road prevents attack"), Driver.GetPhase() == EPhase::Follow);
	Frame.bCanAttack = true;
	TestTrue(TEXT("Rear ram closes gap"), Step(1100).Speed > Frame.PlayerSpeed && Driver.GetPhase() == EPhase::Ram);
	TestTrue(TEXT("Back off after contact range"), Step(555, 0.5f).Speed < Frame.PlayerSpeed && Driver.GetPhase() == EPhase::Recover);
	Step(1150, Settings.RamCooldown - 0.1f);
	TestTrue(TEXT("Cooldown blocks repeat"), Driver.GetPhase() == EPhase::Recover);
	Step(1150, 0.2f);
	TestTrue(TEXT("Alternate to flank"), Step(1150, 0.8f).Offset > 250.f && Driver.GetPhase() == EPhase::Flank);
	Frame.CarOffset = 310.f;
	TestTrue(TEXT("Turn across when alongside"), Step(130).Offset < 0.f && Driver.GetPhase() == EPhase::Ram);
	Step(130, 1.2f);
	TestTrue(TEXT("Miss times out"), Driver.GetPhase() == EPhase::Recover);

	Settings.RamPattern = EGRamPattern::None;
	Step(1150, 10.f);
	Step(1150, 2.f);
	TestTrue(TEXT("Follow-only profile"), Driver.GetPhase() == EPhase::Follow);
	// A paced target slows down (e.g. damaged engine), then accelerates again.
	float Gap = 6500.f;
	for (const float Speed : {2600.f, 1200.f, 3000.f})
	{
		Frame.PlayerSpeed = Speed;
		for (int32 Tick = 0; Tick < 600; ++Tick)
		{
			const float Command = Step(Gap, 1.f / 60.f).Speed;
			Gap += (Speed - Command) / 60.f;
		}
		TestTrue(TEXT("Gap converges at each pace"), FMath::Abs(Gap - Settings.FollowDistance) < 15.f);
	}
	Settings.RamPattern = EGRamPattern::Side;
	Frame.PlayerOffset = Settings.MaxLaneOffset;
	TestTrue(TEXT("Pass on inside at edge"), Step(1150).Offset < Frame.PlayerOffset && Driver.GetPhase() == EPhase::Flank);
	Frame.PlayerSpeed = 0.f;
	Step(900);
	TestTrue(TEXT("Abort if target stops"), Driver.GetPhase() == EPhase::Recover);
	return true;
}
#endif
