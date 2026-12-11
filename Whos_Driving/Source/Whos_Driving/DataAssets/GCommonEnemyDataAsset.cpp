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

	default:
		return 0.0f;
	}
}

bool UGCommonEnemyDataAsset::IsInHitRange(const FVector& from, const FVector& target) const
{
	return FVector::DistSquared(from, target) <= FMath::Square(hitRange);
}
