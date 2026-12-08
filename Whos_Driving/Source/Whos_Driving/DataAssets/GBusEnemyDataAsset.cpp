#include "GBusEnemyDataAsset.h"

UGBusEnemyDataAsset::UGBusEnemyDataAsset()
{
	// The bus sits level with the player car, and has no use for the ramming cars' place ahead of it.
	Chase.FlankLead = 0.0f;
	Chase.AttackStyle = EGChaseAttackStyle::None;
	Chase.BlockTime = 0.0f;

	// A burst: many light shots, a good share of them wide.
	FireRate = 0.12f;
	HitChance = 0.6f;
	MinDamage = 2.0f;
	MaxDamage = 4.0f;
	WheelWeight = 1.0f;
	DoorWeight = 1.0f;
	BaseHealthWeight = 1.0f;
	SteeringWeight = 1.0f;
	EngineWeight = 1.0f;
	ElectronicsWeight = 1.0f;
}

FGChaseProfile UGBusEnemyDataAsset::MakeChaseProfile() const
{
	FGChaseProfile profile = Chase;
	profile.SideClearance = ParallelDistance;
	profile.CatchUpSpeed = ApproachSpeed;

	// The bus waits for its turn behind the player car, never ahead of it.
	profile.HoldLead = -FMath::Abs(Chase.HoldLead);
	return profile;
}

FGBusCycle UGBusEnemyDataAsset::MakeCycle(float deployTime) const
{
	FGBusCycle cycle;
	cycle.attackDuration = AttackDuration;
	cycle.cooldownDuration = CooldownDuration;
	cycle.deployTime = FMath::Max(deployTime, 0.0f);
	return cycle;
}
