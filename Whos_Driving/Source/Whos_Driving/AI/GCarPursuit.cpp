#include "AI/GCarPursuit.h"

#include "ChaosVehicleMovementComponent.h"
#include "Components/SplineComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "AI/GNewCommoncar.h"
#include "WheeledVehiclePawn.h"

float FGCarPursuit::RoadGap(float CarDistance, float PlayerDistance, float Length, bool bLoop)
{
	const float Gap = PlayerDistance - CarDistance;
	if (bLoop && FMath::Abs(Gap) > Length * 0.5f)
	{
		return Gap - FMath::Sign(Gap) * Length;
	}
	return Gap;
}

void FGCarPursuit::Enter(EPhase Next)
{
	Phase = Next;
	PhaseTime = 0.f;
}

FGPursuitTarget FGCarPursuit::Update(const FGPursuitFrame& Frame, const FGCarPursuitSettings& Settings, float DeltaTime)
{
	PhaseTime += DeltaTime;
	const float Gap = Frame.Gap;
	const float Across = Frame.CarOffset - Frame.PlayerOffset;
	const float Limit = Settings.MaxLaneOffset;
	constexpr float PassingSpace = 310.f;
	if (ApproachSide == 0.f)
	{
		ApproachSide = Frame.CarOffset >= 0.f ? 1.f : -1.f;
		bNextSide = FMath::Abs(Frame.CarOffset) > 500.f;
	}
	const bool bAttackAllowed = Frame.bCanAttack && Frame.PlayerSpeed > 400.f
		&& Settings.RamPattern != EGRamPattern::None && FMath::Abs(Frame.PlayerOffset) <= Limit;

	// Hold a position relative to the player, then commit only while the cars are aligned.
	if (Phase == EPhase::Recover && PhaseTime >= Settings.RamCooldown)
	{
		Enter(EPhase::Follow);
	}
	if (Phase == EPhase::Follow && bAttackAllowed && PhaseTime >= 0.65f
		&& Gap >= 700.f && Gap <= 1650.f)
	{
		const bool bFlank = Settings.RamPattern == EGRamPattern::Side
			|| (Settings.RamPattern == EGRamPattern::Alternate && bNextSide);
		// Prefer the side we're already on unless it would drive us off the road.
		Side = FMath::Abs(Across) > 90.f ? FMath::Sign(Across) : (Frame.PlayerOffset > 0.f ? -1.f : 1.f);
		if (FMath::Abs(Frame.PlayerOffset + Side * PassingSpace) > Limit)
		{
			Side = -Side;
		}
		if (bFlank && FMath::Abs(Frame.PlayerOffset + Side * PassingSpace) <= Limit)
		{
			Enter(EPhase::Flank);
			bNextSide = false;
		}
		else if (Settings.RamPattern != EGRamPattern::Side && FMath::Abs(Across) < 140.f)
		{
			Side = 0.f;
			Enter(EPhase::Ram);
			bNextSide = true;
		}
	}

	if (Phase == EPhase::Flank)
	{
		if (!bAttackAllowed || PhaseTime > 5.f || Gap < -250.f || Gap > 2400.f
			|| FMath::Abs(Frame.PlayerOffset + Side * PassingSpace) > Limit)
		{
			Enter(EPhase::Recover);
		}
		else if (Gap < 320.f && Side * Across > 195.f && Side * Across < 500.f)
		{
			Enter(EPhase::Ram);
		}
	}
	if (Phase == EPhase::Ram)
	{
		const bool bRear = Side == 0.f;
		// The current car bodies touch at about 5.55 m nose-to-tail and 2.2 m side-to-side.
		const bool bClose = bRear ? Gap < 565.f : Side * Across < 225.f;
		if (!bAttackAllowed || Gap > 2100.f || Gap < -260.f || PhaseTime > (bRear ? 2.6f : 1.15f)
			|| (bClose && PhaseTime > 0.12f))
		{
			Enter(EPhase::Recover);
		}
	}

	float DesiredGap = Settings.FollowDistance;
	float Offset = Frame.PlayerOffset;
	if (Phase == EPhase::Follow && Settings.RamPattern != EGRamPattern::None && PhaseTime >= 0.65f
		&& Frame.PlayerSpeed > 400.f && Gap > 1650.f)
	{
		DesiredGap = FMath::Min(DesiredGap, 1150.f);
	}
	// Keep the two approach lanes separate. Only line up behind the player at close range.
	if (Phase == EPhase::Follow || Phase == EPhase::Recover)
	{
		const float Blend = FMath::Clamp((Gap - 1150.f) / 1050.f, 0.f, 1.f);
		Offset += ApproachSide * PassingSpace * Blend;
	}
	if (Phase == EPhase::Flank)
	{
		Offset += Side * PassingSpace;
		// Stay behind until there's lateral clearance to pull alongside.
		DesiredGap = Side * Across < 225.f ? 850.f : -200.f;
	}
	else if (Phase == EPhase::Recover && Side != 0.f && Gap < 600.f)
	{
		Offset += Side * PassingSpace;
	}
	else if (Phase == EPhase::Ram)
	{
		Offset -= Side * 160.f;
		DesiredGap = 0.f;
	}
	else if (Gap < 590.f && Phase == EPhase::Follow)
	{
		// Cars placed ahead on the map leave a lane for the approaching player.
		Offset += (Across >= 0.f ? 1.f : -1.f) * PassingSpace;
	}

	// Correct the gap in roughly 1.5 s. An overtaking car yields until the player passes.
	float Correction = FMath::Clamp((Gap - DesiredGap) * 0.7f, -1250.f, Settings.CatchUpSpeed);
	if (Phase == EPhase::Ram && Side == 0.f)
	{
		Correction = Settings.RamSpeedBonus;
	}
	const float Activation = FMath::Clamp((Gap + 7500.f) / 4000.f, 0.f, 1.f);
	const float Speed = Activation * FMath::Clamp(Frame.PlayerSpeed + Correction, 0.f, Settings.MaxSpeed);
	return {Speed, FMath::Clamp(Offset, -Limit, Limit)};
}

// Leave braking room for the next pursuer in our lane, even when several waves overlap.
static float GetTrafficSpeedLimit(const AWheeledVehiclePawn& Car, const FVector& Direction)
{
	float Limit = MAX_flt;
	for (auto It = Car.GetWorld()->GetControllerIterator(); It; ++It)
	{
		const AController* Controller = It->Get();
		const AGNewCommoncar* Other = Controller ? Cast<AGNewCommoncar>(Controller->GetPawn()) : nullptr;
		if (!Other || Other == &Car)
		{
			continue;
		}
		const FVector Delta = Other->GetActorLocation() - Car.GetActorLocation();
		const float Along = FVector::DotProduct(Delta, Direction);
		if (Along > 0.f && Along < 2100.f && FMath::Abs(Delta.Z) < 250.f
			&& FMath::Abs(FVector::CrossProduct(Direction, Delta).Z) < 285.f)
		{
			const float Speed = FVector::DotProduct(Other->GetVelocity(), Direction);
			Limit = FMath::Min(Limit, FMath::Max(0.f, Speed + (Along - 800.f) * 1.1f));
		}
	}
	return Limit;
}

void FGCarPursuit::Drive(AWheeledVehiclePawn& Car, const AActor& Player, const USplineComponent& Road,
	const FGCarPursuitSettings& Settings, float DeltaTime)
{
	constexpr auto World = ESplineCoordinateSpace::World;
	UChaosVehicleMovementComponent& Movement = *Car.GetVehicleMovementComponent();
	const FVector CarLocation = Car.GetActorLocation();
	const FVector PlayerLocation = Player.GetActorLocation();
	const float Length = Road.GetSplineLength();
	const bool bLoop = Road.IsClosedLoop();
	const float Distance = Road.GetDistanceAlongSplineAtLocation(CarLocation, World);
	const float PlayerDistance = Road.GetDistanceAlongSplineAtLocation(PlayerLocation, World);
	const float Speed = Movement.GetForwardSpeed();
	const auto Ahead = [Distance, Length, bLoop](float Advance)
	{
		return bLoop ? FMath::Fmod(Distance + Advance, Length) : FMath::Min(Distance + Advance, Length);
	};
	const auto Right = [](const FVector& Direction)
	{
		return FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	};

	const FVector Forward = Car.GetActorForwardVector().GetSafeNormal2D();
	const FVector RoadDir = Road.GetDirectionAtDistanceAlongSpline(Distance, World).GetSafeNormal2D();
	const FVector PlayerDir = Road.GetDirectionAtDistanceAlongSpline(PlayerDistance, World).GetSafeNormal2D();
	const float Preview = FMath::Clamp(Speed * 0.9f, 1000.f, 3600.f);
	const FVector AheadDir = Road.GetDirectionAtDistanceAlongSpline(Ahead(Preview), World).GetSafeNormal2D();
	const float Bend = FMath::Acos(FVector::DotProduct(RoadDir, AheadDir));

	FGPursuitFrame Frame;
	Frame.Gap = RoadGap(Distance, PlayerDistance, Length, bLoop);
	Frame.PlayerSpeed = FMath::Max(0.f, float(FVector::DotProduct(Player.GetVelocity(), PlayerDir)));
	Frame.PlayerOffset = FVector::DotProduct(PlayerLocation - Road.GetLocationAtDistanceAlongSpline(PlayerDistance, World), Right(PlayerDir));
	Frame.CarOffset = FVector::DotProduct(CarLocation - Road.GetLocationAtDistanceAlongSpline(Distance, World), Right(RoadDir));
	Frame.bCanAttack = Bend < 0.38f && FVector::DotProduct(Forward, RoadDir) > 0.88
		&& FVector::DotProduct(Player.GetActorForwardVector(), PlayerDir) > 0.75
		&& FVector::DistSquared(CarLocation, PlayerLocation) < FMath::Square(2600.f)
		&& FMath::Abs(Frame.CarOffset) < Settings.MaxLaneOffset + 120.f
		&& (bLoop || Length - Distance > Preview + 600.f);

	const float TrafficLimit = Frame.Gap > -7500.f ? GetTrafficSpeedLimit(Car, RoadDir) : 0.f;
	Frame.bCanAttack &= TrafficLimit > Frame.PlayerSpeed || Phase == EPhase::Flank;
	FGPursuitTarget Target = Update(Frame, Settings, DeltaTime);
	Target.Speed = FMath::Min(Target.Speed, TrafficLimit);
	const float LookAhead = FMath::Clamp(550.f + Speed * (Phase == EPhase::Ram ? 0.24f : 0.36f), 550.f, 1850.f);
	const float AimDistance = Ahead(LookAhead);
	// Wave spawns can be 22 m off centre. Merge over several car lengths.
	const float MaxShift = LookAhead * (Phase == EPhase::Ram ? 0.42f : 0.24f);
	const float AimOffset = FMath::Clamp(Target.Offset, Frame.CarOffset - MaxShift, Frame.CarOffset + MaxShift);
	const FVector Aim = Road.GetLocationAtDistanceAlongSpline(AimDistance, World)
		+ Right(Road.GetDirectionAtDistanceAlongSpline(AimDistance, World)) * AimOffset;
	const FVector Desired = (Aim - CarLocation).GetSafeNormal2D();
	const float Angle = FMath::Atan2(FVector::CrossProduct(Forward, Desired).Z, FVector::DotProduct(Forward, Desired));
	// Account for yaw already in progress so a lane change doesn't turn into a slalom.
	const float YawRate = Car.GetMesh()->GetPhysicsAngularVelocityInRadians().Z;
	const float Lock = FMath::GetMappedRangeValueClamped(FVector2f(750.f, 2600.f), FVector2f(1.f, 0.31f), Speed);
	const float Input = FMath::Clamp((Angle - 0.18f * YawRate) / FMath::DegreesToRadians(32.f), -Lock, Lock);
	Steering = FMath::FInterpTo(Steering, Input, DeltaTime, 10.f);

	// Limit corner speed using estimated curvature. Don't penalise lateral moves on straights.
	if (Bend > 0.05f)
	{
		Target.Speed = FMath::Min(Target.Speed, FMath::Sqrt(850.f * Preview / Bend));
	}
	if (FMath::Abs(Angle) > 0.38f || FMath::Abs(Frame.CarOffset - Target.Offset) > 650.f)
	{
		Target.Speed = FMath::Min(Target.Speed, 1850.f);
	}
	if (!bLoop)
	{
		const float Remaining = FMath::Max(0.f, Length - Distance - 400.f);
		Target.Speed = FMath::Min(Target.Speed, FMath::Sqrt(2.f * 850.f * Remaining));
	}

	const float Error = Target.Speed - Speed;
	const bool bHold = Target.Speed < 30.f && FMath::Abs(Speed) < 120.f;
	Movement.SetHandbrakeInput(bHold);
	Movement.SetSteeringInput(bHold ? 0.f : Steering);
	Movement.SetThrottleInput(bHold ? 0.f : FMath::Clamp(Error / 350.f, 0.f, 1.f));
	// Chaos can interpret brake as reverse near rest.
	Movement.SetBrakeInput(Speed > 110.f ? FMath::Clamp((-Error - 25.f) / 450.f, 0.f, 1.f) : 0.f);
}
