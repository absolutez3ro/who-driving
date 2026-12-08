#include "AI/Chase/GChaseBrain.h"

namespace
{
	// Seconds a manoeuvre may last before the car gives up on it.
	constexpr float attackSlamTime = 2.5f;
	constexpr float retryTime = 4.0f;
	constexpr float lineUpShuntTime = 8.0f;
	constexpr float attackShuntTime = 3.0f;
	constexpr float veerTime = 1.0f;
	constexpr float fallBackTime = 10.0f;
	constexpr float giveUpRestTime = 1.0f;

	// A car that has just pulled up beside the player car, or missed, decides again this soon.
	constexpr float firstDecisionTime = 0.4f;

	// A touch is remembered this long, reacted to after shortContact and treated as grinding after longContact.
	constexpr float contactMemory = 0.25f;
	constexpr float shortContact = 0.2f;
	constexpr float longContact = 1.0f;

	// Centimetres added to the body size so that a pass leaves a visible gap.
	constexpr float lengthMargin = 150.0f;
	constexpr float widthMargin = 100.0f;

	// A side slam starts while the car is this close to its place beside the player car.
	constexpr float slamWindowBehind = 250.0f;
	constexpr float slamWindowAhead = 300.0f;

	// A slam aims this far past the player car, so the car is still steering in when the bodies meet.
	constexpr float slamThrough = 400.0f;

	// A rear hit starts from this far behind the bumper and needs the cars this well aligned.
	constexpr float shuntRunUp = 500.0f;
	constexpr float shuntMaxRunUp = 2500.0f;
	constexpr float shuntAlignment = 110.0f;

	// Speed given up to the player car while peeling off after grinding against it.
	constexpr float veerSlowdown = 450.0f;

	// Gap the speed control works over while lining up a hit; smaller is snappier.
	constexpr float tightSpan = 1500.0f;

	// A car the player car is catching up with keeps this many side clearances away from it.
	constexpr float oncomingBerth = 1.4f;

	// A car headed for the place ahead of the player car gives it up when it has not passed the player car in this many seconds.
	constexpr float blockReachTime = 6.0f;

	// How hard a car in front steers to stay in front of the player car, 0..1. Low enough for a quick swerve to get past it.
	constexpr float blockUrgency = 0.4f;

	// A car in front leans back on the player car only while it is this well lined up with it, in contact widths.
	constexpr float brakeCheckAlignment = 0.6f;

	// It leans on the player car for brakeCheckPressTime seconds and gives the whole thing up after brakeCheckTime.
	constexpr float brakeCheckPressTime = 1.2f;
	constexpr float brakeCheckTime = 5.0f;

	// On its way to the place in front a car passes the player car this many side clearances away from it, and moves in
	// only once it is this far clear of its nose, cm: a touch on a front corner turns the player car round.
	constexpr float blockPassBerth = 1.3f;
	constexpr float blockCutInMargin = 350.0f;

	// 0..1 in, 0..1 out. Keeps most of a large error and fades a small one smoothly, so the car settles without hunting.
	float EaseKeepLarge(float ratio)
	{
		const float rest = 1.0f - FMath::Clamp(ratio, 0.0f, 1.0f);
		return 1.0f - rest * rest;
	}

	float SideOf(float value)
	{
		return value >= 0.0f ? 1.0f : -1.0f;
	}
}

void FGChaseBrain::Reset()
{
	*this = FGChaseBrain();
}

bool FGChaseBrain::IsAttacking() const
{
	switch (state)
	{
	case EGChaseState::AttackSlam:
	case EGChaseState::LineUpShunt:
	case EGChaseState::AttackShunt:
	case EGChaseState::BrakeCheck:
		return true;
	default:
		return false;
	}
}

void FGChaseBrain::EnterState(EGChaseState newState, float duration)
{
	state = newState;
	stateTime = 0.0f;
	stateDuration = duration;
}

bool FGChaseBrain::HasTimedOut() const
{
	return stateDuration >= 0.0f && stateTime >= stateDuration;
}

bool FGChaseBrain::WantsBlock(const FGChaseProfile& profile) const
{
	return profile.BlockTime > 0.0f && state == EGChaseState::Flank && bOnTurn && turnTime >= profile.BlockAfter;
}

float FGChaseBrain::GetCooldown(const FGChaseProfile& profile) const
{
	return FMath::Lerp(profile.CooldownMax, profile.CooldownMin, FMath::Clamp(profile.Aggression, 0.0f, 1.0f));
}

void FGChaseBrain::EndTurn()
{
	bOnTurn = false;
	turnTime = 0.0f;
	aheadTime = 0.0f;
}

void FGChaseBrain::RestAfterAttack(const FGChaseSituation& situation, const FGChaseProfile& profile)
{
	// A car on its turn stays beside the player car between hits; any other car rests in its column.
	if (bOnTurn && situation.flankSide != 0.0f)
	{
		attackSide = situation.flankSide;
		EnterState(EGChaseState::Flank, -1.0f);
		decisionTimer = GetCooldown(profile);
	}
	else
	{
		EndTurn();
		EnterState(EGChaseState::Wait, GetCooldown(profile));
	}
}

void FGChaseBrain::UpdateContact(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime)
{
	if (situation.bTouchingPlayer)
	{
		recentContactTimer = contactMemory;
	}

	if (recentContactTimer > 0.0f)
	{
		recentContactTimer -= deltaTime;
		contactTime = recentContactTimer > 0.0f ? contactTime + deltaTime : 0.0f;
	}

	// A car in front of the player car is there to be in its way: a touch does not send it off to the side.
	if (!situation.bTouchingPlayer || (!situation.bRamLanded && contactTime <= shortContact) || IsBlocking())
	{
		return;
	}

	if (attackSide == 0.0f)
	{
		attackSide = SideOf(situation.ownOffset - situation.playerOffset);
	}

	if (contactTime > longContact)
	{
		// Still locked together: stop pushing and peel off, for as long as the contact lasts.
		EnterState(EGChaseState::VeerExtreme, veerTime);
	}
	else if (state == EGChaseState::AttackShunt)
	{
		// A rear hit has landed; fall back in a straight line instead of swerving.
		EnterState(EGChaseState::Wait, GetCooldown(profile));
	}
	else if (state != EGChaseState::Wait && state != EGChaseState::VeerExtreme && state != EGChaseState::FallBack)
	{
		// Hit delivered, or the player car ran into us: pull away to the side.
		EnterState(EGChaseState::Veer, veerTime);
	}
}

bool FGChaseBrain::CanSlam(const FGChaseSituation& situation, const FGChaseProfile& profile) const
{
	const float sideGap = attackSide * (situation.ownOffset - situation.playerOffset);

	return situation.lead > profile.FlankLead - slamWindowBehind
		&& situation.lead < profile.FlankLead + slamWindowAhead
		&& sideGap > profile.ContactWidth
		&& sideGap < profile.SideClearance * 2.0f;
}

void FGChaseBrain::UpdateState(const FGChaseSituation& situation, const FGChaseProfile& profile, float slotLead, float deltaTime, FRandomStream& random)
{
	const float across = situation.ownOffset - situation.playerOffset;
	const bool bInRange = situation.lead >= -profile.EngageRangeBehind && situation.lead <= profile.EngageRangeAhead;
	const bool bMaySlam = profile.AttackStyle == EGChaseAttackStyle::SideSlam || profile.AttackStyle == EGChaseAttackStyle::Mixed;
	const bool bMayShunt = profile.AttackStyle == EGChaseAttackStyle::RearShunt || profile.AttackStyle == EGChaseAttackStyle::Mixed;
	const bool bMayAttack = situation.bHasAttackSlot
		&& situation.bRoadAllowsAttack
		&& situation.playerSpeed >= profile.MinPlayerSpeedToAttack
		&& FMath::Abs(situation.playerOffset) <= profile.MaxLaneOffset;

	// The place beside the player car has to be on the road and free of other cars.
	const bool bFlankOnRoad = situation.flankSide != 0.0f
		&& FMath::Abs(situation.playerOffset + situation.flankSide * profile.SideClearance) <= profile.MaxLaneOffset;
	const bool bFlankOpen = bFlankOnRoad && !(situation.flankSide > 0.0f ? situation.bRightBlocked : situation.bLeftBlocked);

	if (bOnTurn)
	{
		turnTime += deltaTime;
	}

	// The pack has given this car the place ahead of the player car: it leaves for it from its column or from the player car's side.
	const bool bFreeToBlock = state == EGChaseState::Approach || state == EGChaseState::Shadow || state == EGChaseState::Flank || state == EGChaseState::Wait;
	if (situation.bBlocks && bFreeToBlock && bInRange && profile.BlockTime > 0.0f)
	{
		bOnTurn = true;
		aheadTime = 0.0f;
		EnterState(EGChaseState::Block, profile.BlockTime + blockReachTime);
		decisionTimer = random.FRandRange(firstDecisionTime, FMath::Max(firstDecisionTime, profile.DecisionInterval));
	}

	switch (state)
	{
	case EGChaseState::Approach:
		if (bInRange)
		{
			EnterState(EGChaseState::Shadow, -1.0f);
			decisionTimer = random.FRandRange(firstDecisionTime, FMath::Max(firstDecisionTime, profile.DecisionInterval));
		}
		break;

	case EGChaseState::Shadow:
		if (!bInRange)
		{
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (bFlankOpen)
		{
			// Its turn: leave the column for the player car's side.
			attackSide = situation.flankSide;
			bOnTurn = true;
			turnTime = 0.0f;
			EnterState(EGChaseState::Flank, -1.0f);
			decisionTimer = random.FRandRange(firstDecisionTime, FMath::Max(firstDecisionTime, profile.DecisionInterval));
		}
		else
		{
			// From the column the only hit is one from behind, through the gap between the two columns.
			decisionTimer -= deltaTime;
			if (decisionTimer <= 0.0f)
			{
				decisionTimer = profile.DecisionInterval * random.FRandRange(0.75f, 1.25f);
				const bool bCanShunt = bMayAttack && bMayShunt && situation.lead < -profile.ContactLength && !situation.bRearBlocked;
				if (bCanShunt && random.FRand() < profile.Aggression)
				{
					attackSide = 0.0f;
					EnterState(EGChaseState::LineUpShunt, lineUpShuntTime);
				}
			}
		}
		break;

	case EGChaseState::Flank:
	{
		// The turn ends when the pack takes it back, the side closes, the car is hurt, or its time is up and another car waits.
		const bool bTimeUp = situation.bReliefWaiting && turnTime > profile.StintTime;
		if (!bInRange)
		{
			EndTurn();
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (!bFlankOnRoad || situation.bHurt || bTimeUp)
		{
			EndTurn();
			EnterState(EGChaseState::FallBack, fallBackTime);
		}
		else if (CanSlam(situation, profile))
		{
			decisionTimer -= deltaTime;
			if (decisionTimer <= 0.0f)
			{
				decisionTimer = profile.DecisionInterval * random.FRandRange(0.75f, 1.25f);
				if (bMayAttack && bMaySlam && random.FRand() < profile.Aggression)
				{
					EnterState(EGChaseState::AttackSlam, attackSlamTime);
				}
			}
		}
		break;
	}

	case EGChaseState::AttackSlam:
		if (!bInRange)
		{
			EndTurn();
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (HasTimedOut())
		{
			// Missed.
			RestAfterAttack(situation, profile);
		}
		else if (situation.lead < profile.FlankLead - slamWindowBehind - lengthMargin || FMath::Abs(across) > profile.SideClearance * 3.0f)
		{
			// The player car got away from the swerve; pull up beside it once more.
			RestAfterAttack(situation, profile);
			decisionTimer = FMath::Min(decisionTimer, firstDecisionTime);
		}
		break;

	case EGChaseState::LineUpShunt:
		if (!bInRange || !bMayAttack || situation.bRearBlocked || HasTimedOut())
		{
			// Out of time, or another car has moved in behind the player car.
			EnterState(EGChaseState::Wait, giveUpRestTime);
		}
		else if (situation.lead < -profile.ContactLength && situation.lead > -shuntMaxRunUp && FMath::Abs(across) < shuntAlignment)
		{
			EnterState(EGChaseState::AttackShunt, attackShuntTime);
		}
		break;

	case EGChaseState::AttackShunt:
		if (HasTimedOut() || !bInRange)
		{
			EnterState(EGChaseState::Wait, GetCooldown(profile));
		}
		else if (situation.bRearBlocked)
		{
			EnterState(EGChaseState::Wait, giveUpRestTime);
		}
		else if (FMath::Abs(across) > profile.ContactWidth)
		{
			// The player car moved out of the way; line up again.
			EnterState(EGChaseState::LineUpShunt, retryTime);
		}
		break;

	case EGChaseState::Veer:
	case EGChaseState::VeerExtreme:
		if (HasTimedOut())
		{
			RestAfterAttack(situation, profile);
		}
		break;

	case EGChaseState::FallBack:
		if (!bInRange)
		{
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (HasTimedOut() || situation.lead <= slotLead + lengthMargin)
		{
			// Behind the last car of its column: move in.
			attackSide = 0.0f;
			EnterState(EGChaseState::Shadow, -1.0f);
			decisionTimer = random.FRandRange(firstDecisionTime, FMath::Max(firstDecisionTime, profile.DecisionInterval));
		}
		break;

	case EGChaseState::Wait:
		if (HasTimedOut())
		{
			attackSide = 0.0f;
			EnterState(bInRange ? EGChaseState::Shadow : EGChaseState::Approach, -1.0f);
			decisionTimer = random.FRandRange(firstDecisionTime, FMath::Max(firstDecisionTime, profile.DecisionInterval));
		}
		break;

	case EGChaseState::Block:
	{
		const bool bAhead = situation.lead > profile.ContactLength;
		aheadTime += bAhead ? deltaTime : 0.0f;

		// The way there is closed when the car has not got ahead in a while, or has dropped behind the cars it left.
		const bool bCannotReach = (aheadTime <= 0.0f && stateTime > blockReachTime)
			|| situation.lead < -(profile.ContactLength + profile.RowSpacing);
		if (!bInRange)
		{
			EndTurn();
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (!situation.bBlocks || situation.bHurt || HasTimedOut() || aheadTime > profile.BlockTime || bCannotReach)
		{
			// Its time in front is up: over to the side it is on, or to the one with more road, and down to the back of the pack.
			EndTurn();
			attackSide = FMath::Abs(across) > profile.ContactWidth ? SideOf(across) : (situation.playerOffset > 0.0f ? -1.0f : 1.0f);
			EnterState(EGChaseState::FallBack, fallBackTime);
		}
		else if (bAhead && situation.formationRow == 0 && FMath::Abs(across) < profile.ContactWidth * brakeCheckAlignment)
		{
			decisionTimer -= deltaTime;
			if (decisionTimer <= 0.0f)
			{
				decisionTimer = profile.DecisionInterval * random.FRandRange(0.75f, 1.25f);
				const bool bMayBrakeCheck = bMayAttack && profile.AttackStyle != EGChaseAttackStyle::None && profile.BrakeCheckSpeed > 0.0f;
				if (bMayBrakeCheck && random.FRand() < profile.Aggression)
				{
					EnterState(EGChaseState::BrakeCheck, brakeCheckTime);
				}
			}
		}
		break;
	}

	case EGChaseState::BrakeCheck:
		aheadTime += deltaTime;
		if (!bInRange)
		{
			EndTurn();
			EnterState(EGChaseState::Approach, -1.0f);
		}
		else if (HasTimedOut() || contactTime > brakeCheckPressTime || !situation.bBlocks || !bMayAttack
			|| situation.lead < profile.ContactLength * 0.5f || FMath::Abs(across) > profile.ContactWidth)
		{
			// It has held the player car up for long enough, or the player car has pulled out from behind it: back to the place in front.
			EnterState(EGChaseState::Block, FMath::Max(profile.BlockTime - aheadTime, 0.0f) + blockReachTime);
			decisionTimer = GetCooldown(profile);
		}
		break;
	}
}

float FGChaseBrain::MatchSpeed(const FGChaseSituation& situation, const FGChaseProfile& profile, float wantedLead, bool bTight) const
{
	// Positive when the car has ground to make up.
	const float error = wantedLead - situation.lead;

	float speedOffset;
	if (error >= 0.0f)
	{
		const float span = bTight ? tightSpan : profile.EngageRangeBehind;
		speedOffset = profile.CatchUpSpeed * EaseKeepLarge(error / span);

		// Left far behind: chase harder the further away the player car is.
		const float excess = error - profile.EngageRangeBehind;
		if (excess > 0.0f && profile.ChaseSpeedBonus > profile.CatchUpSpeed)
		{
			const float extra = FMath::Clamp(excess / profile.EngageRangeBehind, 0.0f, 1.0f);
			speedOffset += (profile.ChaseSpeedBonus - profile.CatchUpSpeed) * extra;
		}
	}
	else
	{
		const float span = bTight ? tightSpan : profile.EngageRangeAhead;
		speedOffset = -profile.FallBackSpeed * EaseKeepLarge(-error / span);
	}

	return FMath::Clamp(situation.playerSpeed + speedOffset, 0.0f, profile.MaxSpeed);
}

FGChaseCommand FGChaseBrain::Update(const FGChaseSituation& situation, const FGChaseProfile& profile, float deltaTime, FRandomStream& random)
{
	// The place in a column. Rows stack away from the player car on the side the car likes to sit.
	const float rowShift = static_cast<float>(situation.formationRow) * profile.RowSpacing;
	const float slotLead = profile.HoldLead <= 0.0f ? profile.HoldLead - rowShift : profile.HoldLead + rowShift;
	const float slotLane = situation.formationLane >= 0 ? 1.0f : -1.0f;

	stateTime += deltaTime;
	UpdateContact(situation, profile, deltaTime);
	UpdateState(situation, profile, slotLead, deltaTime, random);

	const float across = situation.ownOffset - situation.playerOffset;
	const float clearLength = profile.ContactLength + lengthMargin;
	const float clearWidth = profile.ContactWidth + widthMargin;

	float wantedLead = slotLead;
	float wantedOffset = situation.playerOffset + slotLane * profile.LaneSpacing;

	// Most states hold a place along the road; a few ask for a speed outright.
	float directSpeed = 0.0f;
	bool bUseDirectSpeed = false;
	bool bTight = false;
	bool bKeepClearOfPlayer = true;

	FGChaseCommand command;

	switch (state)
	{
	case EGChaseState::Approach:
	case EGChaseState::Shadow:
	case EGChaseState::Wait:
		break;

	case EGChaseState::Flank:
	{
		// A wider berth while the player car is still coming up from behind.
		const bool bPlayerComingUp = situation.lead > profile.FlankLead + slamWindowAhead;
		wantedLead = profile.FlankLead;
		wantedOffset = situation.playerOffset + attackSide * profile.SideClearance * (bPlayerComingUp ? oncomingBerth : 1.0f);
		bTight = true;
		break;
	}

	case EGChaseState::AttackSlam:
		wantedLead = profile.FlankLead;
		wantedOffset = situation.playerOffset - attackSide * slamThrough;
		bTight = true;
		bKeepClearOfPlayer = false;
		command.steerUrgency = 1.0f;
		break;

	case EGChaseState::LineUpShunt:
		wantedLead = -(profile.ContactLength + shuntRunUp);
		wantedOffset = situation.playerOffset;
		bTight = true;
		break;

	case EGChaseState::AttackShunt:
		directSpeed = situation.playerSpeed + profile.ShuntClosingSpeed;
		bUseDirectSpeed = true;
		wantedOffset = situation.playerOffset;
		bKeepClearOfPlayer = false;
		command.steerUrgency = 0.5f;
		break;

	case EGChaseState::Veer:
		wantedLead = situation.lead;
		wantedOffset = situation.playerOffset + attackSide * profile.SideClearance * 1.5f;
		bKeepClearOfPlayer = false;
		command.steerUrgency = 0.6f;
		break;

	case EGChaseState::VeerExtreme:
		directSpeed = situation.playerSpeed - veerSlowdown;
		bUseDirectSpeed = true;
		wantedOffset = situation.playerOffset + attackSide * profile.SideClearance * 1.5f;
		bKeepClearOfPlayer = false;
		command.steerUrgency = 0.6f;
		break;

	case EGChaseState::Block:
	{
		// Right in front of the player car, following it across the road. The way there is past its side, well clear of it.
		wantedLead = profile.BlockLead + rowShift;
		wantedOffset = situation.playerOffset;

		// It moves in once it is clear of the player car's nose, and not in a bend unless it is in front already.
		const bool bMayMoveIn = situation.lead >= profile.ContactLength + blockCutInMargin
			&& (situation.bRoadAllowsAttack || FMath::Abs(across) < clearWidth);
		if (!bMayMoveIn)
		{
			// No passing in a bend either: the car waits beside the player car, where a touch is side to side.
			if (!situation.bRoadAllowsAttack && situation.lead < profile.ContactLength)
			{
				wantedLead = FMath::Min(wantedLead, profile.FlankLead);
			}

			const float berth = profile.SideClearance * blockPassBerth;
			float side = FMath::Abs(across) > 1.0f ? SideOf(across) : (attackSide != 0.0f ? attackSide : 1.0f);
			const bool bBehindPlayer = situation.lead < -clearLength && FMath::Abs(across) < clearWidth;
			if (bBehindPlayer && FMath::Abs(situation.playerOffset + side * berth) > profile.MaxLaneOffset)
			{
				side = -side;
			}

			wantedOffset = situation.playerOffset + side * berth;
		}

		bTight = true;
		command.steerUrgency = blockUrgency;
		break;
	}

	case EGChaseState::BrakeCheck:
		// Back onto the player car's nose at a steady speed: a car that has to speed up again at the last moment arrives too fast.
		directSpeed = situation.playerSpeed - profile.BrakeCheckSpeed;
		bUseDirectSpeed = true;
		wantedOffset = situation.playerOffset;
		bKeepClearOfPlayer = false;
		command.steerUrgency = blockUrgency;
		break;

	case EGChaseState::FallBack:
	{
		// Down the outside of the column, where no car is coming up; along the player car's side when the road is too narrow for that.
		const float side = attackSide != 0.0f ? attackSide : SideOf(across);
		const float outside = profile.SideClearance + profile.LaneSpacing;
		const bool bOutsideOnRoad = FMath::Abs(situation.playerOffset + side * outside) <= profile.MaxLaneOffset;
		wantedOffset = situation.playerOffset + side * (bOutsideOnRoad ? outside : profile.SideClearance);

		// Sideways first, then back: the next car is already coming up the column.
		if (bOutsideOnRoad && side * across < profile.LaneSpacing + clearWidth)
		{
			wantedLead = FMath::Max(slotLead, situation.lead);
		}

		break;
	}
	}

	if (bKeepClearOfPlayer)
	{
		// The player car is an obstacle unless the car means to hit it: go around, never through.
		const bool bBesidePlayer = FMath::Abs(situation.lead) <= clearLength;
		const bool bInPlayerLane = FMath::Abs(across) < clearWidth;
		const bool bMustPass = (situation.lead < -clearLength && wantedLead > -clearLength)
			|| (situation.lead > clearLength && wantedLead < clearLength);
		const bool bWantsOtherSide = across * (wantedOffset - situation.playerOffset) < 0.0f;
		const bool bHoldsPlace = state == EGChaseState::Approach || state == EGChaseState::Shadow || state == EGChaseState::Wait;

		if (bHoldsPlace && situation.lead > clearLength && wantedLead < clearLength)
		{
			// The player car and its pack are coming up from behind: stay on this side, outside the pack's lanes, until they are past.
			float side = FMath::Abs(across) > 1.0f ? SideOf(across) : (attackSide != 0.0f ? attackSide : 1.0f);
			const float berth = FMath::Max(profile.LaneSpacing + profile.SideClearance, FMath::Abs(across));
			if (bInPlayerLane && FMath::Abs(situation.playerOffset + side * berth) > profile.MaxLaneOffset)
			{
				side = -side;
			}

			wantedOffset = situation.playerOffset + side * berth;
		}
		else if (bBesidePlayer && bWantsOtherSide)
		{
			// The wanted lane is across the player car: drop behind it first.
			wantedOffset = situation.playerOffset + SideOf(across) * profile.SideClearance;
			wantedLead = FMath::Min(wantedLead, -(clearLength + lengthMargin));
		}
		else if ((bBesidePlayer || bMustPass) && FMath::Abs(wantedOffset - situation.playerOffset) < profile.SideClearance)
		{
			// The wanted lane is too close to the player car to pass it in: use the lane next to it for the pass.
			float side = FMath::Abs(across) > 1.0f ? SideOf(across) : (attackSide != 0.0f ? attackSide : 1.0f);
			const bool bOffRoad = FMath::Abs(situation.playerOffset + side * profile.SideClearance) > profile.MaxLaneOffset;
			if (bOffRoad && !bBesidePlayer && bInPlayerLane)
			{
				side = -side;
			}

			wantedOffset = situation.playerOffset + side * profile.SideClearance;
		}

		if (bInPlayerLane)
		{
			// In the player car's lane the car stays off its bumpers; it moves along it only from the lane next to it.
			wantedLead = situation.lead < 0.0f ? FMath::Min(wantedLead, -clearLength) : FMath::Max(wantedLead, clearLength);
		}
	}

	command.speed = bUseDirectSpeed
		? FMath::Clamp(directSpeed, 0.0f, profile.MaxSpeed)
		: MatchSpeed(situation, profile, wantedLead, bTight);
	command.offset = FMath::Clamp(wantedOffset, -profile.MaxLaneOffset, profile.MaxLaneOffset);
	return command;
}
