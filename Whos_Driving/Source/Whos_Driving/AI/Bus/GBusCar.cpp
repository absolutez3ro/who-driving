#include "AI/Bus/GBusCar.h"

#include "AI/Bus/GBusAnimInstance.h"
#include "AI/Bus/GBusAim.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"

const FName AGBusCar::VehiclePartTag(TEXT("VehiclePart"));

// The engine's replication macros name this parameter.
void AGBusCar::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGBusCar, gunState);
	DOREPLIFETIME(AGBusCar, gunTarget);
	DOREPLIFETIME(AGBusCar, gunAimOffset);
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

FVector AGBusCar::GetShotMuzzleLocation() const
{
	const USkeletalMeshComponent* mesh = GetMesh();
	if (mesh)
	{
		const FName sideSocket = bGunOnLeftSide ? LeftGunMuzzleSocket : RightGunMuzzleSocket;
		if (!sideSocket.IsNone() && mesh->DoesSocketExist(sideSocket))
		{
			return mesh->GetSocketLocation(sideSocket);
		}
		if (!TracerMuzzleSocket.IsNone() && mesh->DoesSocketExist(TracerMuzzleSocket))
		{
			return mesh->GetSocketLocation(TracerMuzzleSocket);
		}
	}

	FVector fallback = TracerMuzzleOffset;
	fallback.Y += bGunOnLeftSide ? -FMath::Abs(GunMuzzleSideOffset) : FMath::Abs(GunMuzzleSideOffset);
	return GetActorTransform().TransformPosition(fallback);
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

bool AGBusCar::GetGunAim(FRotator& aim) const
{
	aim = FRotator::ZeroRotator;
	if (!IsValid(gunTarget) || !GetMesh())
	{
		return false;
	}

	const FVector point = gunTarget->GetActorTransform().TransformPosition(gunAimOffset);
	return GBusAim::Solve(GetMesh()->GetComponentTransform().InverseTransformPosition(point), bGunOnLeftSide, aim);
}

bool AGBusCar::TryAimAt(const FVector& point)
{
	FRotator aim;
	if (!IsValid(gunTarget) || !GetMesh() ||
		!GBusAim::Solve(GetMesh()->GetComponentTransform().InverseTransformPosition(point), bGunOnLeftSide, aim))
	{
		return false;
	}
	gunAimOffset = gunTarget->GetActorTransform().InverseTransformPosition(point);
	return true;
}

void AGBusCar::SetGun(EGBusGunState newState, bool bOnLeftSide, AActor* target)
{
	if (!HasAuthority())
	{
		return;
	}

	gunState = newState;
	if (newState != EGBusGunState::Stowed)
	{
		bGunOnLeftSide = bOnLeftSide;
		if (IsValid(target) && target->GetRootComponent() &&
			(gunTarget != target || newState == EGBusGunState::Deployed))
		{
			gunAimOffset = target->GetActorTransform().InverseTransformPosition(target->GetRootComponent()->Bounds.Origin);
		}
		gunTarget = target;
	}
}

float AGBusCar::GetDeployTime() const
{
	const float leftTime = turretDeployLeft ? turretDeployLeft->GetPlayLength() : 0.0f;
	const float rightTime = turretDeployRight ? turretDeployRight->GetPlayLength() : 0.0f;
	return turretDeployDelay + FMath::Max(leftTime, rightTime);
}
