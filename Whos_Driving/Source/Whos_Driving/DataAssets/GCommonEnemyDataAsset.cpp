// Fill out your copyright notice in the Description page of Project Settings.


#include "GCommonEnemyDataAsset.h"

namespace
{
	// What every enemy shot at before the fire rate of the data asset was used; kept for assets that leave it empty.
	constexpr float enemyDefaultShotInterval = 1.0f;
}

float UGCommonEnemyDataAsset::GetShotInterval() const
{
	return FireRate > 0.0f ? FireRate : enemyDefaultShotInterval;
}

float UGCommonEnemyDataAsset::GetTargetWeight(EGEnemyShotTarget target) const
{
	switch (target)
	{
	case EGEnemyShotTarget::Wheels:
		return WheelWeight;

	case EGEnemyShotTarget::Doors:
		return DoorWeight;

	case EGEnemyShotTarget::Steering:
		return SteeringWeight;

	case EGEnemyShotTarget::Engine:
		return EngineWeight;

	case EGEnemyShotTarget::Electronics:
		return ElectronicsWeight;

	case EGEnemyShotTarget::BaseHealth:
		return BaseHealthWeight;

	case EGEnemyShotTarget::Other:
		return OtherModuleWeight;

	default:
		return 0.0f;
	}
}

FGEnemyAimRule UGCommonEnemyDataAsset::ModuleAim(FName id, EGEnemyShotTarget group) const
{
	if (const auto* rule = ModuleAimOverrides.Find(id))
	{
		return *rule;
	}
	FGEnemyAimRule rule;
	rule.Weight = GetTargetWeight(group);
	return rule;
}

FGEnemyAimRule UGCommonEnemyDataAsset::PlayerAim(int32 seat) const
{
	const auto* rule = SeatAimOverrides.Find(seat);
	return rule ? *rule : CrewAim;
}

bool UGCommonEnemyDataAsset::IsInHitRange(const FVector& from, const FVector& target) const
{
	return hitRange > 0.0f && FVector::DistSquared(from, target) <= FMath::Square(hitRange);
}
