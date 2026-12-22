#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "G_Robot_Animation.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Whos_DrivingCharacter.h"

// Run a standalone development session on CoastalRoute with -DriverViewQA.
// Capture the actual owner viewport, including its weapon and projection.
namespace
{
bool CheckDriverView(float)
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("DriverViewQA")) || !IsRunningGame())
	{
		return false;
	}
	static int32 frames = 0;
	if (++frames > 1200)
	{
		UE_LOG(LogTemp, Error, TEXT("DriverViewQA timed out"));
		FPlatformMisc::RequestExit(false);
		return false;
	}
	auto* viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
	auto* world = viewport ? viewport->GetWorld() : nullptr;
	auto* pc = world ? Cast<AGPlayerController>(world->GetFirstPlayerController()) : nullptr;
	auto* driver = pc ? pc->GetDriverCharacter() : nullptr;
	if (!driver || !driver->HasActorBegunPlay() || !pc->GetSeatedVehicle())
	{
		return true;
	}
	static int32 step = 0;
	++step;
	const auto key = [&](EInputEvent event)
	{
		pc->InputKey(FInputKeyEventArgs(viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
			EKeys::LeftAlt, event, FPlatformTime::Cycles64()));
	};
	const auto capture = [&](const TCHAR* name)
	{
		const FVector aim = driver->GetCombatComponent()->GetAimDirection();
		const FVector view = driver->GetFirstPersonCameraComponent()->GetForwardVector();
		const double angle = FMath::RadiansToDegrees(FMath::Acos(aim.Dot(view)));
		UE_LOG(LogTemp, Display, TEXT("DriverViewQA %s view/aim %.3f deg, seat aim %s, Alt %d"),
			name, angle, *driver->GetVehicleAim().ToString(), pc->IsInputKeyDown(EKeys::LeftAlt));
		const FString file = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("DriverViewQA") / name);
		FScreenshotRequest::RequestScreenshot(file, false, false);
		return angle;
	};
	switch (step - 120)
	{
	case 75:
		capture(TEXT("Forward.png"));
		break;
	case 80:
		key(IE_Pressed);
		break;
	case 84:
		driver->DoAim(0, -19);
		break;
	case 98:
		if (capture(TEXT("Wheel.png")) < 12.0 || !driver->GetVehicleAim().IsNearlyZero())
		{
			UE_LOG(LogTemp, Error, TEXT("DriverViewQA free look moved aim or failed to turn"));
		}
		break;
	case 105:
		key(IE_Released);
		break;
	case 170:
		if (capture(TEXT("Return.png")) > 0.2 || !driver->GetVehicleAim().IsNearlyZero())
		{
			UE_LOG(LogTemp, Error, TEXT("DriverViewQA camera failed to return"));
		}
		break;
	case 180:
		driver->DoAim(70.f, -65.f);
		break;
	case 196:
		if (capture(TEXT("Dashboard.png")) < 10.0 || driver->GetVehicleAim().Pitch < UGRobotAnimationSet::MinPitch - 0.01)
		{
			UE_LOG(LogTemp, Error, TEXT("DriverViewQA dashboard view did not extend below the weapon limit"));
		}
		break;
	case 206:
		FPlatformMisc::RequestExit(false);
		return false;
	}
	return true;
}
const auto driverTest = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&CheckDriverView));
}
#endif
