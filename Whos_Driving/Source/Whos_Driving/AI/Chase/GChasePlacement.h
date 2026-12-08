#pragma once

#include "CoreMinimal.h"
#include "AI/Chase/GChaseTypes.h"

// Road-space rules every kind of chasing car follows, whatever its brain decides.
namespace GChasePlacement
{
	// Centimetres added to the body size so that a pass leaves a visible gap.
	inline constexpr float LengthMargin = 150.0f;
	inline constexpr float WidthMargin = 100.0f;

	inline float SideOf(float value)
	{
		return value >= 0.0f ? 1.0f : -1.0f;
	}

	// Speed, cm/s along the road, that takes the car to wantedLead, cm ahead of the player car, and keeps it there.
	// bTight works over a short gap, for a car that has to sit exactly in its place.
	WHOS_DRIVING_API float MatchSpeed(const FGChaseSituation& situation, const FGChaseProfile& profile, float wantedLead, bool bTight);

	// Moves the wanted place so that the car goes around the player car, never through it.
	// preferredSide is 1 or -1 while the car works on that side of the player car and 0 when it has none.
	// bHoldsPlace: the car only keeps a place in its column.
	WHOS_DRIVING_API void KeepClearOfPlayer(const FGChaseSituation& situation, const FGChaseProfile& profile, float preferredSide, bool bHoldsPlace,
		float& wantedLead, float& wantedOffset);
}
