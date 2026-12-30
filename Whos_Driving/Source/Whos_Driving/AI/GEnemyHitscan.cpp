#include "AI/GEnemyHitscan.h"

#include "AI/GNewCommoncar.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GBoxComponent.h"
#include "GCommonEnemyDataAsset.h"
#include "GPlayerCar.h"
#include "GPlayerController.h"
#include "GVehicleCombatComponent.h"
#include "GVehicleModuleComponent.h"
#include "Whos_DrivingCharacter.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemyShot, Log, All);

FGEnemyHitscan::FGEnemyHitscan(AActor& shooter, const FVector& origin, const UGCommonEnemyDataAsset& settings)
	: World(shooter.GetWorld()), Weapon(Cast<AGNewCommoncar>(&shooter)), Origin(origin), Settings(settings),
	  Query(SCENE_QUERY_STAT(EnemyShot), true, &shooter)
{
}

void FGEnemyHitscan::AddTarget(UBoxComponent& box, FGEnemyAimRule rule)
{
	if (rule.Weight > 0 && FMath::IsFinite(rule.Weight) && box.IsQueryCollisionEnabled())
	{
		Targets.Add(FTarget{ &box, rule });
	}
}

void FGEnemyHitscan::GatherTargets(AGPlayerCar& car, FName requiredModule)
{
	TInlineComponentArray<UGBoxComponent*> boxes(&car);
	for (UGBoxComponent* box : boxes)
	{
		const UGVehicleModule* module = car.GetModuleComponent()->FindModule(box->moduleId);
		if (!module || module->IsDestroyed())
		{
			// A detached door must still be selectable for repairs on InteractionTrace.
			Query.AddIgnoredComponent(box);
			continue;
		}
		if (requiredModule.IsNone())
		{
			AddTarget(*box, Settings.ModuleAim(box->moduleId, box->AimGroup));
		}
		else if (box->moduleId == requiredModule)
		{
			AddTarget(*box, FGEnemyAimRule{});
		}
	}

	if (!requiredModule.IsNone())
	{
		return;
	}

	// The driver possesses the vehicle, passengers possess their characters.
	// Resolve both from the current controller context, including players who exited.
	for (auto it = World->GetPlayerControllerIterator(); it; ++it)
	{
		const AGPlayerController* controller = Cast<AGPlayerController>(it->Get());
		AWhos_DrivingCharacter* player = controller ? controller->GetDriverCharacter() : nullptr;
		if (!IsValid(player))
		{
			continue;
		}
		// The movement capsule extends outside the body when standing on the road.
		Query.AddIgnoredComponent(player->GetCapsuleComponent());
		Query.AddIgnoredComponent(player->GetMesh());
		const auto* combat = player->GetCombatComponent();
		if (!combat || combat->GetHealth() <= 0.0f)
		{
			continue;
		}
		auto rule = Settings.PlayerAim(combat->GetSeatIndex());
		// Split the seat's weight between the two animated combat volumes.
		rule.Weight *= 0.5f;
		AddTarget(*player->GetCombatHead(), rule);
		AddTarget(*player->GetCombatBody(), rule);
	}
}

bool FGEnemyHitscan::Trace(const FVector& direction, FHitResult& hit) const
{
	const FVector end = Origin + direction * FMath::Max(0.0f, Settings.hitRange);
	return World->LineTraceSingleByChannel(hit, Origin, end, ECC_GameTraceChannel6, Query);
}

bool FGEnemyHitscan::VisiblePoint(const UBoxComponent& box, FVector& point) const
{
	if (!Settings.IsInHitRange(Origin, box.Bounds.GetBox().GetClosestPointTo(Origin)))
	{
		return false;
	}
	auto visible = [&](const FVector& candidate)
	{
		FHitResult hit;
		const FVector direction = (candidate - Origin).GetSafeNormal();
		if (!direction.IsNearlyZero() && Trace(direction, hit)
			&& hit.GetComponent() == &box && (!Weapon || Weapon->TryAimAt(candidate)))
		{
			point = candidate;
			return true;
		}
		return false;
	};

	if (visible(box.GetComponentLocation()))
	{
		return true;
	}
	for (const FVector& offset : Settings.ExtraAimPoints)
	{
		const FVector local = offset.BoundToCube(1.0) * box.GetUnscaledBoxExtent();
		if (visible(box.GetComponentTransform().TransformPosition(local)))
		{
			return true;
		}
	}
	return false;
}

bool FGEnemyHitscan::FindAim(FVector& point) const
{
	if (Settings.hitRange <= 0 || !FMath::IsFinite(Settings.hitRange))
	{
		return false;
	}

	// Weighted draws without replacement. Stop probing as soon as a visible target is found.
	auto pending = Targets;
	while (!pending.IsEmpty())
	{
		int32 tier = MIN_int32;
		double total = 0;
		for (const FTarget& target : pending)
		{
			if (target.Rule.Priority > tier)
			{
				tier = target.Rule.Priority;
				total = 0;
			}
			if (target.Rule.Priority == tier)
			{
				total += target.Rule.Weight;
			}
		}
		double roll = FMath::FRand() * total;
		int32 chosen = INDEX_NONE;
		for (int32 i = 0; i < pending.Num(); ++i)
		{
			if (pending[i].Rule.Priority == tier)
			{
				chosen = i;
				roll -= pending[i].Rule.Weight;
				if (roll <= 0)
				{
					break;
				}
			}
		}
		if (VisiblePoint(*pending[chosen].Box, point))
		{
			return true;
		}
		pending.RemoveAtSwap(chosen, EAllowShrinking::No);
	}
	return false;
}

bool FGEnemyHitscan::Fire(AGNewCommoncar& shooter, AGPlayerCar& car, const UGCommonEnemyDataAsset& settings,
	FName requiredModule, float scriptedDamage)
{
	if (!shooter.HasAuthority())
	{
		return false;
	}
	const FVector muzzle = shooter.GetShotMuzzleLocation();
	FGEnemyHitscan shot(shooter, muzzle, settings);
	shot.GatherTargets(car, requiredModule);
	FVector aim;
	if (!shot.FindAim(aim))
	{
		UE_LOG(LogEnemyShot, Verbose, TEXT("%s no exposed target (%d candidates)"), *shooter.GetName(), shot.Targets.Num());
		return false;
	}

	const bool scripted = !requiredModule.IsNone();
	FVector direction = (aim - muzzle).GetSafeNormal();
	if (!scripted && settings.HitChance < 1.0f && FMath::FRand() >= settings.HitChance)
	{
		direction = FMath::VRandCone(direction, FMath::DegreesToRadians(FMath::Clamp(settings.SpreadDegrees, 0.f, 90.f)));
	}

	FHitResult hit;
	const bool blocked = shot.Trace(direction, hit);
	const FVector endpoint = blocked ? hit.ImpactPoint : hit.TraceEnd;
	const float damage = scripted ? scriptedDamage : FMath::FRandRange(settings.MinDamage, settings.MaxDamage);
	bool damaged = false;
	if (blocked && damage > 0.f && FMath::IsFinite(damage))
	{
		if (auto* box = Cast<UGBoxComponent>(hit.GetComponent()); box && hit.GetActor() == &car)
		{
			car.DamageModule(box->moduleId, damage);
			damaged = true;
		}
		else if (auto* player = Cast<AWhos_DrivingCharacter>(hit.GetActor()))
		{
			if (hit.GetComponent() == player->GetCombatHead() || hit.GetComponent() == player->GetCombatBody())
			{
				damaged = player->GetCombatComponent()->ApplyExposedDamage(damage) > 0.f;
			}
		}
	}

	UE_LOG(LogEnemyShot, Verbose, TEXT("%s hit=%s.%s damage=%.2f distance=%.0f"),
		*shooter.GetName(), *GetNameSafe(hit.GetActor()), *GetNameSafe(hit.GetComponent()),
		damaged ? damage : 0.f, FVector::Dist(muzzle, endpoint));
	shooter.MulticastShotFired(endpoint);
	if (damaged && settings.HitSound)
	{
		shooter.PlayShotSound(settings.HitSound);
	}
	else if (!damaged && settings.MissSound)
	{
		shooter.PlayMissSound(settings.MissSound);
	}
	return true;
}
