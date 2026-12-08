#pragma once

#include "CoreMinimal.h"

// How two car bodies meet. Tuned so that cars shove and grind along each other instead of bouncing off, snagging or climbing.
struct FGCarContactRules
{
	// Friction between two car bodies. Low: the cars slide along each other's sides and keep their speed.
	float friction = 0.12f;

	// Bounce between two car bodies, 0..1.
	float restitution = 0.1f;

	// A contact that pushes this much along the cars' up axis is one car lying on the other; it is left as it is. 0..1.
	float maxClimb = 0.8f;

	// A car leaning further than this (up axis Z, 0..1) is tumbling; its contacts are left as they are.
	float uprightness = 0.7f;

	// Share of its tipping leverage a hit keeps: 0 leaves the cars flat, 1 leaves the hit where it landed.
	float rollShare = 0.25f;

	// Share of the turning a hit gives the cars, 0..1. The player car has its own: with a car leaning on its nose and another
	// driving into its tail it would be spun off the road by two light touches.
	float spinShare = 1.0f;
	float playerSpinShare = 0.5f;

	// How many times heavier the player car counts against another car: when it drives into that car, and when that car drives into it.
	// Side by side with neither pushing harder it is half-way between the two. 1: it weighs what it weighs.
	float playerRamWeight = 1.5f;
	float playerHoldWeight = 1.0f;

	// Difference between the speeds two cars close in at, cm/s, at which one of them is fully the one driving in.
	float ramSpeedFull = 400.0f;

	// A hit is reported as a ram when the cars meet at ramReportSpeed, cm/s, and one closes in faster than the other by ramSpeed.
	float ramReportSpeed = 150.0f;
	float ramSpeed = 100.0f;

	// Friction and bounce of a car body against a wall.
	float wallFriction = 0.2f;
	float wallRestitution = 0.1f;

	// A surface is a wall when its normal rises less than this, 0..1.
	float wallSteepness = 0.5f;
};

namespace GCarContact
{
	// Direction a hit between two upright cars pushes in once it is kept in the plane the cars drive in.
	// False when the contact is one car lying on the other; outNormal is then left alone.
	WHOS_DRIVING_API bool GetPlanarNormal(const FVector& normal, const FVector& up, float maxClimb, FVector& outNormal);

	// The contact point moved towards the height of the car's centre of mass, so that the hit shoves the car more than it tips it.
	WHOS_DRIVING_API FVector GetLeveredPoint(const FVector& point, const FVector& centerOfMass, const FVector& up, float rollShare);

	// How fast each of two cars drives into the other along the contact, cm/s; negative when it moves away. The two add up to the speed
	// the cars meet at. travel is the direction of the road the two drive along: what a car moves across it is its own doing, and what
	// the two close along it is the doing of the faster one. So the car that swerves in is the one driving in, and so is the car that
	// shunts from behind. With no road (travel is zero) each car closes at its own speed over the ground.
	// The velocities are those of the bodies where they meet; normal points from the second car to the first.
	WHOS_DRIVING_API void GetClosingSpeeds(const FVector& firstVelocity, const FVector& secondVelocity, const FVector& normal,
		const FVector& travel, float& outFirst, float& outSecond);

	// How many times heavier the player car counts against the other car in this contact, by who drives into whom.
	WHOS_DRIVING_API float GetPlayerWeight(float playerClosingSpeed, float otherClosingSpeed, const FGCarContactRules& rules);

	// Which car drove into the other: 1 the first, -1 the second, 0 when they met evenly or too gently to call it a ram.
	WHOS_DRIVING_API int32 GetRammer(float firstClosingSpeed, float secondClosingSpeed, const FGCarContactRules& rules);
}
