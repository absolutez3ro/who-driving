#include "AI/Bus/GBusCar.h"

#include "AI/Bus/GBusAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"

const FName AGBusCar::VehiclePartTag(TEXT("VehiclePart"));

// The engine's replication macros name this parameter.
void AGBusCar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGBusCar, gunState);
	DOREPLIFETIME(AGBusCar, bGunOnLeftSide);
}

void AGBusCar::OnConstruction(const FTransform& transform)
{
	Super::OnConstruction(transform);
	FollowChassisPose();
}

void AGBusCar::BeginPlay()
{
	// The base class puts the chassis mesh from the data asset on.
	Super::BeginPlay();
	FollowChassisPose();
	GetMesh()->SetAnimInstanceClass(UGBusAnimInstance::StaticClass());
}

void AGBusCar::FollowChassisPose()
{
	TInlineComponentArray<USkeletalMeshComponent*> parts;
	GetComponents(parts);
	for (USkeletalMeshComponent* part : parts)
	{
		if (part != GetMesh() && part->ComponentHasTag(VehiclePartTag))
		{
			part->SetLeaderPoseComponent(GetMesh(), true, false);
			part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void AGBusCar::SetGun(EGBusGunState newState, bool bOnLeftSide)
{
	if (!HasAuthority())
	{
		return;
	}

	gunState = newState;
	if (newState != EGBusGunState::Stowed)
	{
		bGunOnLeftSide = bOnLeftSide;
	}
}

float AGBusCar::GetDeployTime() const
{
	const float leftTime = turretDeployLeft ? turretDeployLeft->GetPlayLength() : 0.0f;
	const float rightTime = turretDeployRight ? turretDeployRight->GetPlayLength() : 0.0f;
	return turretDeployDelay + FMath::Max(leftTime, rightTime);
}
