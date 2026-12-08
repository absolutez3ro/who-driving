#include "Vehicle/Collision/GCarImpactSlip.h"

void FGCarImpactSlip::Hit(float speedChange, const FGCarImpactSlipRules& rules)
{
	if (speedChange < rules.minimumSpeed || rules.maximumLoss <= 0.0f || rules.maximumTime <= 0.0f)
	{
		return;
	}

	const float strength = FMath::Clamp((speedChange - rules.minimumSpeed) / FMath::Max(rules.fullSpeed - rules.minimumSpeed, 1.0f), 0.0f, 1.0f);
	const float newLoss = FMath::Clamp(FMath::Lerp(rules.minimumLoss, rules.maximumLoss, strength), 0.0f, 1.0f);

	// A lighter knock than the one the tyres are still getting over changes nothing.
	if (newLoss < 1.0f - GetGripShare())
	{
		return;
	}

	loss = newLoss;
	duration = FMath::Max(FMath::Lerp(rules.minimumTime, rules.maximumTime, strength), timeLeft);
	timeLeft = duration;
}

void FGCarImpactSlip::Tick(float deltaTime)
{
	timeLeft = FMath::Max(timeLeft - deltaTime, 0.0f);
}

float FGCarImpactSlip::GetGripShare() const
{
	if (timeLeft <= 0.0f || duration <= 0.0f)
	{
		return 1.0f;
	}

	// Most of the loss lasts through the first half of the slide; the grip comes back quickly at the end.
	const float left = timeLeft / duration;
	return 1.0f - loss * left * (2.0f - left);
}
