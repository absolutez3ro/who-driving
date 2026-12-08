#include "AI/Bus/GBusBrain.h"

#include "AI/Chase/GChasePlacement.h"

namespace
{
	// The bus is in its place beside the player car when it is this close to it along the road and across it,
	// at nearly the player car's speed, for this long.
	constexpr float busLevelWindow = 200.0f;
	constexpr float busDistanceWindow = 150.0f;
	constexpr float busSteadySpeed = 350.0f;
	constexpr float busSettleTime = 0.3f;

	// It shoots while it is no further than this from that place.
	constexpr float busFireSlack = 350.0f;

	// Kept out of that place for this long during an attack, it gives the attack up.
	constexpr float busLostTime = 2.0f;

	// A bus that has its turn and still is not in its place after this long lets another car have the side.
	constexpr float busApproachLimit = 15.0f;

	// Rest after a turn it could not use.
	constexpr float busGiveUpRest = 2.0f;

	// A wider berth while the player car is still coming up from behind.
	constexpr float busOncomingBerth = 1.4f;
	constexpr float busOncomingLead = 300.0f;

	// A bus that has to change columns falls back by this much at a time while a car between the columns is in its way.
	constexpr float busCrossBackOff = 600.0f;
}

void FGBusBrain::Reset()
{
	const FGBusCycle keptCycle = cycle;
	*this = FGBusBrain();
	cycle = keptCycle;
}

FString FGBusBrain::GetStateName() const
{
	switch (state)
	{
	case EGBusState::Approach:
		return bOnTurn ? TEXT("BusPullUp") : TEXT("BusApproach");

	case EGBusState::Attack:
		return bFiring ? TEXT("BusFire") : (stateTime < cycle.deployTime ? TEXT("BusDeploy") : TEXT("BusHoldFire"));

	default:
		return TEXT("BusRetreat");
	}
}

void FGBusBrain::EnterState(EGBusState newState)
{
	state = newState;
	stateTime = 0.0f;
}

void FGBusBrain::StartRetreat(float duration)
{
	bOnTurn = false;
	bFiring = false;
	settledTime = 0.0f;
	lostTime = 0.0f;
	retreatDuration = FMath::Max(duration, 0.0f);
	EnterState(EGBusState::Retreat);
}

void FGBusBrain::UpdateState(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime)
{
	const float across = situation.ownOffset - situation.playerOffset;
	const bool bInRange = situation.lead >= -profile.EngageRangeBehind && situation.lead <= profile.EngageRangeAhead;

	// The place beside the player car is the bus's while the pack gives it that side and it is on the road.
	const bool bHasSide = situation.flankSide != 0.0f && (!bOnTurn || situation.flankSide == attackSide);
	const bool bSideOnRoad = bHasSide && FMath::Abs(situation.playerOffset + situation.flankSide * profile.SideClearance) <= profile.MaxLaneOffset;

	// How far the bus is from that place.
	const float leadError = FMath::Abs(situation.lead - profile.FlankLead);
	const float gap = attackSide * across;
	const float gapError = FMath::Abs(gap - profile.SideClearance);

	bFiring = false;

	switch (state)
	{
	case EGBusState::Approach:
		if (!bOnTurn)
		{
			const bool bSideBlocked = situation.flankSide > 0.0f ? situation.bRightBlocked : situation.bLeftBlocked;
			if (bSideOnRoad && !bSideBlocked && bInRange)
			{
				// Its turn: leave the column for the player car's side.
				attackSide = situation.flankSide;
				bOnTurn = true;
				stateTime = 0.0f;
				settledTime = 0.0f;
			}
		}
		else if (!bSideOnRoad || !bInRange || stateTime > busApproachLimit)
		{
			StartRetreat(busGiveUpRest);
		}
		else
		{
			const bool bInPlace = leadError < busLevelWindow && gapError < busDistanceWindow
				&& FMath::Abs(situation.ownSpeed - situation.playerSpeed) < busSteadySpeed;
			settledTime = bInPlace ? settledTime + deltaTime : 0.0f;
			if (settledTime >= busSettleTime)
			{
				lostTime = 0.0f;
				EnterState(EGBusState::Attack);
			}
		}
		break;

	case EGBusState::Attack:
	{
		const bool bAlongside = leadError < busFireSlack && gap > profile.ContactWidth && gapError < busFireSlack;
		lostTime = bAlongside ? 0.0f : lostTime + deltaTime;
		if (!bSideOnRoad || lostTime > busLostTime || stateTime >= cycle.deployTime + cycle.attackDuration)
		{
			StartRetreat(cycle.cooldownDuration);
		}
		else
		{
			bFiring = bAlongside && stateTime >= cycle.deployTime;
		}
		break;
	}

	case EGBusState::Retreat:
		if (stateTime >= retreatDuration)
		{
			attackSide = 0.0f;
			EnterState(EGBusState::Approach);
		}
		break;
	}
}

FGChaseCommand FGBusBrain::Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random)
{
	// The place in a column behind the player car, as for the ramming cars.
	const float rowShift = static_cast<float>(situation.formationRow) * profile.RowSpacing;
	const float slotLead = profile.HoldLead <= 0.0f ? profile.HoldLead - rowShift : profile.HoldLead + rowShift;
	const float slotLane = situation.formationLane >= 0 ? 1.0f : -1.0f;

	stateTime += deltaTime;
	bGivesPlaceUp = situation.bBlocks;
	UpdateState(situation, profile, deltaTime);

	const float across = situation.ownOffset - situation.playerOffset;
	float wantedLead = slotLead;
	float wantedOffset = situation.playerOffset + slotLane * profile.LaneSpacing;
	bool bTight = false;

	// The pack evens its columns out, so the column of a bus that is out on one side after an attack may be on the other.
	const bool bAcrossFromColumn = slotLane * across < 0.0f;

	if (state == EGBusState::Attack || (state == EGBusState::Approach && bOnTurn))
	{
		const bool bPlayerComingUp = situation.lead > profile.FlankLead + busOncomingLead;
		wantedLead = profile.FlankLead;
		wantedOffset = situation.playerOffset + attackSide * profile.SideClearance * (bPlayerComingUp ? busOncomingBerth : 1.0f);
		bTight = true;
	}
	else if (state == EGBusState::Retreat)
	{
		// Away from the player car along the outside of the column, where no car is coming up, and there for the rest of
		// the retreat; along the player car's side when the road is too narrow for that.
		const float side = attackSide != 0.0f ? attackSide : GChasePlacement::SideOf(across);
		const float outside = profile.SideClearance + profile.LaneSpacing;
		const bool bOutsideOnRoad = FMath::Abs(situation.playerOffset + side * outside) <= profile.MaxLaneOffset;
		wantedOffset = situation.playerOffset + side * (bOutsideOnRoad ? outside : profile.SideClearance);

		// Sideways first, then back.
		const float clearWidth = profile.ContactWidth + GChasePlacement::WidthMargin;
		if (bOutsideOnRoad && side * across < profile.LaneSpacing + clearWidth)
		{
			wantedLead = FMath::Max(slotLead, situation.lead);
		}
	}
	else if (bAcrossFromColumn)
	{
		// It goes over where it is, behind the cars it would have to pass on the way up, and further back for as long as
		// a car between the columns is in its way.
		wantedLead = FMath::Min(wantedLead, situation.lead - (situation.bRearBlocked ? busCrossBackOff : 0.0f));
	}

	const bool bHoldsPlace = state == EGBusState::Approach && !bOnTurn;
	GChasePlacement::KeepClearOfPlayer(situation, profile, attackSide, bHoldsPlace, wantedLead, wantedOffset);

	// The player car swerves at a bus that is level with it: the bus gives way sideways, the quicker the closer they are,
	// and keeps its place along the road. Braking to get behind the player car would only lose that place.
	float steerUrgency = 0.0f;
	const float gap = attackSide * across;
	if (bTight && FMath::Abs(situation.lead - profile.FlankLead) < profile.ContactLength && gap >= profile.ContactWidth)
	{
		wantedLead = profile.FlankLead;
		steerUrgency = FMath::GetMappedRangeValueClamped(FVector2f(profile.ContactWidth, profile.SideClearance), FVector2f(1.0f, 0.0f), gap);
	}

	// A bus that has got ahead of the player car lets it through before it asks for a side, and one that is across the
	// player car from its column gets there first: a turn taken from the wrong side would take it across the player car's tail.
	bTakesTurns = state == EGBusState::Approach && situation.lead <= profile.ContactLength && !bAcrossFromColumn;

	FGChaseCommand command;
	command.speed = GChasePlacement::MatchSpeed(situation, profile, wantedLead, bTight);
	command.offset = FMath::Clamp(wantedOffset, -profile.MaxLaneOffset, profile.MaxLaneOffset);
	command.steerUrgency = steerUrgency;
	return command;
}
