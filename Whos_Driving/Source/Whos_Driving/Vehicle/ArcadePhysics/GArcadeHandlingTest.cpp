#include "GArcadeHandling.h"
#include "GArcadeVehicleSettings.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#if WITH_EDITOR
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GArcadeVehicleComponent.h"
#include "GArcadeVehicleTuning.h"
#include "GPlayerCar.h"
#include "InputAction.h"
#include "InputMappingContext.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGArcadePlayerSetupTest, "WhosDriving.Vehicle.Handling.PlayerSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGArcadePlayerSetupTest::RunTest(const FString& parameters)
{
	auto* car = Cast<UBlueprintGeneratedClass>(LoadClass<AGPlayerCar>(nullptr,
		TEXT("/Game/Blueprints/Vehicle/BP_GPlayerCar.BP_GPlayerCar_C")));
	const auto* mapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/Vehicle/IMC_Vehicle.IMC_Vehicle"));
	if (!car || !car->SimpleConstructionScript || !mapping)
	{
		AddError(TEXT("Missing player car or vehicle mapping context"));
		return false;
	}
	const auto* property = FindFProperty<FObjectProperty>(car, TEXT("handbrakeAction"));
	const UObject* handbrake = property ? property->GetObjectPropertyValue_InContainer(car->GetDefaultObject()) : nullptr;
	TestTrue(TEXT("Left Shift triggers the player car's handbrake action"), handbrake && mapping->GetMappings().ContainsByPredicate(
		[handbrake](const FEnhancedActionKeyMapping& key) { return key.Action.Get() == handbrake && key.Key == EKeys::LeftShift; }));
	for (USCS_Node* node : car->SimpleConstructionScript->GetAllNodes())
	{
		const auto* vehicle = Cast<UGArcadeVehicleComponent>(node->GetActualComponentTemplate(car));
		if (vehicle && vehicle->UsesPlayerCarControls())
		{
			TestEqual(TEXT("Player wheel count"), vehicle->GetWheelSetups().Num(), 4);
			const auto& tuning = vehicle->GetTuningData();
			TestTrue(TEXT("Drift enabled for the player"), tuning.Drift.bEnableHandbrakeDrift && tuning.Handling.DriftAngle > 0);
			return true;
		}
	}
	AddError(TEXT("No player-controlled arcade component on BP_GPlayerCar"));
	return false;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGBrokenEngineTest, "WhosDriving.Vehicle.Handling.DestroyedEngine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGBrokenEngineTest::RunTest(const FString& parameters)
{
	FGArcadeHandling handling;
	FGArcadeHandlingInput input;
	input.drive = 1.f;
	input.velocity.X = 50.f;
	input.damagedSpeedLimitKmh = 5.f;
	constexpr float dt = 1.f / 60.f;
	for (int32 i = 0; i < 720; ++i)
	{
		input.velocity += handling.Update(input, {}, {}, dt).acceleration * dt;
	}
	TestTrue(TEXT("Throttle held from 180 km/h settles at cap"), FMath::IsNearlyEqual(input.velocity.X * 3.6, 5., .01));
	input.damagedSpeedLimitKmh = 0.f;
	TestTrue(TEXT("Zero cap still slows the car"), handling.Update(input, {}, {}, dt).acceleration.X < 0.);
	input.damagedSpeedLimitKmh = MAX_flt;
	TestTrue(TEXT("Repair restores drive"), handling.Update(input, {}, {}, dt).acceleration.X > 0.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGArcadeHandlingTest, "WhosDriving.Vehicle.Handling.TurnAndDrift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGArcadeHandlingTest::RunTest(const FString& parameters)
{
	const FGArcadeHandlingSettings settings;
	const FGArcadeDriftSettings drift;
	for (const int32 fps : {30, 60, 120})
	{
		const float dt = 1.0f / fps;
		FGArcadeHandling handling;
		FGArcadeHandlingInput input;
		input.velocity.X = 40.0;
		input.steering = 1.0f;
		const auto advance = [&]()
		{
			const auto output = handling.Update(input, settings, drift, dt);
			input.yawRate += (output.yawAcceleration - 0.3f * input.yawRate) * dt;
			input.velocity = (input.velocity + output.acceleration * dt).GetRotated(-FMath::RadiansToDegrees(input.yawRate * dt));
		};
		for (int32 i = 0; i < fps; ++i)
		{
			advance();
		}
		TestTrue(TEXT("Fast full-lock turn follows the nose"), input.yawRate > 0.5f && FMath::Abs(input.velocity.Y) < 0.3);
		TestFalse(TEXT("Steering alone never initiates a drift"), handling.IsDrifting());
		input.brake = 1.0f;
		advance();
		TestFalse(TEXT("Service brake stays predictable in a bend"), handling.IsDrifting());
		input.brake = 0.0f;
		input.bHandbrake = true;
		for (int32 i = 0; i < fps; ++i)
		{
			advance();
		}
		const double angle = FMath::RadiansToDegrees(FMath::Atan2(-input.velocity.Y, input.velocity.X));
		AddInfo(FString::Printf(TEXT("%d Hz: drift angle %.1f degrees, speed %.1f km/h"), fps, angle, input.velocity.Size() * 3.6));
		TestTrue(TEXT("Handbrake reaches a controlled angle without spinning"), handling.IsDrifting() && angle > 22 && angle < 30);
		TestTrue(TEXT("Drift preserves momentum without free acceleration"), input.velocity.Size() > 33 && input.velocity.Size() <= 40);
		input.bHandbrake = false;
		input.steering = 0.0f;
		for (int32 i = 0; i < fps; ++i)
		{
			advance();
		}
		TestTrue(TEXT("Release straightens without counter-steer"), !handling.IsDrifting()
			&& FMath::Abs(input.velocity.Y) < 0.3 && FMath::Abs(input.yawRate) < 0.05f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGArcadeHandlingModifiersTest, "WhosDriving.Vehicle.Handling.Modifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGArcadeHandlingModifiersTest::RunTest(const FString& parameters)
{
	const FGArcadeHandlingSettings settings;
	const FGArcadeDriftSettings drift;
	FGArcadeHandling handling;
	FGArcadeHandlingInput input;
	const auto step = [&]() { return handling.Update(input, settings, drift, 1.0f / 60.0f); };
	input.drive = 1.0f;
	const double base = step().acceleration.X;
	input.torqueScale = 1.1f;
	TestTrue(TEXT("Acceleration upgrade increases launch thrust"), base > 0 && step().acceleration.X > base);
	input.velocity.X = 57.0;
	TestTrue(TEXT("No thrust above the base speed cap"), step().acceleration.X <= 0);
	input.speedScale = 1.1f;
	TestTrue(TEXT("Speed upgrade raises the cap"), step().acceleration.X > 0);
	input.torqueScale = 0.0f;
	TestTrue(TEXT("Engine cut prevents acceleration"), step().acceleration.X <= 0);
	input.torqueScale = 1.0f;
	input.velocity.X = -5.0;
	input.steering = 1.0f;
	input.bReverse = true;
	TestTrue(TEXT("Reverse flips yaw and thrust"), step().yawAcceleration < 0 && step().acceleration.X < 0);
	input.bHandbrake = true;
	step();
	TestFalse(TEXT("No reverse drift"), handling.IsDrifting());
	input.bHandbrake = false;
	input.bReverse = false;
	input.velocity.X = 20.0;
	const auto intact = step();
	input.grip = input.driveShare = 0.6f;
	const auto damaged = step();
	TestTrue(TEXT("Wheel damage reduces cornering and drive"), damaged.yawAcceleration < intact.yawAcceleration
		&& damaged.acceleration.X < intact.acceleration.X);
	input.grip = 0.0f;
	const auto air = step();
	TestTrue(TEXT("No road control in the air"), air.acceleration.IsZero() && air.yawAcceleration == 0.0f);
	return true;
}
#endif
