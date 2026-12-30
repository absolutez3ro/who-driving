#if WITH_DEV_AUTOMATION_TESTS

#include "AI/GEnemyHitscan.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GCommonEnemyDataAsset.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGEnemyHitscanTest, "WhosDriving.AI.Shooting.FirstBlocker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGEnemyHitscanTest::RunTest(const FString& parameters)
{
	UWorld* world = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Physics test world"), world))
	{
		return false;
	}

	auto boxAt = [world](FVector center)
	{
		AActor* actor = world->SpawnActor<AActor>();
		UBoxComponent* box = NewObject<UBoxComponent>(actor);
		actor->SetRootComponent(box);
		box->InitBoxExtent(FVector(20));
		box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		box->SetCollisionResponseToAllChannels(ECR_Block);
		box->SetWorldLocation(center);
		box->RegisterComponent();
		return box;
	};
	UBoxComponent* shooter = boxAt(FVector::ZeroVector);
	UBoxComponent* farSide = boxAt(FVector(400, 0, 0));
	UBoxComponent* nearSide = boxAt(FVector(200, 0, 0));
	UBoxComponent* crew = boxAt(FVector(200, 150, 0));
	auto* data = NewObject<UGCommonEnemyDataAsset>();
	data->hitRange = 500;
	data->ModuleAimOverrides.Add(TEXT("TestModule")).Priority = 5;
	data->SeatAimOverrides.Add(2).Priority = 3;
	FGEnemyHitscan shot(*shooter->GetOwner(), FVector::ZeroVector, *data);
	shot.AddTarget(*farSide, data->ModuleAim(TEXT("TestModule"), EGEnemyShotTarget::Doors));
	shot.AddTarget(*crew, data->PlayerAim(2));
	FVector aim;
	TestTrue(TEXT("Visible fallback exists"), shot.FindAim(aim));
	TestTrue(TEXT("Concealed priority module loses to exposed crew"), aim.Equals(crew->GetComponentLocation()));
	FHitResult hit;
	TestTrue(TEXT("Deflected shot still hits cover"), shot.Trace(FVector::ForwardVector, hit));
	TestTrue(TEXT("Only the first blocker is struck"), hit.GetComponent() == nearSide);
	TestTrue(TEXT("Tracer ends on the surface"), hit.ImpactPoint.Equals(FVector(180, 0, 0), 0.1));
	nearSide->SetWorldLocation(FVector(200, 0, -16));
	TestTrue(TEXT("Probe above low cover sees a partially exposed module"),
		shot.FindAim(aim) && aim.Z > 0.0 && aim.Y == 0.0);
	data->ExtraAimPoints.Reset();
	TestTrue(TEXT("Centre-only aiming falls back to the crew"), shot.FindAim(aim) && aim.Equals(crew->GetComponentLocation()));
	FGEnemyHitscan disabled(*shooter->GetOwner(), FVector::ZeroVector, *data);
	data->CrewAim.Weight = 0;
	disabled.AddTarget(*crew, data->PlayerAim(0));
	TestFalse(TEXT("Zero weight disables deliberate aim"), disabled.FindAim(aim));
	TestTrue(TEXT("Zero weight still intercepts stray fire"),
		disabled.Trace(crew->GetComponentLocation().GetSafeNormal(), hit) && hit.GetComponent() == crew);
	TestEqual(TEXT("Seat override replaces the crew default"), data->PlayerAim(2).Weight, 1.0f);
	TestEqual(TEXT("Additional modules inherit the other weight"),
		data->ModuleAim(TEXT("NewModule"), EGEnemyShotTarget::Other).Weight, data->OtherModuleWeight);
	nearSide->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Uncovered priority module wins"), shot.FindAim(aim) && aim.Equals(farSide->GetComponentLocation()));
	data->hitRange = 100;
	TestFalse(TEXT("Nothing in range"), shot.FindAim(aim));
	TestFalse(TEXT("Miss stops at configured range"), shot.Trace(FVector::ForwardVector, hit));
	TestTrue(TEXT("Miss end"), hit.TraceEnd.Equals(FVector(100, 0, 0)));
	world->DestroyWorld(false);
	return true;
}

#endif
