#if WITH_EDITOR
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "UI/MobaHUDWidget.h"
#include "UnrealClient.h"

namespace
{
// Standalone -game only. Drive the same bound buttons as a player, without bypassing selection or the bot flow.
void VerifySolo(UWorld* World)
{
	if (!World || GIsEditor || World->GetNetMode() != NM_Standalone ||
	    !FParse::Param(FCommandLine::Get(), TEXT("MobaSoloSmoke")))
		return;
	const bool Draft = World->URL.GetOption(TEXT("Draft="), nullptr) != nullptr;
	auto After = [World](float Delay, auto Action) {
		FTimerHandle Timer;
		World->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(World, Action), Delay, false);
	};
	auto Capture = [](const TCHAR* Name) {
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
		    FPaths::ProjectSavedDir() / TEXT("Phase10_Verification") / Name), true, false);
	};
	if (Draft)
	{
		After(4, [Capture]() { Capture(TEXT("SoloSelection.png")); });
		After(6, [World]() {
			TArray<UUserWidget*> Widgets;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UMobaHUDWidget::StaticClass(), true);
			if (Widgets.Num() == 1)
				for (const TCHAR* Name : {TEXT("Hero0"), TEXT("SoloButton")})
					if (auto* Button = Cast<UButton>(Widgets[0]->GetWidgetFromName(Name)); Button && Button->GetIsEnabled())
						Button->OnClicked.Broadcast();
		});
	}
	After(11, [World, Capture, Draft]() {
		Capture(Draft ? TEXT("SoloDraft.png") : TEXT("SoloDirect.png"));
		auto* GS = World->GetGameState<AMobaGameState>();
		auto* View = World->GetGameViewport() ? World->GetGameViewport()->Viewport : nullptr;
		if (!GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress || !View ||
		    View->GetWindowMode() == EWindowMode::Windowed || View->GetSizeXY() != FIntPoint(1920, 1080))
			return;
		FName Player, Enemy;
		for (APlayerState* State : GS->PlayerArray)
			if (auto* PS = Cast<AMobaPlayerState>(State); PS && PS->GetPawn())
				(PS->IsABot() ? Enemy : Player) = PS->SelectedHeroId;
		if (!Player.IsNone() && !Enemy.IsNone())
			UE_LOG(LogTemp, Display, TEXT("SOLO PASS player=%s enemy=%s fullscreen 1920x1080"),
			       *Player.ToString(), *Enemy.ToString());
	});
	After(13, []() { FPlatformMisc::RequestExit(false); });
}
FAutoConsoleCommandWithWorld SoloCommand(TEXT("Moba.VerifySolo"), TEXT("PlayMobaSolo.ps1 -Verify"),
                                        FConsoleCommandWithWorldDelegate::CreateStatic(VerifySolo));
}
#endif
