#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GGameState.h"
#include "GGSShop.h"
#include "GPlayerCar.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "GVehicleSeatingComponent.h"
#include "GVehicleWeapon.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Whos_DrivingCharacter.h"
#include "Whos_DrivingGameMode.h"

// Standalone CoastalRoute -game -SeatCombatQA. Simulate RMB through Enhanced Input,
// then take the same ServerTravel path as the race finish. No persistent game edits.
namespace
{
bool CheckSeatCombat(float dt)
{
	if (!IsRunningGame() || !FParse::Param(FCommandLine::Get(), TEXT("SeatCombatQA")))
	{
		return false;
	}
	static int32 failures = 0;
	static float elapsed = 0;
	elapsed += dt;
	if (elapsed > 100)
	{
		UE_LOG(LogTemp, Error, TEXT("SeatQA timeout"));
		FPlatformMisc::RequestExit(false);
		return false;
	}

	auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
	auto* world = viewport ? viewport->GetWorld() : nullptr;
	auto* player = world ? world->GetFirstPlayerController() : nullptr;
	if (!player || !world->HasBegunPlay())
	{
		return true;
	}
	auto capture = [](const FString& label)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
		{
			const FString file = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SeatCombatQA") / (label + TEXT(".png")));
			FScreenshotRequest::RequestScreenshot(file, true, false);
		}
	};
	if (world->GetMapName().Contains(TEXT("Lvl_Shop")))
	{
		static int32 frame = 0;
		if (++frame == 145)
		{
			auto* shop = world->GetGameState<AGGSShop>();
			if (!shop || !shop->car || !Cast<ACameraActor>(player->GetViewTarget()))
			{
				UE_LOG(LogTemp, Error, TEXT("SeatQA missing shop, car or camera"));
				++failures;
			}
			UE_LOG(LogTemp, Display, TEXT("SeatQA shop view %s, total failures %d"), *GetNameSafe(player->GetViewTarget()), failures);
			capture(TEXT("Garage"));
		}
		if (frame > 153)
		{
			FPlatformMisc::RequestExit(false);
			return false;
		}
		return true;
	}

	auto* pc = Cast<AGPlayerController>(player);
	auto* driver = pc ? pc->GetDriverCharacter() : nullptr;
	auto* car = pc ? pc->GetSeatedVehicle() : nullptr;
	if (!driver || !car || !driver->HasActorBegunPlay())
	{
		return true;
	}
	if (auto* race = world->GetGameState<AGGameState>())
	{
		// The automated car remains parked for all nine combinations.
		race->bCollarControlledByTutorial = true;
	}

	struct FCase { int32 seat; bool rifle; bool outside; };
	constexpr FCase cases[] = {
		{0,false,false}, {1,false,false}, {1,true,false}, {2,false,false}, {2,true,false},
		{3,false,false}, {3,true,false}, {0,false,true}, {0,true,true}
	};
	enum class EStep { Seat, Equip, Hip, Press, Aim, Turn, Held, Fire, Recoil, Release, Return, Travel };
	static EStep step = EStep::Seat;
	static int32 index = 0;
	static float time = -2;
	// Capturing a frame may block the ticker longer than the entire ADS animation.
	time += FMath::Min(dt, 0.05f);
	if (time < 0 || step == EStep::Travel)
	{
		return true;
	}
	if (index == UE_ARRAY_COUNT(cases))
	{
		step = EStep::Travel;
		if (auto* mode = world->GetAuthGameMode<AWhos_DrivingGameMode>())
		{
			mode->OnRaceFinished(false);
			mode->OnLevelEnd();
		}
		return true;
	}
	const FCase test = cases[index];
	auto* combat = driver->GetCombatComponent();
	auto* seating = car->GetSeatingComponent();
	const FString label = FString::Printf(TEXT("%d_%s"), index, test.rifle ? TEXT("Rifle") : TEXT("Pistol"));
	auto key = [&](EInputEvent event)
	{
		pc->InputKey(FInputKeyEventArgs(viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
			EKeys::RightMouseButton, event, FPlatformTime::Cycles64()));
	};
	static float baseFov = 0;
	static int32 rounds = 0;
	auto inspectView = [&](const FString& state, bool aiming)
	{
		auto* weapon = combat->GetCurrentWeapon();
		if (!weapon || weapon->GetDefinition()->Attachments.IsEmpty())
		{
			++failures;
			UE_LOG(LogTemp, Error, TEXT("SeatQA %s missing weapon or sight"), *label);
			return;
		}
		auto* gun = weapon->GetFirstPersonMesh();
		auto* camera = driver->GetFirstPersonCameraComponent();
		const auto optic = weapon->GetDefinition()->Attachments[0].Offset * gun->GetSocketTransform(TEXT("OpticSocket"));
		const FVector lens = camera->GetComponentTransform().InverseTransformPosition(optic.TransformPosition(FVector(0, 5.85, 4.48)));
		const float fov = pc->PlayerCameraManager->GetFOVAngle();
		if (gun->GetAttachSocketName() != TEXT("hand_l"))
		{
			const FVector support = gun->GetComponentTransform().InverseTransformPosition(
				gun->GetAttachParent()->GetSocketLocation(TEXT("hand_l")));
			UE_LOG(LogTemp, Display, TEXT("Support %s %s: %s"), *label, *state, *support.ToString());
		}
		if (step == EStep::Hip)
		{
			baseFov = fov;
			rounds = weapon->GetBulletCount();
		}
		const bool aligned = lens.X > 10 && FMath::Abs(lens.Y) < 0.1 && FMath::Abs(lens.Z) < 0.1;
		const bool correctView = aiming ? aligned && fov < baseFov - 1 : FMath::IsNearlyEqual(fov, baseFov, 0.1f);
		UE_LOG(LogTemp, Display, TEXT("SeatQA %s %s seat=%d aim=%d FOV=%.1f lens=%s socket=%s"),
			*label, *state, combat->GetSeatIndex(), combat->IsAiming(), fov, *lens.ToString(), *gun->GetAttachSocketName().ToString());
		if (!correctView || combat->GetSeatIndex() != test.seat || combat->IsAiming() != aiming ||
			weapon->GetDefinition()->bUsableByDriverInCabin == test.rifle || combat->IsOutside() != test.outside ||
			(step == EStep::Return && weapon->GetBulletCount() >= rounds))
		{
			UE_LOG(LogTemp, Error, TEXT("SeatQA failed %s %s"), *label, *state);
			++failures;
		}
		capture(label + state);
	};
	switch (step)
	{
	case EStep::Seat:
		if (combat->GetSeatIndex() != test.seat)
		{
			seating->RemovePlayer(pc, false);
			seating->InitializeOccupant(pc, driver, test.seat);
		}
		if (test.outside && !combat->IsOutside())
		{
			combat->RequestWindow(true);
		}
		step = EStep::Equip;
		break;
	case EStep::Equip:
		if (time < (test.outside ? 1.6f : 0.15f)) break;
		for (int32 i = 0; i < combat->GetWeapons().Num(); ++i)
		{
			auto* weapon = combat->GetWeapon(i);
			if (weapon && weapon->GetDefinition()->bUsableByDriverInCabin != test.rifle)
			{
				combat->SelectWeapon(i);
				break;
			}
		}
		time = 0;
		step = EStep::Hip;
		break;
	case EStep::Hip:
		if (time < 1.2f) break;
		inspectView(TEXT("Hip"), false);
		step = EStep::Press;
		break;
	case EStep::Press:
		if (time < 1.4f) break;
		key(IE_Pressed);
		time = 1.4f;
		step = EStep::Aim;
		break;
	case EStep::Aim:
		if (time < 2.1f) break;
		inspectView(TEXT("Aim"), true);
		step = EStep::Turn;
		break;
	case EStep::Turn:
		if (time < 2.25f) break;
		if (index == 3 || index == 5) driver->DoAim(index == 3 ? -50 : 45, 7);
		step = EStep::Held;
		break;
	case EStep::Held:
		if (time < 2.9f) break;
		inspectView(TEXT("Held"), true);
		step = EStep::Fire;
		break;
	case EStep::Fire:
		if (time < 3.05f) break;
		pc->RequestFireStart();
		step = EStep::Recoil;
		break;
	case EStep::Recoil:
		if (time < 3.09f) break;
		inspectView(TEXT("Recoil"), true);
		step = EStep::Release;
		break;
	case EStep::Release:
		if (time < 3.18f) break;
		pc->RequestFireStop();
		key(IE_Released);
		time = 3.18f;
		step = EStep::Return;
		break;
	case EStep::Return:
		if (time < 3.85f) break;
		inspectView(TEXT("Return"), false);
		++index;
		step = EStep::Seat;
		time = -0.1f;
		break;
	case EStep::Travel:
		break;
	}
	return true;
}
const auto seatCombatQA = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&CheckSeatCombat));
}
#endif
