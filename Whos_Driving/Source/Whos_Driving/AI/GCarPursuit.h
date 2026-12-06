#pragma once

#include "CoreMinimal.h"
#include "GCarPursuit.generated.h"

class AWheeledVehiclePawn;
class USplineComponent;

UENUM(BlueprintType)
enum class EGRamPattern : uint8
{
	None,
	Rear,
	Side,
	Alternate
};

USTRUCT(BlueprintType)
struct FGCarPursuitSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit")
	EGRamPattern RamPattern = EGRamPattern::Alternate;

	/** Centre-to-centre gap outside an attack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "600", Units = "cm"))
	float FollowDistance = 1150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "0", Units = "cm/s"))
	float CatchUpSpeed = 1450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxSpeed = 5500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "0", Units = "cm/s"))
	float RamSpeedBonus = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "0.5", Units = "s"))
	float RamCooldown = 5.f;

	/** Maximum distance of the car centre from the route during a manoeuvre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pursuit", meta = (ClampMin = "0", Units = "cm"))
	float MaxLaneOffset = 1800.f;
};

// All distances are in cm along/across the road. Positive Gap means the player leads.
struct FGPursuitFrame
{
	float Gap = 0.f;
	float PlayerSpeed = 0.f;
	float PlayerOffset = 0.f;
	float CarOffset = 0.f;
	bool bCanAttack = false;
};

struct FGPursuitTarget
{
	float Speed;
	float Offset;
};

class FGCarPursuit
{
public:
	enum class EPhase : uint8 { Follow, Flank, Ram, Recover };

	void Drive(AWheeledVehiclePawn& Car, const AActor& Player, const USplineComponent& Road,
		const FGCarPursuitSettings& Settings, float DeltaTime);
	FGPursuitTarget Update(const FGPursuitFrame& Frame, const FGCarPursuitSettings& Settings, float DeltaTime);
	static float RoadGap(float CarDistance, float PlayerDistance, float Length, bool bLoop);
	EPhase GetPhase() const { return Phase; }

private:
	void Enter(EPhase Next);

	EPhase Phase = EPhase::Follow;
	float PhaseTime = 0.f;
	float ApproachSide = 0.f;
	float Side = 0.f;
	bool bNextSide = false;
	float Steering = 0.f;
};
