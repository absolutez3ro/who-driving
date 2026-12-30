#include "Vehicle/Components/GVehicleMirrorComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Vehicle/Common/GPlayerCar.h"

UGVehicleMirrorComponent::UGVehicleMirrorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
}

void UGVehicleMirrorComponent::BeginPlay()
{
	Super::BeginPlay();

	const AGPlayerCar* Car = Cast<AGPlayerCar>(GetOwner());
	if (Car && GetNetMode() != NM_DedicatedServer)
	{
		TInlineComponentArray<USkeletalMeshComponent*> Parts(GetOwner());
		for (USkeletalMeshComponent* Part : Parts)
		{
			const int32 Slot = Part->GetMaterialIndex(TEXT("M_MC_Mirror"));
			if (Slot == INDEX_NONE)
			{
				continue;
			}

			// Positions in chassis space, in cm. Blender +Y maps to Unreal -Y.
			FView View;
			View.Surface = Part;
			View.Slot = Slot;
			if (Part == Car->GetMesh())
			{
				View.Glass = FVector(51.3, -33.6, 136.1);
				View.Normal = FVector(-0.973, -0.174, -0.154);
			}
			else if (Part->GetFName() == TEXT("partDoor0") || Part->GetFName() == TEXT("partDoor1"))
			{
				View.Side = Part->GetFName() == TEXT("partDoor0") ? -1 : 1;
				View.Glass = FVector(View.Side < 0 ? 56.4 : 42.3, View.Side * 124.8, 116.8);
				View.Normal = View.Side < 0 ? FVector(-0.890, 0.454, 0.037) : FVector(-0.797, -0.604, 0.006);
			}
			else
			{
				continue;
			}
			Views.Add(View);
		}
	}
	SetComponentTickEnabled(!Views.IsEmpty());
}

void UGVehicleMirrorComponent::TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaSeconds, TickType, ThisTickFunction);
	USkeletalMeshComponent* Body = CastChecked<AGPlayerCar>(GetOwner())->GetMesh();
	const double Time = GetWorld()->GetTimeSeconds();
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager)
		{
			continue;
		}
		const APlayerCameraManager* Manager = PC->PlayerCameraManager;
		const FVector Eye = Body->GetComponentTransform().InverseTransformPosition(Manager->GetCameraLocation());
		if (FMath::Abs(Eye.X) > 155 || FMath::Abs(Eye.Y) > 130 || Eye.Z < 45 || Eye.Z > 180)
		{
			continue;
		}
		const FVector Forward = Body->GetComponentTransform().InverseTransformVectorNoScale(Manager->GetCameraRotation().Vector());
		const double HalfFov = FMath::DegreesToRadians(Manager->GetFOVAngle() * 0.5);
		for (FView& View : Views)
		{
			if (Time < View.NextCapture || !View.Surface.IsValid() || !View.Surface->IsVisible() || View.Surface->bHiddenInGame)
			{
				continue;
			}
			const FVector ToMirror = View.Glass - Eye;
			const double Margin = FMath::Atan2(View.Side ? 14.0 : 17.0, ToMirror.Size());
			if ((ToMirror | View.Normal) < 0 && (Forward | ToMirror.GetSafeNormal()) >= FMath::Cos(HalfFov + Margin))
			{
				UpdateView(View, *Body, Time);
			}
		}
	}
}

void UGVehicleMirrorComponent::UpdateView(FView& View, USkeletalMeshComponent& Body, double Time)
{
	const bool bCenter = View.Side == 0;
	View.NextCapture = Time + (bCenter ? 1.0 / 24.0 : 1.0 / 18.0);
	USceneCaptureComponent2D* Capture = View.Camera.Get();
	if (!Capture)
	{
		UMaterialInstanceDynamic* Material = View.Surface->CreateDynamicMaterialInstance(View.Slot);
		if (!Material)
		{
			return;
		}
		auto* Target = NewObject<UTextureRenderTarget2D>(this);
		// Feed linear scene radiance to the glass. The player's view applies exposure and the art pass once.
		Target->RenderTargetFormat = RTF_RGBA16f;
		Target->ClearColor = FLinearColor::Black;
		Target->InitAutoFormat(bCenter ? 640 : 384, bCenter ? 180 : 212);
		Target->UpdateResourceImmediate(true);
		Material->SetTextureParameterValue(TEXT("RearView"), Target);

		Capture = NewObject<USceneCaptureComponent2D>(GetOwner());
		Capture->SetupAttachment(&Body);
		Capture->bCaptureEveryFrame = false;
		Capture->bCaptureOnMovement = false;
		Capture->bAlwaysPersistRenderingState = true;
		Capture->TextureTarget = Target;
		Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
		Capture->FOVAngle = bCenter ? 68.0f : 48.0f;
		Capture->MaxViewDistanceOverride = 24000.0f;
		Capture->LODDistanceFactor = 1.6f;
		Capture->ShowFlags.SetPostProcessing(false);
		Capture->ShowFlags.SetMotionBlur(false);
		Capture->ShowFlags.SetDepthOfField(false);
		Capture->ShowFlags.SetScreenSpaceReflections(false);
		Capture->ShowFlags.SetDynamicShadows(false);
		Capture->ShowFlags.SetLensFlares(false);
		Capture->ShowFlags.SetBloom(false);
		Capture->HiddenActors.Add(GetOwner());
		// Rear camera clears the printer, occupants, louvers and trunk. Side views overlap the center lane.
		Capture->SetRelativeLocation(bCenter ? FVector(-274, 0, 132) : View.Glass);
		Capture->SetRelativeRotation(FRotator(bCenter ? -4.0 : -6.0, 180.0 - View.Side * 11.0, 0));
		Capture->RegisterComponent();
		View.Camera = Capture;
	}
	Capture->CaptureScene();
}
