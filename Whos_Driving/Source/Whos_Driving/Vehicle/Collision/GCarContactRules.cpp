#include "Vehicle/Collision/GCarContactRules.h"

namespace
{
	// A flattened normal shorter than this has no direction worth keeping.
	constexpr double minimumPlanarLength = 0.05;

	// However it is tuned, a car never counts as lighter than this share of itself.
	constexpr float minimumWeight = 0.25f;
}

bool GCarContact::GetPlanarNormal(const FVector& normal, const FVector& up, float maxClimb, FVector& outNormal)
{
	const double climb = FVector::DotProduct(normal, up);
	if (FMath::Abs(climb) >= maxClimb)
	{
		return false;
	}

	const FVector planar = normal - up * climb;
	const double length = planar.Size();
	if (length < minimumPlanarLength)
	{
		return false;
	}

	outNormal = planar / length;
	return true;
}

FVector GCarContact::GetLeveredPoint(const FVector& point, const FVector& centerOfMass, const FVector& up, float rollShare)
{
	const double height = FVector::DotProduct(point - centerOfMass, up);
	return point - up * (height * (1.0 - FMath::Clamp(rollShare, 0.0f, 1.0f)));
}

void GCarContact::GetClosingSpeeds(const FVector& firstVelocity, const FVector& secondVelocity, const FVector& normal,
	const FVector& travel, float& outFirst, float& outSecond)
{
	if (travel.IsNearlyZero())
	{
		outFirst = static_cast<float>(-FVector::DotProduct(firstVelocity, normal));
		outSecond = static_cast<float>(FVector::DotProduct(secondVelocity, normal));
		return;
	}

	const double firstAlong = FVector::DotProduct(firstVelocity, travel);
	const double secondAlong = FVector::DotProduct(secondVelocity, travel);
	double first = -FVector::DotProduct(firstVelocity - travel * firstAlong, normal);
	double second = FVector::DotProduct(secondVelocity - travel * secondAlong, normal);

	const double closingAlong = -(firstAlong - secondAlong) * FVector::DotProduct(travel, normal);
	(firstAlong >= secondAlong ? first : second) += closingAlong;
	outFirst = static_cast<float>(first);
	outSecond = static_cast<float>(second);
}

float GCarContact::GetPlayerWeight(float playerClosingSpeed, float otherClosingSpeed, const FGCarContactRules& rules)
{
	const float difference = playerClosingSpeed - otherClosingSpeed;
	const float share = FMath::Clamp(0.5f + difference / (2.0f * FMath::Max(rules.ramSpeedFull, 1.0f)), 0.0f, 1.0f);
	return FMath::Max(FMath::Lerp(rules.playerHoldWeight, rules.playerRamWeight, share), minimumWeight);
}

int32 GCarContact::GetRammer(float firstClosingSpeed, float secondClosingSpeed, const FGCarContactRules& rules)
{
	const float difference = firstClosingSpeed - secondClosingSpeed;
	if (firstClosingSpeed + secondClosingSpeed < rules.ramReportSpeed || FMath::Abs(difference) < rules.ramSpeed)
	{
		return 0;
	}

	return difference > 0.0f ? 1 : -1;
}
