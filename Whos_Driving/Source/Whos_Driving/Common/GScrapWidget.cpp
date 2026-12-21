#include "GScrapWidget.h"

#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#if WITH_EDITOR
#include "Blueprint/WidgetTree.h"
#include "Components/RetainerBox.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#endif

namespace
{
	TAutoConsoleVariable<float> uiMotion(TEXT("wd.UI.Motion"), 1.f,
		TEXT("Interface motion strength, 0 (off) to 1 (default)."));
}

void UGScrapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// A widget may return to the viewport with its previous translation intact.
	for (const FLayer& layer : layers)
	{
		if (UWidget* widget = layer.widget.Get())
		{
			widget->SetRenderTranslation(layer.origin);
		}
	}
	layers.Reset();
#if WITH_EDITOR
	// A cold shader cache must not blank the HUD while previewing a map.
	WidgetTree->ForEachWidget([](UWidget* widget)
	{
		auto* retainer = Cast<URetainerBox>(widget);
		if (!retainer || !retainer->GetName().StartsWith(TEXT("Visor_"))) return;
		if (auto* effect = retainer->GetEffectMaterial())
		{
			// Compile only the common UI material on first use, never the level's shader queue.
			UMaterial* material = effect->GetMaterial();
			material->EnsureIsComplete();
			retainer->SetRetainRendering(material->IsComplete());
		}
	});
#endif
	operatorImage = Cast<UImage>(GetWidgetFromName(TEXT("Pilot")));
	mainButtons = GetWidgetFromName(TEXT("main_buttons_vb"));
	offset = FVector2D::ZeroVector;
	hasView = false;
	auto addLayer = [this](const TCHAR* name, float depth)
	{
		if (UWidget* widget = GetWidgetFromName(FName(name)))
		{
			layers.Add(FLayer{widget, widget->GetRenderTransform().Translation, depth});
		}
	};

	driving = GetWidgetFromName(TEXT("hp_scalebox")) != nullptr;
	if (driving)
	{
		pausePanel = Cast<UPanelWidget>(GetWidgetFromName(TEXT("pauseScaleBox")));
		controls = GetWidgetFromName(TEXT("hintText"));
		// Never translate the aiming, repair, or interaction layers.
		addLayer(TEXT("Visor_hp_scalebox"), 0.4f);
		addLayer(TEXT("Visor_ammo_scalebox"), 0.4f);
		addLayer(TEXT("Visor_scrap_scalebox"), 0.4f);
		return;
	}
	addLayer(TEXT("Background"), -0.65f);
	addLayer(TEXT("Pilot"), 0.7f);
	addLayer(TEXT("Visor_GameTitle"), 0.3f);
}

void UGScrapWidget::NativeTick(const FGeometry& geometry, float deltaTime)
{
	Super::NativeTick(geometry, deltaTime);
	if (controls.IsValid() && pausePanel.IsValid())
	{
		const auto* pause = pausePanel->GetChildAt(0);
		const bool show = pause && pause->IsVisible() && pausePanel->IsVisible();
		const auto visibility = show ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (controls->GetVisibility() != visibility)
		{
			controls->SetVisibility(visibility);
		}
	}
	if (layers.IsEmpty() || deltaTime <= 0.f)
	{
		return;
	}

	// The settings and session lists occupy the portrait area.
	if (operatorImage.IsValid() && mainButtons.IsValid())
	{
		const auto color = mainButtons->IsVisible() ? FLinearColor::White : FLinearColor(0.035f, 0.045f, 0.065f);
		if (operatorImage->GetColorAndOpacity() != color)
		{
			operatorImage->SetColorAndOpacity(color);
		}
	}

	FVector2D target = FVector2D::ZeroVector;
	if (APlayerController* pc = GetOwningPlayer())
	{
		if (driving)
		{
			FVector location;
			FRotator view;
			pc->GetPlayerViewPoint(location, view);
			const FRotator delta = (view - previousView).GetNormalized();
			// Ignore camera cuts and seat transitions.
			if (hasView && FMath::Abs(delta.Yaw) < 30 && FMath::Abs(delta.Pitch) < 30)
			{
				target = FVector2D(-delta.Yaw, delta.Pitch) * (0.045 / deltaTime);
			}
			previousView = view;
			hasView = true;
		}
		else
		{
			float x, y;
			int32 width, height;
			pc->GetViewportSize(width, height);
			if (width > 0 && height > 0 && pc->GetMousePosition(x, y))
			{
				target = FVector2D((x / width - 0.5f) * 16, (y / height - 0.5f) * 10);
			}
		}
	}

	target.X = FMath::Clamp(target.X, -8., 8.);
	target.Y = FMath::Clamp(target.Y, -5., 5.);
	const float strength = FMath::Clamp(uiMotion.GetValueOnGameThread(), 0.f, 1.f);
	offset = strength == 0.f ? FVector2D::ZeroVector :
		FMath::Lerp(offset, target * strength, 1.f - FMath::Exp(-deltaTime * (driving ? 10.f : 6.f)));
	for (const FLayer& layer : layers)
	{
		if (UWidget* widget = layer.widget.Get())
		{
			widget->SetRenderTranslation(layer.origin + offset * layer.depth);
		}
	}
}
