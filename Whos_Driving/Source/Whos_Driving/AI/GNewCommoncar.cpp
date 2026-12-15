// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/GNewCommoncar.h"
#include "AI/GAIControllerCommonCar.h"
#include "Components/SkeletalMeshComponent.h"
#include "GEnemyBaseDataAsset.h"
#include "GPlayerCar.h"
#include "Kismet/GameplayStatics.h"
#include "Math/UnrealMathUtility.h"
#include "GGameState.h"
#include "HAL/IConsoleManager.h"
#include "GGIWhosDriving.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Vehicle/Collision/GCarContactSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogChaseImpact, Log, All);

namespace
{
	TAutoConsoleVariable<float> centerOfMassDropVariable(
		TEXT("wd.Car.EnemyCenterOfMassDrop"), -1.0f,
		TEXT("How far, cm, the centre of mass of enemy cars spawned from now on is moved down. Negative: as their data asset says."));

	// Moves the centre of mass of a car body down by drop centimetres (up when negative); its mass and inertia stay as the vehicle setup made them.
	void LowerCenterOfMass(const USkeletalMeshComponent& mesh, float drop)
	{
		const FBodyInstance* body = mesh.GetBodyInstance();
		if (!body || FMath::IsNearlyZero(drop) || !FPhysicsInterface::IsValid(body->GetPhysicsActor()))
		{
			return;
		}

		const FVector down = body->GetUnrealWorldTransform().InverseTransformVectorNoScale(-mesh.GetUpVector());
		FPhysicsCommand::ExecuteWrite(body->GetPhysicsActor(), [&](const FPhysicsActorHandle& actor)
		{
			FTransform center = FPhysicsInterface::GetComTransformLocal_AssumesLocked(actor);
			center.AddToTranslation(down * drop);
			FPhysicsInterface::SetComLocalPose_AssumesLocked(actor, center);
		});
	}
}


// Called when the game starts or when spawned
void AGNewCommoncar::BeginPlay()
{
	Super::BeginPlay();
	TObjectPtr<UGGIWhosDriving> GI = GetWorld()->GetGameInstance<UGGIWhosDriving>();
	baseData = baseDataCoop;
	if (GI)
	{
		if (GI->singlePlayer)
		{
			baseData = baseDataSingle;
			UE_LOG(LogTemp, Error, TEXT("SWITCHING TO SINGLEPLAYER DA in enemy car"));
		}
	}
	maxHp = baseData->MaxHp;
	currentHp = maxHp;
	normalEnemyDropMin = baseData->normalEnemyDropMin;
	normalEnemyDropMax = baseData->normalEnemyDropMax;
	ramMinSpeed = baseData->ramMinSpeed;
	ramBaseDamage = baseData->ramBaseDamage;
	speedDamageMultiplyerMaximum = baseData->speedDamageMultiplyerMaximum;
	USkeletalMesh* targetMesh = baseData->Mesh;
	if (targetMesh)
	{
		// The car body is the root; the seated crew are skeletal meshes too, so don't just take the first one found
		USkeletalMeshComponent* meshComponent = Cast<USkeletalMeshComponent>(GetRootComponent());
		if (!meshComponent)
		{
			meshComponent = FindComponentByClass<USkeletalMeshComponent>();
		}

		if (!meshComponent)
		{
			UE_LOG(LogTemp, Error, TEXT("No skeletal mesh found for enemy"));
			meshComponent = NewObject<USkeletalMeshComponent>(this, USkeletalMeshComponent::StaticClass());
			meshComponent->RegisterComponent();
			meshComponent->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::SnapToTargetIncludingScale);
		}
		meshComponent->SetSkeletalMesh(targetMesh);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load Skeletal Mesh from Data Asset on %s"), *GetName());
	}

	GetMesh()->SetUseCCD(true);
	const float wantedDrop = centerOfMassDropVariable.GetValueOnGameThread();
	centerOfMassDrop = FMath::Max(wantedDrop >= 0.0f ? wantedDrop : baseData->CenterOfMassDrop, 0.0f);
	LowerCenterOfMass(*GetMesh(), centerOfMassDrop);
	UGCarContactSubsystem* contacts = UGCarContactSubsystem::Get(this);
	if (contacts)
	{
		contacts->RegisterCar(*GetMesh(), false);
	}

	if (HasAuthority())
	{
		GetMesh()->SetNotifyRigidBodyCollision(true);
		GetMesh()->OnComponentHit.AddDynamic(this, &AGNewCommoncar::OnChassisHit);
		AGGameState* gameState = GetWorld()->GetGameState<AGGameState>();
		OnDeath.AddDynamic(gameState, &AGGameState::HandleEnemyDeath);
		if (contacts)
		{
			rammedHandle = contacts->OnCarRammed.AddUObject(this, &AGNewCommoncar::OnCarRammed);
		}
	}
}

void AGNewCommoncar::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (UGCarContactSubsystem* contacts = UGCarContactSubsystem::Get(this))
	{
		contacts->OnCarRammed.Remove(rammedHandle);
		contacts->UnregisterCar(*GetMesh());
	}

	Super::EndPlay(endPlayReason);
}

void AGNewCommoncar::OnCarRammed(UPrimitiveComponent* rammer, UPrimitiveComponent* target, float speed)
{
	if (!target || !rammer)
	{
		return;
	}	
	if (!HasAuthority())
	{
		return;
	}
	if (speed <= ramMinSpeed)
	{
		return;
	}
	FVector enemyLoc;
	FVector playerLoc;
	if (rammer == GetMesh())
	{
		return;
	}
	playerLoc = rammer->GetComponentLocation();
	enemyLoc = target->GetComponentLocation();
	float speedMultiplyer = FMath::Atan(speed) * speedDamageMultiplyerMaximum;
	UGameplayStatics::ApplyDamage(this, speedMultiplyer * ramBaseDamage, nullptr, nullptr, nullptr);
}

void AGNewCommoncar::RestoreCenterOfMass()
{
	LowerCenterOfMass(*GetMesh(), -centerOfMassDrop);
	centerOfMassDrop = 0.0f;
}

float AGNewCommoncar::TakePlayerRam()
{
	const float speed = playerRamSpeed;
	playerRamSpeed = 0.0f;
	return speed;
}

bool AGNewCommoncar::HasRecentPlayerContact(const AActor& player) const
{
	// Chaos reports contacts on physics steps; keep a short window across game ticks.
	return lastContactCar.Get() == &player && GetWorld()->GetTimeSeconds() - lastContactTime <= 0.1;
}

bool AGNewCommoncar::HasLandedRam(const AActor& player) const
{
	return bLandedRam && HasRecentPlayerContact(player);
}

void AGNewCommoncar::OnChassisHit(UPrimitiveComponent* hitComponent, AActor* otherActor, UPrimitiveComponent* otherComponent,
	FVector normalImpulse, const FHitResult& hit)
{
	AGPlayerCar* player = Cast<AGPlayerCar>(otherActor);
	if (!player || hitComponent != GetMesh() || otherComponent != player->GetMesh() || normalImpulse.IsNearlyZero())
	{
		return;
	}

	const auto* controller = Cast<AGAIControllerCommonCar>(GetController());
	const EGChaseState state = controller && controller->UsesChaseDriver()
		? controller->GetChaseDriver().GetState() : EGChaseState::Shadow;
	const bool bSide = state == EGChaseState::AttackSlam;
	const bool bRear = state == EGChaseState::AttackShunt;
	const bool bSameContact = HasRecentPlayerContact(*player);
	lastContactCar = player;
	lastContactTime = GetWorld()->GetTimeSeconds();
	bLandedRam &= bSameContact && (bSide || bRear);
	UE_CLOG(state == EGChaseState::BrakeCheck && !bSameContact, LogChaseImpact, Log, TEXT("%s landed brake check"), *GetName());
	if (bLandedRam || (!bSide && !bRear))
	{
		return;
	}

	// Use a real body contact and its planar normal, as in the slam/shunt classifier in Burnout.
	const FVector toPlayer = player->GetActorLocation() - GetActorLocation();
	const FVector normal = hit.ImpactNormal.GetSafeNormal2D();
	const FVector push = FVector::DotProduct(normal, toPlayer) > 0.0 ? normal : -normal;
	const FVector playerForward = player->GetActorForwardVector().GetSafeNormal2D();
	const float alignment = FVector::DotProduct(push, playerForward);
	const float playerMass = otherComponent->GetMass();
	const float hitSpeed = FMath::Abs(FVector::DotProduct(normalImpulse, push)) / FMath::Max(playerMass, 1.0f);
	if (FMath::Abs(hit.ImpactNormal.Z) > 0.6 || (bSide ? FMath::Abs(alignment) > 0.65f : alignment < 0.65f)
		|| hitSpeed < 35.0f)
	{
		return;
	}

	bLandedRam = true;
	// A small extra push makes a deliberate hit readable. Apply it in the COM plane so a side hit
	// can yaw the player at the contact point without adding a vertical kick or roll from the assist.
	const FVector center = otherComponent->GetCenterOfMass();
	FVector point = center + (hit.ImpactPoint - center).GetClampedToMaxSize2D(210.0);
	point.Z = center.Z;
	const float extraSpeed = FMath::Min(hitSpeed * (bSide ? 0.45f : 0.25f), bSide ? 140.0f : 100.0f);
	if (otherComponent->IsSimulatingPhysics())
	{
		otherComponent->AddImpulseAtLocation(push * (playerMass * extraSpeed), point);
	}
	UE_LOG(LogChaseImpact, Log, TEXT("%s landed %s: contact %.0f cm/s, assist %.0f cm/s"),
		*GetName(), bSide ? TEXT("slam") : TEXT("shunt"), hitSpeed, extraSpeed);
}

void AGNewCommoncar::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

}

void AGNewCommoncar::PlayShotSound_Implementation(USoundBase* HitSound)
{
	if (HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSound, GetActorLocation());
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("NO SOUND"));
	}
}

void AGNewCommoncar::PlayMissSound_Implementation(USoundBase* MissSound)
{
	if (MissSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, MissSound, GetActorLocation());
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("NO SOUND"));
	}
}

void AGNewCommoncar::HandleDeath()
{
	if (!HasAuthority())
	{
		return;
	}
	Destroy(true, false);
}

// Applies incoming damage on the server
float AGNewCommoncar::TakeDamage(float damageAmount, FDamageEvent const& damageEvent, AController* eventInstigator, AActor* damageCauser)
{
	if (!HasAuthority())
	{
		return 0.0f;
	}
	if (damageAmount > 0)
	{
		currentHp -= damageAmount;
		UE_LOG(LogTemp, Log, TEXT("damage: %f"), damageAmount);

		UE_LOG(LogTemp, Log, TEXT("hp left: %f / %f"), currentHp, maxHp);
		OnDamaged.Broadcast(FMath::Min(damageAmount,currentHp), myWaveNumber);
		if (currentHp <= 0)
		{
			int32 scrapPrice = FMath::RandRange(normalEnemyDropMin, normalEnemyDropMax);
			OnDeath.Broadcast(scrapPrice);
			HandleDeath();
		}
	}
	return damageAmount;
}
