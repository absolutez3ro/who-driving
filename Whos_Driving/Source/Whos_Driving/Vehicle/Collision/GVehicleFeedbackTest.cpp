#include "GVehicleImpactShake.h"
#include "GVehicleDoorModule.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGVehicleFeedbackTest, "WhosDriving.Vehicle.CarContact.CameraFeedback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGVehicleFeedbackTest::RunTest(const FString& parameters)
{
	TestNotNull(TEXT("Native shake has a motion pattern"), GetDefault<UGVehicleImpactShake>()->GetRootShakePattern());
	TestEqual(TEXT("Resting contact"), UGVehicleImpactShake::ImpactScale(0.f), 0.f);
	TestEqual(TEXT("Separating contact"), UGVehicleImpactShake::ImpactScale(-500.f), 0.f);
	const float light = UGVehicleImpactShake::ImpactScale(500.f);
	const float heavy = UGVehicleImpactShake::ImpactScale(1500.f);
	TestTrue(TEXT("Faster impacts shake harder"), light > 0.f && heavy > light);
	TestEqual(TEXT("High speed is capped"), UGVehicleImpactShake::ImpactScale(5000.f), 1.f);

	auto* module = NewObject<UGVehicleDoorModule>();
	int32 count = 0;
	const auto handle = module->OnDestroyedByDamage.AddLambda([&count]() { ++count; });
	module->ApplyDamage(60.f);
	TestEqual(TEXT("Damaged only"), count, 0);
	module->ApplyDamage(50.f);
	module->ApplyDamage(100.f);
	TestEqual(TEXT("One event per destruction"), count, 1);
	module->ApplyRepairInShop();
	module->ApplyReplicatedState(100.f, 0.f, EGModuleState::Destroyed, 10, 1);
	TestEqual(TEXT("State restoration stays silent"), count, 1);
	module->ApplyRepairInShop();
	module->ApplyDamage(100.f);
	TestEqual(TEXT("Repaired module can break again"), count, 2);
	module->OnDestroyedByDamage.Remove(handle);
	return true;
}
#endif
