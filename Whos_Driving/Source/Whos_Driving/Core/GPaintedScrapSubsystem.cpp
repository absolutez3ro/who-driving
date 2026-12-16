#include "GPaintedScrapSubsystem.h"

#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Slate/SRetainerWidget.h"
#include "Widgets/SViewport.h"

namespace
{
	TAutoConsoleVariable<bool> applyPaintToUI(TEXT("wd.Style.UI"), false,
		TEXT("Apply Painted Scrap colour grading to the local screen UI."));
}

bool UGPaintedScrapSubsystem::DoesSupportWorldType(EWorldType::Type worldType) const
{
	return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UGPaintedScrapSubsystem::OnWorldBeginPlay(UWorld& world)
{
	Super::OnWorldBeginPlay(world);
	if (world.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters spawn;
	spawn.ObjectFlags |= RF_Transient;
	spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* volume = world.SpawnActor<APostProcessVolume>(spawn);
	if (volume)
	{
		volume->bUnbound = true;
		volume->bEnabled = true;
		auto& settings = volume->Settings;
		settings.bOverride_BloomIntensity = true;
		settings.BloomIntensity = 0.35f;
		settings.bOverride_VignetteIntensity = true;
		settings.VignetteIntensity = 0.18f;
		settings.bOverride_SceneFringeIntensity = true;
		settings.SceneFringeIntensity = 0.f;
		settings.bOverride_MotionBlurAmount = true;
		settings.MotionBlurAmount = 0.05f;
		if (auto* material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Materials/PaintedScrap/M_PaintedScrap_PP.M_PaintedScrap_PP")))
		{
			volume->AddOrUpdateBlendable(material);
		}
	}

	if (auto* client = world.GetGameViewport())
	{
		uiMaterial = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Materials/PaintedScrap/M_PaintedScrap_UI.M_PaintedScrap_UI"));
		client->OnTick().AddUObject(this, &UGPaintedScrapSubsystem::UpdateUI);
	}
}

void UGPaintedScrapSubsystem::OnWorldEndPlay(UWorld& world)
{
	if (auto* client = world.GetGameViewport())
	{
		client->OnTick().RemoveAll(this);
	}
	RestoreUI();
	Super::OnWorldEndPlay(world);
}

void UGPaintedScrapSubsystem::SetApplyToUI(bool enabled)
{
	applyPaintToUI->Set(enabled, ECVF_SetByConsole);
}

void UGPaintedScrapSubsystem::UpdateUI(float deltaTime)
{
	if (!applyPaintToUI.GetValueOnGameThread())
	{
		if (retainer.IsValid())
		{
			RestoreUI();
		}
		return;
	}

	auto* client = GetWorld()->GetGameViewport();
	const auto widget = client ? client->GetGameViewportWidget() : nullptr;
	if (!widget || widget->GetContent() == retainer.Pin())
	{
		return;
	}

	// The scene is rendered by SViewport itself. Only its Slate children
	// (both global and per-player layers) go through the offscreen target.
	// Keep the original layer visible during asynchronous shader compilation.
	if (!uiMaterial || uiMaterial->IsCompiling())
	{
		return;
	}
	RestoreUI();
	const auto content = widget->GetContent();
	widget->SetContent(nullptr);
	const auto layer = SNew(SRetainerWidget)[content.ToSharedRef()];
	layer->SetWorld(GetWorld());
	layer->SetTextureParameter(TEXT("Texture"));
	layer->SetEffectMaterial(uiMaterial);
	widget->SetContent(layer);
	viewport = widget;
	originalContent = content;
	retainer = layer;
}

void UGPaintedScrapSubsystem::RestoreUI()
{
	const auto widget = viewport.Pin();
	const auto layer = retainer.Pin();
	const auto content = originalContent.Pin();
	if (widget && layer && content && widget->GetContent() == layer)
	{
		layer->SetContent(SNullWidget::NullWidget);
		widget->SetContent(content);
	}
	retainer.Reset();
	originalContent.Reset();
	viewport.Reset();
}
