#include "GCommonEnemyDataAsset.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGEnemyShotIntervalTest, "WhosDriving.AI.Shooting.Interval",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGEnemyShotIntervalTest::RunTest(const FString& parameters)
{
	UGCommonEnemyDataAsset* data = NewObject<UGCommonEnemyDataAsset>();
	data->FireRate = 0.4f;
	TestEqual(TEXT("The fire rate of the data asset is the time between two shots"), data->GetShotInterval(), 0.4f);

	data->FireRate = 2.5f;
	TestEqual(TEXT("...a long one as well"), data->GetShotInterval(), 2.5f);

	data->FireRate = 0.0f;
	TestEqual(TEXT("An enemy whose fire rate is not set shoots once a second"), data->GetShotInterval(), 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGEnemyShotTargetWeightsTest, "WhosDriving.AI.Shooting.TargetWeights",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGEnemyShotTargetWeightsTest::RunTest(const FString& parameters)
{
	UGCommonEnemyDataAsset* data = NewObject<UGCommonEnemyDataAsset>();
	data->WheelWeight = 1.0f;
	data->DoorWeight = 2.0f;
	data->BaseHealthWeight = 3.0f;
	data->SteeringWeight = 4.0f;
	data->EngineWeight = 5.0f;
	data->ElectronicsWeight = 6.0f;

	TestEqual(TEXT("The wheels are hit by the wheel weight"), data->GetTargetWeight(EGEnemyShotTarget::Wheels), 1.0f);
	TestEqual(TEXT("The doors by the door weight"), data->GetTargetWeight(EGEnemyShotTarget::Doors), 2.0f);
	TestEqual(TEXT("The steering wheel by the steering weight"), data->GetTargetWeight(EGEnemyShotTarget::Steering), 4.0f);
	TestEqual(TEXT("The engine by the engine weight"), data->GetTargetWeight(EGEnemyShotTarget::Engine), 5.0f);
	TestEqual(TEXT("The electrics by the electronics weight"), data->GetTargetWeight(EGEnemyShotTarget::Electronics), 6.0f);
	TestEqual(TEXT("The body by the base health weight"), data->GetTargetWeight(EGEnemyShotTarget::BaseHealth), 3.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGEnemyShotRangeTest, "WhosDriving.AI.Shooting.Range",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGEnemyShotRangeTest::RunTest(const FString& parameters)
{
	UGCommonEnemyDataAsset* data = NewObject<UGCommonEnemyDataAsset>();
	data->hitRange = 1000.0f;
	TestTrue(TEXT("A target inside the hit range of the data asset can be shot at"), data->IsInHitRange(FVector::ZeroVector, FVector(900.0, 0.0, 0.0)));
	TestFalse(TEXT("...one outside it cannot"), data->IsInHitRange(FVector::ZeroVector, FVector(0.0, 1100.0, 0.0)));

	data->hitRange = 80000.0f;
	TestTrue(TEXT("A longer range reaches further"), data->IsInHitRange(FVector(100.0, 0.0, 0.0), FVector(60100.0, 0.0, 0.0)));

	// Enemies have always reached 500 m, whatever the data asset said: an asset nobody has tuned keeps that.
	const UGCommonEnemyDataAsset* untouched = GetDefault<UGCommonEnemyDataAsset>();
	TestTrue(TEXT("By default an enemy shoots at 490 m"), untouched->IsInHitRange(FVector::ZeroVector, FVector(49000.0, 0.0, 0.0)));
	TestFalse(TEXT("...and not at 510 m"), untouched->IsInHitRange(FVector::ZeroVector, FVector(51000.0, 0.0, 0.0)));
	return true;
}

#endif
