#if WITH_DEV_AUTOMATION_TESTS
#include "Camera/CameraComponent.h"
#include "Common/GPlayerController.h"
#include "Common/Whos_DrivingCharacter.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Vehicle/Common/GPlayerCar.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vehicle/Components/GVehicleInstrumentsComponent.h"

namespace
{
	// Run on CoastalRoute with -game -MC4CabinQA -UseFixedTimeStep -fps=60.
	bool CheckMC4Cabin(float)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("MC4CabinQA")) || !IsRunningGame())
		{
			return false;
		}
		static int32 Frames = 0;
		if (++Frames > 1200)
		{
			UE_LOG(LogTemp, Error, TEXT("MC4CabinQA timeout"));
			FPlatformMisc::RequestExit(false);
			return false;
		}

		auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
		auto* World = Viewport ? Viewport->GetWorld() : nullptr;
		auto* PC = World ? Cast<AGPlayerController>(World->GetFirstPlayerController()) : nullptr;
		auto* Driver = PC ? PC->GetDriverCharacter() : nullptr;
		auto* Car = PC ? PC->GetSeatedVehicle() : nullptr;
		if (!Driver || !Car || !Driver->HasActorBegunPlay())
		{
			return true;
		}
		static int32 Step = 0;
		++Step;
		auto Key = [&](FKey Button, EInputEvent Event)
		{
			PC->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Button, Event, FPlatformTime::Cycles64()));
		};
		auto Photo = [&](const TCHAR* Name)
		{
			const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("MC4CabinQA"));
			IFileManager::Get().MakeDirectory(*Dir, true);
			FScreenshotRequest::RequestScreenshot(Dir / Name, false, false);
			auto* Instruments = Car->FindComponentByClass<UGVehicleInstrumentsComponent>();
			auto* Camera = Driver->GetFirstPersonCameraComponent();
			UE_LOG(LogTemp, Display, TEXT("MC4CabinQA %s camera %s velocity %.2f display %.2f rpm %.2f"), Name,
				*Car->GetMesh()->GetComponentTransform().InverseTransformPosition(Camera->GetComponentLocation()).ToString(),
				Car->GetSpeed(), Instruments ? Instruments->DisplayKmh : -1, Instruments ? Instruments->DisplayRPM : -1);
			TInlineComponentArray<UStaticMeshComponent*> Parts(Car);
			for (auto* Part : Parts)
			{
				if (Part->GetName().StartsWith(TEXT("MC4_")))
				{
					UE_LOG(LogTemp, Display, TEXT("MC4CabinQA %s pointer %s"), *Part->GetName(), *Part->GetRelativeRotation().ToString());
				}
			}
		};
		switch (Step)
		{
		case 138: Photo(TEXT("Forward.png")); break;
		case 140: Key(EKeys::LeftAlt, IE_Pressed); break;
		case 145: Driver->DoAim(55, -1); break;
		case 164: Photo(TEXT("Center.png")); break;
		case 166: Driver->DoAim(27, -5); break;
		case 183: Photo(TEXT("Right.png")); break;
		case 185: Driver->DoAim(-145, -4); break;
		case 202: Photo(TEXT("Left.png")); break;
		case 204: Driver->DoAim(63, -12); break;
		case 220: Photo(TEXT("Idle.png")); break;
		case 224: Key(EKeys::W, IE_Pressed); break;
		case 273: Photo(TEXT("Accelerate.png")); break;
		case 320: Photo(TEXT("Speed.png")); break;
		case 322:
		{
			Key(EKeys::W, IE_Released);
			Key(EKeys::LeftAlt, IE_Released);
			TInlineComponentArray<USceneCaptureComponent2D*> Captures(Car);
			TSet<UTextureRenderTarget2D*> Targets;
			for (auto* Capture : Captures)
			{
				if (Capture->TextureTarget && Capture->HiddenActors.Contains(Car))
				{
					Targets.Add(Capture->TextureTarget);
					const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("MC4CabinQA"));
					const FString File = FString::Printf(TEXT("Capture%d.hdr"), Targets.Num());
					UKismetRenderingLibrary::ExportRenderTarget(World, Capture->TextureTarget, Dir, File);
					TInlineComponentArray<USkeletalMeshComponent*> Surfaces(Car);
					int32 Matches = 0;
					for (auto* Surface : Surfaces)
					{
						const int32 Slot = Surface->GetMaterialIndex(TEXT("M_MC_Mirror"));
						if (Slot != INDEX_NONE)
						{
							auto* MID = Cast<UMaterialInstanceDynamic>(Surface->GetMaterial(Slot));
							if (MID && MID->K2_GetTextureParameterValue(TEXT("RearView")) == Capture->TextureTarget)
							{
								++Matches;
								UE_LOG(LogTemp, Display, TEXT("MC4CabinQA %s bound to %s"), *File, *Surface->GetName());
							}
						}
					}
					if (Matches != 1)
					{
						UE_LOG(LogTemp, Error, TEXT("MC4CabinQA %s material binding count %d"), *File, Matches);
					}
					UE_LOG(LogTemp, Display, TEXT("MC4CabinQA lens %s %dx%d"), *Capture->GetRelativeRotation().ToString(),
						Capture->TextureTarget->SizeX, Capture->TextureTarget->SizeY);
				}
			}
			if (Targets.Num() != 3)
			{
				UE_LOG(LogTemp, Error, TEXT("MC4CabinQA expected 3 targets, found %d"), Targets.Num());
			}
			break;
		}
		case 355: Photo(TEXT("Road.png")); break;
		case 365: FPlatformMisc::RequestExit(false); return false;
		}
		return true;
	}
	const auto VehicleCabinTest = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&CheckMC4Cabin));
}
#endif
