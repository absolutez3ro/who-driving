#pragma once

#include "CoreMinimal.h"

// How a knock from another car or a wall loosens the tyres of a car. Speeds are cm/s, times are seconds.
struct FGCarImpactSlipRules
{
	// A knock that changes the speed of the car by less than minimumSpeed is shrugged off; fullSpeed or more loosens the tyres the most.
	float minimumSpeed = 100.0f;
	float fullSpeed = 400.0f;

	// Share of the sideways grip lost right after the lightest knock that counts, and after the hardest.
	float minimumLoss = 0.35f;
	float maximumLoss = 0.75f;

	// Seconds until the tyres hold again, after the lightest knock that counts and after the hardest.
	float minimumTime = 0.35f;
	float maximumTime = 1.0f;
};

// The tyres of one car after a knock: they let go at once and take hold again little by little.
// While they are loose the car keeps the sideways speed and the spin the knock gave it, so the knock changes where it goes.
class WHOS_DRIVING_API FGCarImpactSlip
{
public:
	// speedChange is how much the knock changes the speed of the car, cm/s.
	void Hit(float speedChange, const FGCarImpactSlipRules& rules);

	void Tick(float deltaTime);

	// 1 while the tyres hold, lower after a knock.
	float GetGripShare() const;

	bool IsSlipping() const
	{
		return timeLeft > 0.0f;
	}

private:
	// Share of the grip lost at the moment of the knock, and how long the tyres take to get it back.
	float loss = 0.0f;
	float duration = 0.0f;
	float timeLeft = 0.0f;
};
