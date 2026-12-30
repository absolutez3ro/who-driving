#include "Vehicle/Collision/GCarContactRules.h"
#include "Vehicle/Collision/GCarImpactSlip.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"
#include "Vehicle/Collision/GCarContactSubsystem.h"

namespace
{
	constexpr float testTolerance = 0.001f;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarContactPlanarTest, "WhosDriving.Vehicle.CarContact.Planar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarContactPlanarTest::RunTest(const FString& parameters)
{
	const FGCarContactRules rules;
	const FVector up = FVector::UpVector;

	// The sloped nose of one car under the side of another: the hit pushes sideways and no longer lifts.
	FVector normal = FVector::ZeroVector;
	const FVector wedge = FVector(0.0, 0.8, 0.6);
	TestTrue(TEXT("A sloped contact between two cars is kept"), GCarContact::GetPlanarNormal(wedge, up, rules.maxClimb, normal));
	TestTrue(TEXT("...and pushes level"), FMath::IsNearlyZero(normal.Z, static_cast<double>(testTolerance)));
	TestTrue(TEXT("...the way it pushed before"), normal.Equals(FVector(0.0, 1.0, 0.0), testTolerance));

	// A car that has landed on another one stands on it.
	normal = FVector::ForwardVector;
	TestFalse(TEXT("A contact from above is left alone"), GCarContact::GetPlanarNormal(FVector(0.0, 0.3, 0.954), up, rules.maxClimb, normal));
	TestTrue(TEXT("...and so is the normal"), normal.Equals(FVector::ForwardVector, testTolerance));

	// On a banked road level means level with the cars, not with the horizon.
	const FVector bankedUp = FVector(0.0, 0.2, 0.98).GetSafeNormal();
	TestTrue(TEXT("A contact on a banked road is kept"), GCarContact::GetPlanarNormal(FVector(0.0, 1.0, 0.0), bankedUp, rules.maxClimb, normal));
	TestTrue(TEXT("...and lies in the plane of the cars"), FMath::IsNearlyZero(FVector::DotProduct(normal, bankedUp), static_cast<double>(testTolerance)));
	TestTrue(TEXT("...at full length"), FMath::IsNearlyEqual(normal.Size(), 1.0, static_cast<double>(testTolerance)));

	// A hit low on the body, below the centre of mass, would roll the car over it.
	const FVector center = FVector(100.0, 0.0, 60.0);
	const FVector lowHit = FVector(150.0, 110.0, 10.0);
	const FVector flat = GCarContact::GetLeveredPoint(lowHit, center, up, 0.0f);
	TestTrue(TEXT("With no roll the hit lands at the height of the centre of mass"), FMath::IsNearlyEqual(flat.Z, center.Z, static_cast<double>(testTolerance)));
	TestTrue(TEXT("...and stays where it was along the body"), FMath::IsNearlyEqual(flat.X, lowHit.X) && FMath::IsNearlyEqual(flat.Y, lowHit.Y));

	const FVector quarter = GCarContact::GetLeveredPoint(lowHit, center, up, 0.25f);
	TestTrue(TEXT("A quarter of the roll keeps a quarter of the height"), FMath::IsNearlyEqual(quarter.Z, 47.5, static_cast<double>(testTolerance)));
	TestTrue(TEXT("Full roll leaves the hit where it landed"), GCarContact::GetLeveredPoint(lowHit, center, up, 1.0f).Equals(lowHit, testTolerance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarContactClosingTest, "WhosDriving.Vehicle.CarContact.ClosingSpeeds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarContactClosingTest::RunTest(const FString& parameters)
{
	float first = 0.0f;
	float second = 0.0f;
	const FVector road = FVector::ForwardVector;

	// Two cars side by side at 200 km/h along the road; the second, on the left, swerves right into the first.
	// The cars meet a little skewed, as they do at a front corner: the contact is not square to the road.
	const FVector cruise = FVector(5500.0, 0.0, 0.0);
	const FVector skewed = FVector(0.1, 1.0, 0.0).GetSafeNormal();
	GCarContact::GetClosingSpeeds(cruise, cruise + FVector(0.0, 300.0, 0.0), skewed, road, first, second);
	TestTrue(TEXT("The car that swerves in closes at its sideways speed"), FMath::IsNearlyEqual(second, 298.5f, 1.0f));
	TestTrue(TEXT("...and the car holding its line is not driving into anything, however fast both travel"), FMath::IsNearlyZero(first, 1.0f));

	// The same slam the other way round, skewed the other way.
	const FVector skewedBack = FVector(-0.1, 1.0, 0.0).GetSafeNormal();
	GCarContact::GetClosingSpeeds(cruise + FVector(0.0, -300.0, 0.0), cruise, skewedBack, road, first, second);
	TestTrue(TEXT("Whichever of the two swerves in is the one driving in"), FMath::IsNearlyEqual(first, 298.5f, 1.0f) && FMath::IsNearlyZero(second, 1.0f));

	// A shunt: the second car, behind, is 2 m/s faster than the first.
	GCarContact::GetClosingSpeeds(FVector(4800.0, 0.0, 0.0), FVector(5000.0, 0.0, 0.0), FVector::ForwardVector, road, first, second);
	TestTrue(TEXT("The car that shunts from behind is the one driving in"), FMath::IsNearlyEqual(second, 200.0f, testTolerance));
	TestTrue(TEXT("...and the car in front is not"), FMath::IsNearlyZero(first, testTolerance));

	// However it is shared out, the two always add up to how fast the cars meet.
	const FVector firstVelocity = FVector(4100.0, -180.0, 0.0);
	const FVector secondVelocity = FVector(4600.0, 240.0, 0.0);
	const FVector corner = FVector(0.6, 0.8, 0.0);
	GCarContact::GetClosingSpeeds(firstVelocity, secondVelocity, corner, road, first, second);
	TestTrue(TEXT("The closing speeds add up to the meeting speed"),
		FMath::IsNearlyEqual(first + second, static_cast<float>(FVector::DotProduct(secondVelocity - firstVelocity, corner)), 0.01f));

	// Away from any road each car closes at its own speed over the ground.
	GCarContact::GetClosingSpeeds(FVector(0.0, -60.0, 0.0), FVector(0.0, 30.0, 0.0), FVector(0.0, 1.0, 0.0), FVector::ZeroVector, first, second);
	TestTrue(TEXT("With no road the cars close at their own speeds"), FMath::IsNearlyEqual(first, 60.0f, testTolerance) && FMath::IsNearlyEqual(second, 30.0f, testTolerance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarContactWeightTest, "WhosDriving.Vehicle.CarContact.PlayerWeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarContactWeightTest::RunTest(const FString& parameters)
{
	FGCarContactRules rules;
	rules.playerRamWeight = 1.6f;
	rules.playerHoldWeight = 1.2f;
	rules.ramSpeedFull = 400.0f;

	// A side slam by the player car: it swerves into a car that holds its line.
	TestTrue(TEXT("The player car driving in has its ram weight"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(450.0f, 0.0f, rules), 1.6f, testTolerance));

	// The same slam the other way round.
	TestTrue(TEXT("The player car being driven into has its hold weight"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(0.0f, 450.0f, rules), 1.2f, testTolerance));

	// Two cars leaning on each other at speed, neither pushing harder.
	TestTrue(TEXT("Side by side the player car is half-way between the two"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(20.0f, 20.0f, rules), 1.4f, testTolerance));
	TestTrue(TEXT("A lighter swerve gives part of the ram weight"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(200.0f, 0.0f, rules), 1.5f, testTolerance));

	// A shunt from behind: the car in front moves away along the contact, the car behind drives in.
	TestTrue(TEXT("The player car shunting from behind has its ram weight"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(5000.0f, -4800.0f, rules), 1.6f, testTolerance));
	TestTrue(TEXT("The player car shunted from behind has its hold weight"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(-4800.0f, 5000.0f, rules), 1.2f, testTolerance));

	rules.playerRamWeight = 1.0f;
	rules.playerHoldWeight = 1.0f;
	TestTrue(TEXT("Weights of one switch the rule off"), FMath::IsNearlyEqual(GCarContact::GetPlayerWeight(900.0f, 0.0f, rules), 1.0f, testTolerance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarContactRammerTest, "WhosDriving.Vehicle.CarContact.Rammer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarContactRammerTest::RunTest(const FString& parameters)
{
	FGCarContactRules rules;
	rules.ramReportSpeed = 150.0f;
	rules.ramSpeed = 100.0f;

	TestEqual(TEXT("The car that swerves into one holding its line is the rammer"), GCarContact::GetRammer(400.0f, 0.0f, rules), 1);
	TestEqual(TEXT("...whichever of the two it is"), GCarContact::GetRammer(0.0f, 400.0f, rules), -1);
	TestEqual(TEXT("The car that shunts from behind is the rammer"), GCarContact::GetRammer(-4800.0f, 5000.0f, rules), -1);

	// Two cars rubbing along each other meet at next to no speed.
	TestEqual(TEXT("Cars leaning on each other are not ramming"), GCarContact::GetRammer(60.0f, -20.0f, rules), 0);

	// Two cars swerving into each other equally hard: a hit, but nobody's ram.
	TestEqual(TEXT("Cars driving into each other evenly have no rammer"), GCarContact::GetRammer(300.0f, 260.0f, rules), 0);

	// A car pulling away faster than the other follows is not being hit at all.
	TestEqual(TEXT("Cars moving apart are not ramming"), GCarContact::GetRammer(-300.0f, 100.0f, rules), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarImpactSlipTest, "WhosDriving.Vehicle.CarContact.ImpactSlip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarImpactSlipTest::RunTest(const FString& parameters)
{
	FGCarImpactSlipRules rules;
	rules.minimumSpeed = 100.0f;
	rules.fullSpeed = 500.0f;
	rules.minimumLoss = 0.2f;
	rules.maximumLoss = 0.8f;
	rules.minimumTime = 0.4f;
	rules.maximumTime = 1.0f;

	// A touch too light to notice.
	FGCarImpactSlip rub;
	rub.Hit(60.0f, rules);
	TestTrue(TEXT("Cars rubbing along each other keep their grip"), !rub.IsSlipping() && rub.GetGripShare() == 1.0f);

	// The hardest knock.
	FGCarImpactSlip hard;
	hard.Hit(900.0f, rules);
	TestTrue(TEXT("A hard knock takes the most grip away"), FMath::IsNearlyEqual(hard.GetGripShare(), 1.0f - rules.maximumLoss, testTolerance));
	hard.Tick(rules.maximumTime * 0.5f);
	TestTrue(TEXT("Halfway through the slide most of the loss is still there"),
		hard.GetGripShare() > 1.0f - rules.maximumLoss && hard.GetGripShare() < 1.0f - rules.maximumLoss * 0.7f);
	hard.Tick(rules.maximumTime * 0.5f + testTolerance);
	TestTrue(TEXT("...and the grip is back when the slide ends"), !hard.IsSlipping() && hard.GetGripShare() == 1.0f);

	// A knock halfway between the lightest that counts and the hardest.
	FGCarImpactSlip medium;
	medium.Hit(300.0f, rules);
	TestTrue(TEXT("A knock in between takes a share in between"), FMath::IsNearlyEqual(medium.GetGripShare(), 0.5f, testTolerance));
	medium.Tick(0.7f + testTolerance);
	TestFalse(TEXT("...for a time in between"), medium.IsSlipping());

	// A second, lighter knock while the car is still sliding.
	FGCarImpactSlip again;
	again.Hit(900.0f, rules);
	again.Tick(0.2f);
	const float gripBefore = again.GetGripShare();
	again.Hit(150.0f, rules);
	TestEqual(TEXT("A light knock does not cut a slide short"), again.GetGripShare(), gripBefore);

	// A harder one.
	FGCarImpactSlip worse;
	worse.Hit(150.0f, rules);
	worse.Tick(0.1f);
	worse.Hit(900.0f, rules);
	TestTrue(TEXT("A harder knock takes over"), FMath::IsNearlyEqual(worse.GetGripShare(), 1.0f - rules.maximumLoss, testTolerance));

	// Switched off.
	FGCarImpactSlipRules off = rules;
	off.minimumLoss = 0.0f;
	off.maximumLoss = 0.0f;
	FGCarImpactSlip none;
	none.Hit(900.0f, off);
	TestFalse(TEXT("With no loss allowed a knock changes nothing"), none.IsSlipping());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGCarImpactResponseTest, "WhosDriving.Vehicle.CarContact.ImpactResponse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGCarImpactResponseTest::RunTest(const FString& parameters)
{
	FTestWorldWrapper simulation;
	if (!simulation.CreateTestWorld(EWorldType::Game))
	{
		simulation.ForwardErrorMessages(this);
		return false;
	}
	UWorld* world = simulation.GetTestWorld();
	world->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
	if (!simulation.BeginPlayInTestWorld())
	{
		simulation.ForwardErrorMessages(this);
		return false;
	}

	// Isolate the chassis response from suspension, steering and road friction.
	UGCarContactSubsystem* contacts = world->GetSubsystem<UGCarContactSubsystem>();
	auto spawnBody = [world, contacts](FVector position, FVector velocity, bool player)
	{
		AActor* car = world->SpawnActor<AActor>();
		UBoxComponent* body = NewObject<UBoxComponent>(car);
		car->SetRootComponent(body);
		body->InitBoxExtent(FVector(265, 108, 30));
		body->SetWorldLocation(position);
		body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		body->SetEnableGravity(false);
		body->SetLinearDamping(0.f);
		body->RegisterComponent();
		body->SetMassOverrideInKg(NAME_None, 1600.f);
		body->SetSimulatePhysics(true);
		body->SetPhysicsLinearVelocity(velocity);
		contacts->RegisterCar(*body, player);
		return body;
	};

	// Equal masses, 10 m/s closing speed. A centred shunt should bring both near 5 m/s.
	auto* rear = spawnBody(FVector(-630, 0, 0), FVector(1000, 0, 0), true);
	auto* front = spawnBody(FVector::ZeroVector, FVector::ZeroVector, false);
	// Sides meet near opposite ends of the chassis with 8 m/s of lateral closing speed.
	auto* side = spawnBody(FVector(-400, 700, 0), FVector(0, 800, 0), false);
	auto* target = spawnBody(FVector(0, 1000, 0), FVector::ZeroVector, true);
	for (int32 frame = 0; frame < 18; ++frame)
	{
		simulation.TickTestWorld(1.f / 60.f);
	}

	const double rearSpeed = rear->GetPhysicsLinearVelocity().X;
	const double frontSpeed = front->GetPhysicsLinearVelocity().X;
	const double sideYaw = FMath::Abs(side->GetPhysicsAngularVelocityInDegrees().Z);
	const double targetYaw = FMath::Abs(target->GetPhysicsAngularVelocityInDegrees().Z);
	FGCarImpactSlip tyres;
	contacts->ApplyPendingImpactSlip(*target, tyres);
	AddInfo(FString::Printf(TEXT("Shunt %.1f / %.1f cm/s, side hit %.1f / %.1f deg/s, grip %.2f"),
		rearSpeed, frontSpeed, sideYaw, targetYaw, tyres.GetGripShare()));
	TestTrue(TEXT("A shunt transfers momentum without launching the car ahead"), FMath::Abs(frontSpeed - 500.) < 50.);
	TestTrue(TEXT("The bumpers separate slowly"), FMath::Abs(frontSpeed - rearSpeed) < 40.);
	FGCarImpactSlip frontTyres;
	contacts->ApplyPendingImpactSlip(*front, frontTyres);
	TestFalse(TEXT("A straight shunt keeps lateral grip"), frontTyres.IsSlipping());
	TestTrue(TEXT("The side hit displaces the target"), target->GetPhysicsLinearVelocity().Y > 100.);
	TestTrue(TEXT("An offset hit turns both cars without spinning them around"),
		sideYaw > 5. && sideYaw < 60. && targetYaw > 5. && targetYaw < 60.);
	TestTrue(TEXT("Tyres retain most of their grip during a side hit"), tyres.GetGripShare() > 0.6f && tyres.IsSlipping());
	tyres.Tick(0.45f);
	TestFalse(TEXT("Steering grip recovers promptly"), tyres.IsSlipping());
	return true;
}

#endif
