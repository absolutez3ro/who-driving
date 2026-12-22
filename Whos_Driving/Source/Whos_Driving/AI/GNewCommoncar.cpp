// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/GNewCommoncar.h"
#include "AI/GAIControllerCommonCar.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/World.h"
#include "GEnemyBaseDataAsset.h"
#include "GPlayerCar.h"
#include "Kismet/GameplayStatics.h"
#include "Math/UnrealMathUtility.h"
#include "GGameState.h"
#include "HAL/IConsoleManager.h"
#include "GGIWhosDriving.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Vehicle/Collision/GCarContactSubsystem.h"
#include "NiagaraFunctionLibrary.h"
#include "VFX/GEnemyTracer.h"

DEFINE_LOG_CATEGORY_STATIC(LogChaseImpact, Log, All);

namespace
{
	TAutoConsoleVariable<float> centerOfMassDropVariable(
		TEXT("wd.Car.EnemyCenterOfMassDrop"), -1.0f,
		TEXT("How far, cm, the centre of mass of enemy cars spawned from now on is moved down. Negative: as their data asset says."));

	// Side hits on a low, wide hull have little roll inertia compared to the lateral grip of a chasing car.
	constexpr float chaseRollInertiaScale = 1.35f;
	constexpr float chasePitchInertiaScale = 1.10f;

	// One-time upright spawn placement: matches the suspension's static droop within a few centimetres of sag.
	constexpr float spawnRestSag = 2.5f;
	constexpr float spawnUprightMinZ = 0.95f;
	constexpr float spawnMinLift = 1.0f;
	constexpr float spawnGroundTraceUp = 10.0f;
	constexpr float spawnGroundTraceDown = 60.0f;
}


AGNewCommoncar::AGNewCommoncar()
{
	TracerClass = AGEnemyTracer::StaticClass();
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
		if (meshComponent->GetSkeletalMeshAsset() != targetMesh)
		{
			meshComponent->SetSkeletalMesh(targetMesh);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load Skeletal Mesh from Data Asset on %s"), *GetName());
	}

	GetMesh()->SetUseCCD(true);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	physicsCreatedHandle = GetMesh()->RegisterOnPhysicsCreatedDelegate(FOnSkelMeshPhysicsCreated::CreateUObject(this, &AGNewCommoncar::OnMeshPhysicsCreated));
	boneTransformsFinalizedHandle = GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &AGNewCommoncar::OnBoneTransformsFinalized));
	RestoreWheelQueryHitboxes();

	CacheOriginalMassProperties();
	const float wantedDrop = centerOfMassDropVariable.GetValueOnGameThread();
	centerOfMassDrop = FMath::Max(wantedDrop >= 0.0f ? wantedDrop : baseData->CenterOfMassDrop, 0.0f);
	ApplyBodyMassProperties(centerOfMassDrop, false);
	bPhysicsFixupPending = false;
	if (HasAuthority())
	{
		TryAdjustInitialSpawnHeight();
	}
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
		if (gameState)
		{
			OnDeath.AddDynamic(gameState, &AGGameState::HandleEnemyDeath);
		}
		if (contacts)
		{
			rammedHandle = contacts->OnCarRammed.AddUObject(this, &AGNewCommoncar::OnCarRammed);
		}
	}
}

void AGNewCommoncar::EndPlay(const EEndPlayReason::Type endPlayReason)
{
	if (GetMesh() && physicsCreatedHandle.IsValid())
	{
		GetMesh()->UnregisterOnPhysicsCreatedDelegate(physicsCreatedHandle);
		physicsCreatedHandle.Reset();
	}
	if (GetMesh() && boneTransformsFinalizedHandle.IsValid())
	{
		GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(boneTransformsFinalizedHandle);
		boneTransformsFinalizedHandle.Reset();
	}
	bPhysicsFixupPending = false;

	if (UGCarContactSubsystem* contacts = UGCarContactSubsystem::Get(this))
	{
		contacts->OnCarRammed.Remove(rammedHandle);
		contacts->UnregisterCar(*GetMesh());
	}

	Super::EndPlay(endPlayReason);
}

void AGNewCommoncar::OnMeshPhysicsCreated()
{
	// Chaos's RecreatePhysicsState runs from this same broadcast after our handler and resets wheel channels and COM.
	bPhysicsFixupPending = true;
}

void AGNewCommoncar::RestoreWheelQueryHitboxes()
{
	USkeletalMeshComponent* mesh = GetMesh();
	const UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	const UPhysicsAsset* physicsAsset = mesh ? mesh->GetPhysicsAsset() : nullptr;
	if (!mesh || !wheels || !physicsAsset)
	{
		return;
	}

	for (const FChaosWheelSetup& setup : wheels->WheelSetups)
	{
		const int32 bodyIndex = physicsAsset->FindBodyIndex(setup.BoneName);
		if (bodyIndex == INDEX_NONE || !mesh->Bodies.IsValidIndex(bodyIndex) || !mesh->Bodies[bodyIndex])
		{
			continue;
		}

		FBodyInstance* wheelBody = mesh->Bodies[bodyIndex];
		wheelBody->SetResponseToChannel(ECC_Visibility, ECR_Block);
		wheelBody->SetInstanceSimulatePhysics(false);
	}
}

void AGNewCommoncar::OnBoneTransformsFinalized()
{
	SyncWheelQueryBodies();
}

void AGNewCommoncar::SyncWheelQueryBodies()
{
	USkeletalMeshComponent* mesh = GetMesh();
	const UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	const UPhysicsAsset* physicsAsset = mesh ? mesh->GetPhysicsAsset() : nullptr;
	if (!mesh || !mesh->IsRegistered() || !wheels || !physicsAsset)
	{
		return;
	}

	for (const FChaosWheelSetup& setup : wheels->WheelSetups)
	{
		const int32 bodyIndex = physicsAsset->FindBodyIndex(setup.BoneName);
		if (bodyIndex == INDEX_NONE || !mesh->Bodies.IsValidIndex(bodyIndex))
		{
			continue;
		}

		FBodyInstance* wheelBody = mesh->Bodies[bodyIndex];
		// GetCollisionEnabled() without the flag returns the owner skeletal mesh collision override by default
		// (BodyInstance.cpp:939), which would wrongly skip all four wheels here.
		if (!wheelBody || !wheelBody->IsValidBodyInstance()
			|| wheelBody->GetCollisionEnabled(false) != ECollisionEnabled::QueryOnly
			|| wheelBody->IsInstanceSimulatingPhysics())
		{
			continue;
		}

		const FTransform boneWorld = mesh->GetSocketTransform(setup.BoneName, RTS_World);
		if (!boneWorld.IsValid())
		{
			continue;
		}
		wheelBody->SetBodyTransform(boneWorld, ETeleportType::TeleportPhysics, false);
	}
}

void AGNewCommoncar::TryAdjustInitialSpawnHeight()
{
	if (bInitialSpawnHeightChecked)
	{
		return;
	}
	bInitialSpawnHeightChecked = true;

	UWorld* world = GetWorld();
	USkeletalMeshComponent* mesh = GetMesh();
	UChaosWheeledVehicleMovementComponent* wheels = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	USkinnedAsset* skinnedAsset = mesh ? mesh->GetSkinnedAsset() : nullptr;
	if (!HasAuthority() || !world || !mesh || !wheels || !skinnedAsset)
	{
		return;
	}

	if (GetActorUpVector().Z < spawnUprightMinZ)
	{
		return;
	}

	const FReferenceSkeleton& ref = skinnedAsset->GetRefSkeleton();
	const TArray<FTransform>& localPose = ref.GetRefBonePose();
	TArray<FTransform> componentPose;
	componentPose.SetNum(localPose.Num());
	for (int32 index = 0; index < localPose.Num(); ++index)
	{
		const int32 parent = ref.GetParentIndex(index);
		componentPose[index] = parent >= 0 ? localPose[index] * componentPose[parent] : localPose[index];
	}

	float targetGap = MAX_flt;
	for (int32 index = 0; index < wheels->WheelSetups.Num(); ++index)
	{
		const FChaosWheelSetup& setup = wheels->WheelSetups[index];
		const UChaosVehicleWheel* wheel = wheels->Wheels.IsValidIndex(index) && wheels->Wheels[index]
			? wheels->Wheels[index].Get()
			: (setup.WheelClass ? setup.WheelClass->GetDefaultObject<UChaosVehicleWheel>() : nullptr);
		const int32 boneIndex = ref.FindBoneIndex(setup.BoneName);
		if (!wheel || boneIndex == INDEX_NONE)
		{
			continue;
		}

		const float wheelGap = wheel->WheelRadius + wheel->SuspensionMaxDrop
			- static_cast<float>(componentPose[boneIndex].GetLocation().Z) - spawnRestSag;
		targetGap = FMath::Min(targetGap, wheelGap);
	}

	if (targetGap == MAX_flt || targetGap <= 0.0f)
	{
		return;
	}

	const FVector location = GetActorLocation();
	const FCollisionQueryParams queryParams(SCENE_QUERY_STAT(EnemySpawnGround), false, this);
	FHitResult groundHit;
	if (!world->LineTraceSingleByObjectType(groundHit,
		location + FVector(0.0, 0.0, spawnGroundTraceUp),
		location - FVector(0.0, 0.0, spawnGroundTraceDown),
		FCollisionObjectQueryParams(ECC_WorldStatic), queryParams)
		|| groundHit.bStartPenetrating)
	{
		return;
	}

	const float currentGap = static_cast<float>(location.Z - groundHit.ImpactPoint.Z);
	const float lift = targetGap - currentGap;
	if (lift <= spawnMinLift)
	{
		return;
	}

	// Never lift into an overpass or ceiling: check the chassis volume above wheel height at the destination.
	const FBox meshBounds = skinnedAsset->GetBounds().GetBox();
	const double boxBottomZ = FMath::Max(10.0, static_cast<double>(meshBounds.Min.Z) + 8.0);
	if (meshBounds.Max.Z > boxBottomZ)
	{
		const FVector boxCenterLocal(
			meshBounds.GetCenter().X,
			meshBounds.GetCenter().Y,
			(boxBottomZ + meshBounds.Max.Z) * 0.5);
		const FVector boxHalfExtents(
			FMath::Max(10.0, static_cast<double>(meshBounds.GetExtent().X) * 0.85),
			FMath::Max(10.0, static_cast<double>(meshBounds.GetExtent().Y) * 0.85),
			(meshBounds.Max.Z - boxBottomZ) * 0.5);
		const FVector targetLocation = location + FVector(0.0, 0.0, lift);
		if (world->OverlapBlockingTestByChannel(targetLocation + GetActorRotation().RotateVector(boxCenterLocal),
			GetActorQuat(), ECC_WorldStatic, FCollisionShape::MakeBox(boxHalfExtents), queryParams))
		{
			return;
		}
	}

	SetActorLocation(location + FVector(0.0, 0.0, lift), false, nullptr, ETeleportType::TeleportPhysics);
}

void AGNewCommoncar::CacheOriginalMassProperties()
{
	const FBodyInstance* body = GetMesh() ? GetMesh()->GetBodyInstance() : nullptr;
	if (!body || bHasOriginalMassProperties || !FPhysicsInterface::IsValid(body->GetPhysicsActor()))
	{
		return;
	}

	FPhysicsCommand::ExecuteWrite(body->GetPhysicsActor(), [&](const FPhysicsActorHandle& actor)
	{
		originalComLocal = FPhysicsInterface::GetComTransformLocal_AssumesLocked(actor);
		originalInertiaTensor = FPhysicsInterface::GetLocalInertiaTensor_AssumesLocked(actor);
	});
	bHasOriginalMassProperties = true;
}

bool AGNewCommoncar::ApplyBodyMassProperties(float drop, bool bRestore)
{
	USkeletalMeshComponent* mesh = GetMesh();
	FBodyInstance* body = mesh ? mesh->GetBodyInstance() : nullptr;
	if (!body || !FPhysicsInterface::IsValid(body->GetPhysicsActor()))
	{
		return false;
	}

	if (!bHasOriginalMassProperties)
	{
		CacheOriginalMassProperties();
	}
	if (!bHasOriginalMassProperties)
	{
		return false;
	}

	const FVector down = mesh->GetComponentTransform().InverseTransformVectorNoScale(-mesh->GetUpVector());
	const float inertiaRollScale = bRestore ? 1.0f : chaseRollInertiaScale;
	const float inertiaPitchScale = bRestore ? 1.0f : chasePitchInertiaScale;
	FPhysicsCommand::ExecuteWrite(body->GetPhysicsActor(), [&](const FPhysicsActorHandle& actor)
	{
		FTransform center = originalComLocal;
		if (!bRestore)
		{
			center.AddToTranslation(down * drop);
		}
		FPhysicsInterface::SetComTransformLocal_AssumesLocked(actor, center);
		FPhysicsInterface::SetLocalInertiaTensor_AssumesLocked(actor,
			originalInertiaTensor * FVector(inertiaRollScale, inertiaPitchScale, 1.0f));
	});
	return true;
}

void AGNewCommoncar::OnCarRammed(UPrimitiveComponent* rammer, UPrimitiveComponent* target, float speed)
{
	if (!target || !rammer)
	{
		return;
	}	
	if (!HasAuthority() || speed <= ramMinSpeed || rammer == GetMesh() || target != GetMesh())
	{
		return;
	}
	FVector enemyLoc;
	FVector playerLoc;
	playerLoc = rammer->GetComponentLocation();
	enemyLoc = target->GetComponentLocation();
	float speedMultiplyer = FMath::Atan(speed) * speedDamageMultiplyerMaximum;
	UGameplayStatics::ApplyDamage(this, speedMultiplyer * ramBaseDamage, nullptr, nullptr, nullptr);
}

void AGNewCommoncar::RestoreCenterOfMass()
{
	if (ApplyBodyMassProperties(0.0f, true))
	{
		centerOfMassDrop = 0.0f;
	}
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

	if (bPhysicsFixupPending)
	{
		bPhysicsFixupPending = false;
		RestoreWheelQueryHitboxes();
		if (bHasOriginalMassProperties && centerOfMassDrop > 0.0f)
		{
			bHasOriginalMassProperties = false;
			CacheOriginalMassProperties();
			ApplyBodyMassProperties(centerOfMassDrop, false);
		}
	}
}

FVector AGNewCommoncar::GetShotMuzzleLocation() const
{
	const USkeletalMeshComponent* mesh = GetMesh();
	if (mesh && !TracerMuzzleSocket.IsNone() && mesh->DoesSocketExist(TracerMuzzleSocket))
	{
		return mesh->GetSocketLocation(TracerMuzzleSocket);
	}
	return GetActorTransform().TransformPosition(TracerMuzzleOffset);
}

void AGNewCommoncar::MulticastShotFired_Implementation(FVector_NetQuantize target)
{
	UWorld* world = GetWorld();
	if (!world || GetNetMode() == NM_DedicatedServer || !TracerClass)
	{
		return;
	}

	FActorSpawnParameters spawnParameters;
	spawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector muzzle = GetShotMuzzleLocation();
	if (AGEnemyTracer* tracer = world->SpawnActor<AGEnemyTracer>(
		TracerClass, muzzle, FRotator::ZeroRotator, spawnParameters))
	{
		tracer->InitializeShot(muzzle, target);
	}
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
			// The car is destroyed this frame. Send the one-shot on the persistent game state.
			if (auto* state = GetWorld()->GetGameState<AGGameState>())
			{
				state->PlayEnemyExplosion(GetActorLocation());
			}
			OnDeath.Broadcast(scrapPrice);
			HandleDeath();
		}
	}
	return damageAmount;
}
