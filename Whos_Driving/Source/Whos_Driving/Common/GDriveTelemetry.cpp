#include "GDriveTelemetry.h"

#include "Components/Image.h"
#include "GGameState.h"
#include "GPlayerCar.h"
#include "GPlayerController.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleComponent.h"
#include "Vehicle/ArcadePhysics/GArcadeVehicleTuning.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

void UGDriveTelemetry::NativeConstruct()
{
	Super::NativeConstruct();
	ForceVolatile(true);
}

void UGDriveTelemetry::NativeTick(const FGeometry& geometry, float deltaTime)
{
	Super::NativeTick(geometry, deltaTime);
	const auto* controller = GetOwningPlayer<AGPlayerController>();
	auto* car = controller ? controller->GetSeatedVehicle() : nullptr;
	if (!IsValid(car) || car->HasAuthority())
	{
		sampledCar.Reset();
		return;
	}
	// Physics corrections affect the local body velocity. Read direction and velocity from
	// the same server snapshot, without replicating another speed or changing the chassis.
	const FRepMovement& state = car->GetReplicatedMovement();
	const float sample = FVector::DotProduct(state.LinearVelocity, state.Rotation.Vector()) * 0.036f;
	const float alpha = clientSmoothing > 0.f ? 1.f - FMath::Exp(-deltaTime / clientSmoothing) : 1.f;
	displaySpeed = sampledCar.Get() == car ? FMath::Lerp(displaySpeed, sample, alpha) : sample;
	sampledCar = car;
}

int32 UGDriveTelemetry::NativePaint(const FPaintArgs& args, const FGeometry& allotted, const FSlateRect& clip,
	FSlateWindowElementList& elements, int32 layer, const FWidgetStyle& style, bool enabled) const
{
	layer = Super::NativePaint(args, allotted, clip, elements, layer, style, enabled);

	const auto* controller = GetOwningPlayer<AGPlayerController>();
	auto* car = controller ? controller->GetSeatedVehicle() : nullptr;
	const auto* state = GetWorld() ? GetWorld()->GetGameState<AGGameState>() : nullptr;
	float health = 0.f, maximum = 0.f;
	const bool hasHealth = controller && controller->GetCurrentHealth(health, maximum) && maximum > 0.f;
	const float fraction = hasHealth ? FMath::Clamp(health / maximum, 0.f, 1.f) : 0.f;
	const bool connected = IsValid(car);
	const float speed = !connected ? 0.f : (sampledCar.Get() == car ? displaySpeed : car->GetSpeed());
	const float limit = state ? state->GetCollarSpeed() : 0.f;
	const bool slow = connected && limit > 0.f && speed < limit;

	const FLinearColor tint = style.GetColorAndOpacityTint();
	const FLinearColor cream(1.f, .9f, .62f);
	const FLinearColor amber(1.f, .46f, .012f);
	const FLinearColor red(1.f, .022f, .006f);
	const FLinearColor green(.034f, 1.f, .12f);
	// The designer image supplies the brush and transform for the entire painted instrument.
	const UImage* dial = Cast<UImage>(GetWidgetFromName(TEXT("SpeedometerScreen")));
	const FGeometry geometry = dial
		? allotted.MakeChild(dial->GetRenderTransform().ToSlateRenderTransform(), dial->GetRenderTransformPivot())
		: allotted;
	if (dial)
	{
		FSlateDrawElement::MakeBox(elements, layer++, geometry.ToPaintGeometry(), &dial->GetBrush(),
			ESlateDrawEffect::None, tint);
	}
	auto point = [](float angle, float radius)
	{
		const float a = FMath::DegreesToRadians(angle);
		return FVector2f(160.f + radius * FMath::Cos(a), 160.f + radius * FMath::Sin(a));
	};
	auto arc = [&](float start, float end, float radius, float width, FLinearColor color)
	{
		if (end <= start) return;
		const int32 steps = FMath::CeilToInt((end - start) / 3.f);
		TArray<FVector2f> points;
		points.Reserve(steps + 1);
		for (int32 i = 0; i <= steps; ++i)
		{
			points.Add(point(FMath::Lerp(start, end, float(i) / steps), radius));
		}
		FSlateDrawElement::MakeLines(elements, layer, geometry.ToPaintGeometry(), MoveTemp(points),
			ESlateDrawEffect::None, color * tint, true, width);
	};
	// Each half covers 90 degrees. Exclude the 18-degree gap under the cross
	// so an HP change near half health always changes the visible arc.
	if (hasHealth)
	{
		const float filled = 180.f * fraction;
		const FLinearColor lifeColor = fraction <= .25f ? red : green;
		arc(171.f, 171.f + FMath::Min(90.f, filled), 140.f, 12.f, lifeColor);
		arc(279.f, 279.f + filled - 90.f, 140.f, 12.f, lifeColor);
		for (const FVector2f axis : {FVector2f(12.f, 0.f), FVector2f(0.f, 12.f)})
		{
			const FVector2f center(160.f, 20.f);
			FSlateDrawElement::MakeLines(elements, layer, geometry.ToPaintGeometry(),
				TArray<FVector2f>{center - axis, center + axis}, ESlateDrawEffect::None, lifeColor * tint, true, 7.f);
		}
	}

	const auto* arcade = connected ? car->FindComponentByClass<UGArcadeVehicleComponent>() : nullptr;
	const float baseKmh = arcade ? arcade->GetTuningData().Handling.TopSpeedKmh : FGArcadeHandlingSettings{}.TopSpeedKmh;
	const float scaleKmh = FMath::Max(1.f, baseKmh) / FMath::Clamp(baseSpeedFraction, 0.01f, 1.f);
	const float needle = 138.f + 264.f * FMath::Clamp(FMath::Abs(speed) / scaleKmh, 0.f, 1.f);
	arc(138.f, 138.f + 264.f * FMath::Clamp(limit / scaleKmh, 0.f, 1.f), 104.f, 8.f, red);
	FSlateDrawElement::MakeLines(elements, ++layer, geometry.ToPaintGeometry(),
		TArray<FVector2f>{point(needle, -14.f), point(needle, 99.f)}, ESlateDrawEffect::None, amber * tint, true, 4.f);
	arc(0.f, 360.f, 4.f, 8.f, amber);
	const int32 value = FMath::RoundToInt(FMath::Abs(speed));
	const FString readout = connected ? FString::FromInt(value) : TEXT("--");
	const auto measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto label = [&](const FString& text, int32 size, float y, FLinearColor color)
	{
		auto font = FCoreStyle::GetDefaultFontStyle(TEXT("BoldItalic"), size);
		font.LetterSpacing = 70;
		const float width = measure->Measure(text, font).X;
		FSlateDrawElement::MakeText(elements, ++layer, geometry.ToPaintGeometry(FVector2f(160, 80),
			FSlateLayoutTransform(FVector2f(160.f - width * .5f, y))), text, font,
			ESlateDrawEffect::None, tint * color);
	};
	label(readout, 40, 165.f, slow ? FLinearColor(1.f, .35f, .12f) : cream);
	const FText unit = speed < -.5f ? NSLOCTEXT("DrivingUI", "ReverseSpeed", "R KM/H") :
		NSLOCTEXT("DrivingUI", "Speed", "KM/H");
	label(unit.ToString(), 16, 226.f, cream);
	return layer;
}
