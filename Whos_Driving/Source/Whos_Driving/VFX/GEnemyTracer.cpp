#include "VFX/GEnemyTracer.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The engine plane is 100 x 100 cm on local XY, with its normal on local Z.
	constexpr float planeBaseSize = 100.0f;
}

AGEnemyTracer::AGEnemyTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;
	SetActorEnableCollision(false);

	tracerRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(tracerRoot);
	glow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Soft orange light"));
	core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("White hot core"));
	flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Traveling light flash"));
	glow->SetupAttachment(tracerRoot);
	core->SetupAttachment(tracerRoot);
	flash->SetupAttachment(tracerRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> tracerMaterial(
		TEXT("/Game/VFX/Combat/M_GEnemyLightFlash.M_GEnemyLightFlash"));

	for (UStaticMeshComponent* mesh : {glow.Get(), core.Get(), flash.Get()})
	{
		mesh->SetMobility(EComponentMobility::Movable);
		mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		mesh->SetCastShadow(false);
		mesh->SetReceivesDecals(false);
		mesh->SetVisibility(false);
		if (plane.Succeeded())
		{
			mesh->SetStaticMesh(plane.Object);
		}
		if (tracerMaterial.Succeeded())
		{
			mesh->SetMaterial(0, tracerMaterial.Object);
		}
	}

	flashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Muzzle light"));
	flashLight->SetupAttachment(tracerRoot);
	flashLight->SetMobility(EComponentMobility::Movable);
	flashLight->SetCastShadows(false);
	flashLight->SetAttenuationRadius(450.0f);
	flashLight->SetLightColor(FLinearColor(1.0f, 0.18f, 0.015f));
	flashLight->SetIntensity(0.0f);
	flashLight->SetVisibility(false);

	glowMaterial = glow->CreateDynamicMaterialInstance(0);
	coreMaterial = core->CreateDynamicMaterialInstance(0);
	flashMaterial = flash->CreateDynamicMaterialInstance(0);
}

void AGEnemyTracer::InitializeShot(const FVector& from, const FVector& to)
{
	start = from;
	const FVector delta = to - from;
	distance = delta.Size();
	if (distance < 1.0f)
	{
		Destroy();
		return;
	}

	direction = delta / distance;
	age = 0.0f;
	SetActorLocation(from);
	SetActorTickEnabled(true);
	SetLifeSpan(distance / FMath::Max(Speed, 1.0f) + FadeOutTime + 1.0f);

	if (coreMaterial)
	{
		coreMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(45.0f, 24.0f, 6.0f, 1.0f));
		coreMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.95f);
		coreMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 3.0f);
		coreMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 0.45f);
		coreMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 0.7f);
	}
	if (glowMaterial)
	{
		glowMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(18.0f, 1.2f, 0.03f, 1.0f));
		glowMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.75f);
		glowMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 2.2f);
		glowMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 0.8f);
		glowMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 3.5f);
	}
	if (flashMaterial)
	{
		flashMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(60.0f, 24.0f, 3.0f, 1.0f));
		flashMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.85f);
		flashMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 2.0f);
		flashMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 2.0f);
		flashMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 0.0f);
	}
}

void AGEnemyTracer::SetSegment(UStaticMeshComponent* mesh, const FVector& from, const FVector& to,
	float radius, const FVector& cameraLocation)
{
	const FVector delta = to - from;
	const float length = delta.Size();
	if (!mesh || length < 0.5f)
	{
		if (mesh)
		{
			mesh->SetVisibility(false);
		}
		return;
	}

	const FVector midpoint = (from + to) * 0.5f;
	const FVector along = delta / length;
	const FVector toCamera = (cameraLocation - midpoint).GetSafeNormal();
	FVector right = FVector::CrossProduct(along, toCamera).GetSafeNormal();
	if (right.IsNearlyZero())
	{
		right = FVector::CrossProduct(along,
			FMath::Abs(along.Z) < 0.9 ? FVector::UpVector : FVector::RightVector).GetSafeNormal();
	}
	const FVector normal = FVector::CrossProduct(right, along).GetSafeNormal();

	const float widthScale = FMath::Max(radius * 2.0f, 0.1f) / planeBaseSize;
	const FMatrix orientation(right, along, normal, FVector::ZeroVector);
	mesh->SetWorldLocation(midpoint);
	mesh->SetWorldRotation(orientation.Rotator());
	mesh->SetWorldScale3D(FVector(widthScale, length / planeBaseSize, 1.0f));
	mesh->SetVisibility(true);
}

void AGEnemyTracer::Tick(float deltaSeconds)
{
	Super::Tick(deltaSeconds);
	age += deltaSeconds;

	const float travelTime = distance / FMath::Max(Speed, 1.0f);
	const float headDistance = FMath::Min(distance, age * Speed);
	const float tailDistance = FMath::Max(0.0f, headDistance - TrailLength);
	const float fade = age <= travelTime
		? 1.0f
		: FMath::Clamp(1.0f - (age - travelTime) / FMath::Max(FadeOutTime, 0.01f), 0.0f, 1.0f);

	if (fade <= 0.0f)
	{
		Destroy();
		return;
	}

	APlayerCameraManager* camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!camera)
	{
		return;
	}
	const FVector cameraLocation = camera->GetCameraLocation();
	const FVector head = start + direction * headDistance;
	const FVector tail = start + direction * tailDistance;
	SetSegment(glow, tail, head, GlowRadius, cameraLocation);

	if (headDistance < distance)
	{
		const FVector coreTail = start + direction * FMath::Max(0.0f, headDistance - CoreLength);
		SetSegment(core, coreTail, head, CoreRadius, cameraLocation);
	}
	else
	{
		core->SetVisibility(false);
	}

	flash->SetWorldLocation(head);
	flash->SetWorldRotation(camera->GetCameraRotation());
	flash->SetWorldScale3D(FVector(FlashRadius * 2.0f / planeBaseSize));
	flash->SetVisibility(true);
	flashLight->SetWorldLocation(head);
	flashLight->SetIntensity(1800.0f * fade);
	flashLight->SetVisibility(true);
	if (flashMaterial)
	{
		flashMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.85f * fade);
	}
	if (glowMaterial)
	{
		glowMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.75f * fade);
	}
	if (coreMaterial)
	{
		coreMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.95f * fade);
	}
}
