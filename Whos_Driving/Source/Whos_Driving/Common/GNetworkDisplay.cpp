#include "GNetworkDisplay.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GGIWhosDriving.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

bool UGNetworkDisplay::DoesSupportWorldType(EWorldType::Type type) const
{
	return type == EWorldType::Game || type == EWorldType::PIE;
}

void UGNetworkDisplay::OnWorldBeginPlay(UWorld& world)
{
	Super::OnWorldBeginPlay(world);
	auto* viewport = world.GetGameViewport();
	if (!viewport || world.GetNetMode() == NM_Standalone || world.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	layer = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(12.f, 4.f)
		[
			SAssignNew(label, STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
			.ColorAndOpacity(FLinearColor(0.82f, 0.95f, 1.f))
			.ShadowOffset(FVector2D(1,1)).ShadowColorAndOpacity(FLinearColor::Black)
		];
	viewport->AddViewportWidgetContent(layer.ToSharedRef(), 100);
	world.GetTimerManager().SetTimer(timer, this, &ThisClass::Refresh, 0.5f, true, 0.f);
}

void UGNetworkDisplay::Refresh()
{
	const auto* world = GetWorld();
	const auto* pc = world->GetFirstPlayerController();
	const auto* ps = pc ? pc->GetPlayerState<APlayerState>() : nullptr;
	const auto* gs = world->GetGameState();
	const auto* gi = world->GetGameInstance<UGGIWhosDriving>();
	const bool soloHost = world->GetNetMode() == NM_ListenServer && (!gs || gs->PlayerArray.Num() < 2)
		&& gi && gi->singlePlayer;
	label->SetText(ps && !soloHost ? FText::FromString(FString::Printf(TEXT("Ping  %d ms"),
		FMath::RoundToInt(ps->GetPingInMilliseconds()))) : FText::GetEmpty());
}

void UGNetworkDisplay::OnWorldEndPlay(UWorld& world)
{
	world.GetTimerManager().ClearTimer(timer);
	if (layer && world.GetGameViewport())
	{
		world.GetGameViewport()->RemoveViewportWidgetContent(layer.ToSharedRef());
	}
	layer.Reset();
	label.Reset();
	Super::OnWorldEndPlay(world);
}
