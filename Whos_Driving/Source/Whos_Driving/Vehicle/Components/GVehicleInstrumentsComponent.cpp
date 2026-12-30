#include "Vehicle/Components/GVehicleInstrumentsComponent.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleComponent.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleTuning.h"
#include "Vehicle/Common/GPlayerCar.h"
#include "Vehicle/Components/GVehicleAudioComponent.h"

UGVehicleInstrumentsComponent::UGVehicleInstrumentsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	NeedleMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Assets/Vehicle/Musclecar/New_Model/Meshes/SM_MC4_Needle.SM_MC4_Needle")));
}

void UGVehicleInstrumentsComponent::BeginPlay()
{
	Super::BeginPlay();
	AGPlayerCar* Car = CastChecked<AGPlayerCar>(GetOwner());
	USkeletalMeshComponent* Body = Car->GetMesh();
	if (GetNetMode() == NM_DedicatedServer || Body->GetMaterialIndex(TEXT("M_MC_Cabin")) == INDEX_NONE)
	{
		SetComponentTickEnabled(false);
		return;
	}

	UStaticMesh* Mesh = NeedleMesh.LoadSynchronous();
	if (!Mesh)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Arcade = Car->FindComponentByClass<UGArcadeVehicleComponent>();
	ChaosMovement = Car->FindComponentByClass<UChaosWheeledVehicleMovementComponent>();
	Audio = Car->FindComponentByClass<UGVehicleAudioComponent>();
	auto MakePointer = [this, Body, Mesh, Car](FName Name, double Offset)
	{
		auto* Pointer = NewObject<UStaticMeshComponent>(Car, Name);
		Pointer->SetupAttachment(Body);
		Pointer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pointer->SetGenerateOverlapEvents(false);
		Pointer->SetCanEverAffectNavigation(false);
		Pointer->SetCastShadow(false);
		Pointer->SetStaticMesh(Mesh);
		Pointer->SetRelativeLocation(FVector(77.76942, Offset, 93.87714));
		SetAngle(Pointer, 0, 1);
		Pointer->RegisterComponent();
		return Pointer;
	};
	SpeedNeedle = MakePointer(TEXT("MC4_SpeedKmh"), -62.9);
	TachNeedle = MakePointer(TEXT("MC4_TachRPM"), -44.0);
}

void UGVehicleInstrumentsComponent::SetAngle(UStaticMeshComponent* Needle, float Value, float Maximum) const
{
	// Local +Z points to noon. Rotate about the tilted instrument shaft.
	const float Alpha = FMath::Clamp(Value / FMath::Max(Maximum, 1.f), 0.f, 1.f);
	const double Radians = FMath::DegreesToRadians(FMath::Lerp(ZeroDegrees, FullScaleDegrees, Alpha));
	const FQuat Panel(FVector::RightVector, FMath::Atan(0.348));
	Needle->SetRelativeRotation(Panel * FQuat(FVector::ForwardVector, -Radians));
}

void UGVehicleInstrumentsComponent::TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaSeconds, TickType, ThisTickFunction);
	if (!SpeedNeedle || !TachNeedle)
	{
		return;
	}
	const float Speed = FMath::Abs(CastChecked<AGPlayerCar>(GetOwner())->GetSpeed());
	float RPM = 0.f;
	if (Arcade || ChaosMovement)
	{
		if (!GetOwner()->HasAuthority() && Audio && Audio->IsComponentTickEnabled())
		{
			// Reuse the audio snapshot on passengers' machines, without a second RPM stream.
			const float Idle = Arcade ? Arcade->GetTuningData().Engine.IdleRpm : ChaosMovement->EngineSetup.EngineIdleRPM;
			const float Limit = Arcade ? Arcade->GetEngineRedlineRpm() : ChaosMovement->GetEngineMaxRotationSpeed();
			RPM = FMath::Lerp(Idle, Limit, Audio->GetReplicatedRpmFraction());
		}
		else
		{
			RPM = Arcade ? Arcade->GetEngineRpm() : ChaosMovement->GetEngineRotationSpeed();
		}
	}
	const float Weight = Response > 0 ? 1.f - FMath::Exp(-DeltaSeconds * Response) : 1.f;
	DisplayKmh = FMath::Lerp(DisplayKmh, Speed, Weight);
	DisplayRPM = FMath::Lerp(DisplayRPM, RPM, Weight);
	SetAngle(SpeedNeedle, DisplayKmh, SpeedScaleKmh);
	SetAngle(TachNeedle, DisplayRPM, TachometerScaleRPM);
}
