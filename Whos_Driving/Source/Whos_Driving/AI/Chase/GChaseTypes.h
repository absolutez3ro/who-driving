#pragma once

#include "CoreMinimal.h"
#include "GChaseTypes.generated.h"

// Which driving logic an enemy car runs.
UENUM(BlueprintType)
enum class EGEnemyDriver : uint8
{
	// The original spline follower.
	Legacy,

	// Keeps pace with the player car and rams it.
	Chase
};

// How a chasing car hits the player car.
UENUM(BlueprintType)
enum class EGChaseAttackStyle : uint8
{
	// Never rams; only keeps its place near the player car.
	None,

	// Pulls alongside and swerves into the side.
	SideSlam,

	// Lines up behind and drives into the rear bumper.
	RearShunt,

	// Picks one of the two for every attack.
	Mixed
};

// What a chasing car is doing right now.
UENUM(BlueprintType)
enum class EGChaseState : uint8
{
	// Too far from the player car to do anything but close the distance.
	Approach,

	// In range; holds its place in a column behind the player car.
	Shadow,

	// Has the turn beside the player car: pulls up to its side and stays there.
	Flank,

	// Swerves into the side of the player car.
	AttackSlam,

	// Gets right behind the player car.
	LineUpShunt,

	// Accelerates into the rear bumper.
	AttackShunt,

	// Has just hit the player car; pulls away to the side.
	Veer,

	// Has been grinding against the player car; slows down and peels off.
	VeerExtreme,

	// Its turn beside the player car is over: drops to the back of the pack along the outside.
	FallBack,

	// Rests after an attack.
	Wait,

	// Has the turn ahead of the player car: overtakes it and holds a place right in front of it, in its way.
	Block,

	// Slows down in front of the player car, leans on its nose and holds it up.
	BrakeCheck
};

// Behaviour of one enemy type in a chase. Distances are centimetres, speeds are centimetres per second.
USTRUCT(BlueprintType)
struct FGChaseProfile
{
	GENERATED_BODY()

	// Where the front of a column sits along the road relative to the player car; negative is behind.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (Units = "cm"))
	float HoldLead = -950.0f;

	// The car reacts to the player car only while it is no further behind than this.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "1000", Units = "cm"))
	float EngageRangeBehind = 6000.0f;

	// The car reacts to the player car only while it is no further ahead than this.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "1000", Units = "cm"))
	float EngageRangeAhead = 4000.0f;

	// Extra speed over the player car while closing a gap inside the engage range.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0", Units = "cm/s"))
	float CatchUpSpeed = 1350.0f;

	// Extra speed over the player car while the car is left behind the engage range.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0", Units = "cm/s"))
	float ChaseSpeedBonus = 2700.0f;

	// Speed given up to the player car while the car is too far ahead.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0", Units = "cm/s"))
	float FallBackSpeed = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxSpeed = 9000.0f;

	// Push, in cm/s², added when the engine or the brakes alone cannot reach the wanted speed. 0 leaves the car stock.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0"))
	float AssistAcceleration = 1600.0f;

	// Sideways grip, in cm/s², the car believes it has. It never steers harder than that, and on road the player car has not
	// driven yet it plans its speed with a share of it. Where the player car has just driven, the car takes a bend as fast
	// as the player car did.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "100"))
	float CornerGrip = 2400.0f;

	// Tyre friction relative to the vehicle's own setup. Has to give the car at least the grip of the player car,
	// or it cannot follow the player car through a bend.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.5", ClampMax = "3"))
	float TyreGrip = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	EGChaseAttackStyle AttackStyle = EGChaseAttackStyle::Mixed;

	// 0 never attacks, 1 attacks at every chance and rests the least afterwards.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float Aggression = 0.85f;

	// Seconds between two decisions to attack while the car is in a place to attack from.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.2", Units = "s"))
	float DecisionInterval = 1.0f;

	// Rest after an attack at aggression 1.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "s"))
	float CooldownMin = 1.0f;

	// Rest after an attack at aggression 0.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "s"))
	float CooldownMax = 4.0f;

	// A slower player car is left alone.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "cm/s"))
	float MinPlayerSpeedToAttack = 600.0f;

	// Speed over the player car at the moment of a rear hit.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "cm/s"))
	float ShuntClosingSpeed = 700.0f;

	// Centre-to-centre gap the car keeps while it runs beside the player car.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "250", Units = "cm"))
	float SideClearance = 400.0f;

	// Centre-to-centre distance at which two cars touch nose to tail.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "100", Units = "cm"))
	float ContactLength = 555.0f;

	// Centre-to-centre distance at which two cars touch side to side.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "50", Units = "cm"))
	float ContactWidth = 220.0f;

	// Where a car sits along the player car while it runs beside it; negative is behind. A hit slightly behind the middle spins the player car.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turn", meta = (Units = "cm"))
	float FlankLead = -100.0f;

	// Seconds a car spends beside the player car before it swaps places with a car from behind.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = "2", Units = "s"))
	float StintTime = 9.0f;

	// Share of its full health a car may lose beside the player car before it drops to the back early. 0: damage does not send it back.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Turn", meta = (ClampMin = "0", ClampMax = "1"))
	float RetreatDamage = 0.25f;

	// Seconds a car spends ahead of the player car, in its way, before it drops to the back. 0: cars never go ahead.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Block", meta = (ClampMin = "0", Units = "s"))
	float BlockTime = 8.0f;

	// Seconds a car runs beside the player car before it may move ahead of it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Block", meta = (ClampMin = "0", Units = "s"))
	float BlockAfter = 4.0f;

	// Where a car sits ahead of the player car while it is in its way, centre to centre.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Block", meta = (ClampMin = "700", Units = "cm"))
	float BlockLead = 1150.0f;

	// Speed the car in front gives up to the player car when it leans back on its nose to hold it up. 0: it never does.
	// Kept below StaggerSpeed, or the car knocks itself out of control on the player car.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Block", meta = (ClampMin = "0", Units = "cm/s"))
	float BrakeCheckSpeed = 200.0f;

	// A hit that changes the car's speed by this much in an instant wrecks it. Its own rams on the player car stay well below. 0: never wrecks.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0", Units = "cm/s"))
	float CrashSpeedChange = 800.0f;

	// A wrecked car tumbles out of control for this long and is then destroyed like a car that was shot.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0", Units = "s"))
	float WreckTime = 2.5f;

	// The player car driving into this one at this speed or faster knocks it out of control.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0", Units = "cm/s"))
	float StaggerSpeed = 250.0f;

	// Seconds the car is out of control after that: weak on the wheel, off the throttle, and wrecked by a lighter hit. 0: it never is.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0", Units = "s"))
	float StaggerTime = 1.2f;

	// Share of its steering and throttle the car has left right after the hit; the rest comes back over StaggerTime.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0", ClampMax = "1"))
	float StaggerControl = 0.3f;

	// Share of CrashSpeedChange that wrecks the car while it is out of control.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crash", meta = (ClampMin = "0.1", ClampMax = "1"))
	float StaggerCrashShare = 0.5f;

	// Sideways distance from the player car to the columns behind it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pack", meta = (ClampMin = "250", Units = "cm"))
	float LaneSpacing = 380.0f;

	// Gap along the road between two rows of the pack.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pack", meta = (ClampMin = "400", Units = "cm"))
	float RowSpacing = 750.0f;

	// The car never plans to drive further than this from the road centre line.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pack", meta = (ClampMin = "0", Units = "cm"))
	float MaxLaneOffset = 1800.0f;

	// A car placed on the map stays parked until the player car is this close along the road. 0: joins the chase at once.
	// Cars made by the enemy spawner always join at once.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0", Units = "cm"))
	float WakeDistance = 15000.0f;

	// Puts a car that was left behind, got stuck or rolled over back on the road behind the player car.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rejoin")
	bool bRejoinWhenLost = true;

	// A car further behind than this counts as left behind.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rejoin", meta = (EditCondition = "bRejoinWhenLost", ClampMin = "3000", Units = "cm"))
	float LeashDistance = 20000.0f;

	// How far behind the player car a returned car appears.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rejoin", meta = (EditCondition = "bRejoinWhenLost", ClampMin = "1500", Units = "cm"))
	float RejoinDistance = 7000.0f;

	// Seconds without movement before a car counts as stuck.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rejoin", meta = (EditCondition = "bRejoinWhenLost", ClampMin = "1", Units = "s"))
	float StuckTime = 4.0f;
};

// What a chasing car knows about the chase this frame, measured along and across the road.
struct FGChaseSituation
{
	// Centimetres along the road from the player car to this car; positive when this car is ahead.
	float lead = 0.0f;

	// Centimetres from the road centre line, positive to the right.
	float playerOffset = 0.0f;
	float ownOffset = 0.0f;

	// Centimetres per second along the road.
	float playerSpeed = 0.0f;
	float ownSpeed = 0.0f;

	// Place in the pack: column 1 runs behind the player car's right side and -1 behind its left, row 0 is the front of a column.
	int32 formationLane = 1;
	int32 formationRow = 0;

	// 1 or -1 while this car has the turn beside the player car on its right or left side, 0 otherwise.
	float flankSide = 0.0f;

	// The pack has given this car the place ahead of the player car.
	bool bBlocks = false;

	// Another car is waiting in the columns to take over the turn.
	bool bReliefWaiting = false;

	// The car has lost enough health during its turn to be sent to the back.
	bool bHurt = false;

	// Only a few cars may ram at once; this one is among them.
	bool bHasAttackSlot = false;

	// Other chasing cars are in the way of a hit from the left, from the right or from behind.
	bool bLeftBlocked = false;
	bool bRightBlocked = false;
	bool bRearBlocked = false;

	bool bTouchingPlayer = false;
	// A physics contact confirmed a side or rear ram this frame.
	bool bRamLanded = false;

	// The road ahead is straight and long enough to commit to a hit.
	bool bRoadAllowsAttack = false;
};

// What the brain asks of the driver this frame.
struct FGChaseCommand
{
	// Centimetres per second along the road.
	float speed = 0.0f;

	// Centimetres from the road centre line, positive to the right.
	float offset = 0.0f;

	// 0 is a calm lane change, 1 is a swerve.
	float steerUrgency = 0.0f;
};
