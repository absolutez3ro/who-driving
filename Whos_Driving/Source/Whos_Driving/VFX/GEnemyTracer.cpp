#include "VFX/GEnemyTracer.h"

#include "AI/GNewCommoncar.h"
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
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	bReplicates = false;
	SetActorEnableCollision(false);

	tracerRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(tracerRoot);
	glow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Soft orange light"));
	core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("White hot core"));
	flash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Muzzle flash"));
	glow->SetupAttachment(tracerRoot);
	core->SetupAttachment(tracerRoot);
	flash->SetupAttachment(tracerRoot);
	// Keep the pale core visible through the wider orange layer at all viewing angles.
	core->SetTranslucentSortPriority(1);
	flash->SetTranslucentSortPriority(2);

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

	glowMaterial = glow->CreateDynamicMaterialInstance(0);
	coreMaterial = core->CreateDynamicMaterialInstance(0);
	flashMaterial = flash->CreateDynamicMaterialInstance(0);
	if (coreMaterial)
	{
		coreMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(26.0f, 14.0f, 3.5f, 1.0f));
		coreMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 3.0f);
		coreMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 0.28f);
		coreMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 0.12f);
	}
	if (glowMaterial)
	{
		glowMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(11.0f, 0.95f, 0.012f, 1.0f));
		glowMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 3.5f);
		glowMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 0.48f);
		glowMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 0.25f);
	}
	if (flashMaterial)
	{
		flashMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(36.0f, 7.0f, 0.35f, 1.0f));
		flashMaterial->SetScalarParameterValue(TEXT("EdgeSoftness"), 5.0f);
		flashMaterial->SetScalarParameterValue(TEXT("LengthSoftness"), 5.0f);
		flashMaterial->SetScalarParameterValue(TEXT("TrailFalloff"), 0.0f);
	}
	UpdateVisuals();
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
	const FVector toCamera = cameraLocation - midpoint;
	const FQuat orientation = FRotationMatrix::MakeFromYZ(along, toCamera).ToQuat();
	const FVector scale(radius * 2.0f / planeBaseSize, length / planeBaseSize, 1.0f);
	mesh->SetWorldTransform(FTransform(orientation, midpoint, scale));
	mesh->SetVisibility(true);
}

void AGEnemyTracer::Tick(float deltaSeconds)
{
	Super::Tick(deltaSeconds);
	age += deltaSeconds;
	UpdateVisuals();
}

void AGEnemyTracer::UpdateVisuals()
{
	// Show a short leading segment even when the shot arrives after our tick group.
	const float speed = FMath::Max(Speed, 1.0f);
	const float headDistance = FMath::Min(distance, FMath::Max(age, 1.0f / 60.0f) * speed);
	const float fade = 1.0f - FMath::Max(0.0f, age - distance / speed) / FMath::Max(FadeOutTime, 0.01f);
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

	// The ray and impact stay in world space. Only the flash moves with the weapon.
	const FVector cameraLocation = camera->GetCameraLocation();
	const FVector head = start + direction * headDistance;
	const FVector tail = start + direction * FMath::Max(0.0f, headDistance - TrailLength);
	const FVector coreTail = start + direction * FMath::Max(0.0f, headDistance - CoreLength);
	SetSegment(glow, tail, head, GlowRadius, cameraLocation);
	SetSegment(core, coreTail, head, CoreRadius, cameraLocation);
	if (glowMaterial)
	{
		glowMaterial->SetScalarParameterValue(TEXT("Opacity"), fade);
	}
	if (coreMaterial)
	{
		coreMaterial->SetScalarParameterValue(TEXT("Opacity"), fade * fade);
	}

	// A short, stationary burst at the muzzle identifies the shooter on longer shots.
	const float flashFade = FMath::Max(0.0f, 1.0f - age / 0.085f);
	flash->SetVisibility(flashFade > 0.0f);
	flashLight->SetVisibility(flashFade > 0.0f);
	if (flashFade > 0.0f)
	{
		const auto* shooter = Cast<AGNewCommoncar>(GetOwner());
		const FVector muzzle = IsValid(shooter) ? shooter->GetShotMuzzleLocation() : start;
		const FQuat rotation = FRotationMatrix::MakeFromZX(cameraLocation - muzzle, FVector::RightVector).ToQuat();
		const float scale = FlashRadius * (1.0f + flashFade) / planeBaseSize;
		flash->SetWorldTransform(FTransform(rotation, muzzle, FVector(scale)));
		flashLight->SetWorldLocation(muzzle);
		flashLight->SetIntensity(1800.0f * flashFade);
		if (flashMaterial)
		{
			flashMaterial->SetScalarParameterValue(TEXT("Opacity"), flashFade);
		}
	}
}
