#include "AI/Chase/GChasePlacement.h"

namespace
{
	// Gap the speed control works over while a car holds an exact place; smaller is snappier.
	constexpr float tightSpan = 1500.0f;

	// 0..1 in, 0..1 out. Keeps most of a large error and fades a small one smoothly, so the car settles without hunting.
	float EaseKeepLarge(float ratio)
	{
		const float rest = 1.0f - FMath::Clamp(ratio, 0.0f, 1.0f);
		return 1.0f - rest * rest;
	}
}

float GChasePlacement::MatchSpeed(const FGChaseSituation& situation, const FGChaseProfile& profile, float wantedLead, bool bTight)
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

void GChasePlacement::KeepClearOfPlayer(const FGChaseSituation& situation, const FGChaseProfile& profile, float preferredSide, bool bHoldsPlace,
	float& wantedLead, float& wantedOffset)
{
	const float across = situation.ownOffset - situation.playerOffset;
	const float clearLength = profile.ContactLength + LengthMargin;
	const float clearWidth = profile.ContactWidth + WidthMargin;

	const bool bBesidePlayer = FMath::Abs(situation.lead) <= clearLength;
	const bool bInPlayerLane = FMath::Abs(across) < clearWidth;
	const bool bMustPass = (situation.lead < -clearLength && wantedLead > -clearLength)
		|| (situation.lead > clearLength && wantedLead < clearLength);
	const bool bWantsOtherSide = across * (wantedOffset - situation.playerOffset) < 0.0f;

	if (bHoldsPlace && situation.lead > clearLength && wantedLead < clearLength)
	{
		// The player car and its pack are coming up from behind: stay on this side, outside the pack's lanes, until they are past.
		float side = FMath::Abs(across) > 1.0f ? SideOf(across) : (preferredSide != 0.0f ? preferredSide : 1.0f);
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
		wantedLead = FMath::Min(wantedLead, -(clearLength + LengthMargin));
	}
	else if ((bBesidePlayer || bMustPass) && FMath::Abs(wantedOffset - situation.playerOffset) < profile.SideClearance)
	{
		// The wanted lane is too close to the player car to pass it in: use the lane next to it for the pass.
		float side = FMath::Abs(across) > 1.0f ? SideOf(across) : (preferredSide != 0.0f ? preferredSide : 1.0f);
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
