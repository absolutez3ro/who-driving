#pragma once

#include "CoreMinimal.h"
#include "AI/Bus/GBusTypes.h"
#include "AI/GNewCommoncar.h"
#include "GBusCar.generated.h"

class UAnimSequence;

// BUS-IK: a minivan with a sliding door on each side and a gun that comes out of the one that faces the player car.
// Put together the way the player car is: the chassis mesh carries the skeleton, and the body parts are separate meshes
// tagged "VehiclePart" that follow its pose. Its doors, gun and wheels are moved by UGBusAnimInstance.
UCLASS()
class WHOS_DRIVING_API AGBusCar : public AGNewCommoncar
{
	GENERATED_BODY()

public:
	static const FName VehiclePartTag;

	void OnConstruction(const FTransform& transform) override;
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Server only. The side is kept while the gun is stowed, so the door that was open is the one that shuts.
	void SetGun(EGBusGunState newState, bool bOnLeftSide, AActor* target);

	// Returns the limited pose even when the target is beyond the mechanical stops.
	bool GetGunAim(FRotator& aim) const;
	bool TryAimAt(const FVector& point) override;

	EGBusGunState GetGunState() const
	{
		return gunState;
	}

	bool IsGunOnLeftSide() const
	{
		return bGunOnLeftSide;
	}

	// Seconds from the moment a door starts to open until the gun is out and may shoot.
	float GetDeployTime() const;

	FVector GetShotMuzzleLocation() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|VFX")
	FName LeftGunMuzzleSocket = TEXT("Muzzle");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|VFX")
	FName RightGunMuzzleSocket = TEXT("Muzzle");

	// Fallback offset from the vehicle centre towards the active door when the skeleton has no muzzle socket.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|VFX", meta = (ClampMin = "0", Units = "cm"))
	float GunMuzzleSideOffset = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> slideDoorLeftOpen;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> slideDoorLeftClose;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> slideDoorRightOpen;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> slideDoorRightClose;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretDeployLeft;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretRetractLeft;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretDeployRight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretRetractRight;

	// Loops while the gun shoots.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretFire;

	// Plays once when the gun stops shooting.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation")
	TObjectPtr<UAnimSequence> turretSpinDown;

	// The gun starts to come out this long after its door has started to open, and the door starts to shut this long
	// after the gun has started to go back in.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bus|Animation", meta = (ClampMin = "0", Units = "s"))
	float turretDeployDelay = 0.6f;

protected:
	void BeginPlay() override;

private:
	void FollowChassisPose();

	UPROPERTY(Replicated)
	EGBusGunState gunState = EGBusGunState::Stowed;

	UPROPERTY(Replicated)
	bool bGunOnLeftSide = true;

	// Clients track the same moving car without streaming world positions every frame.
	UPROPERTY(Replicated)
	TObjectPtr<AActor> gunTarget;

	UPROPERTY(Replicated)
	FVector_NetQuantize10 gunAimOffset = FVector::ZeroVector;
};
