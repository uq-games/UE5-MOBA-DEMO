#include "MobaPackageSmoke.h"

#if UE_BUILD_DEVELOPMENT
#include "AbilitySystem/MobaAttributeSet.h"
#include "Abilities/GameplayAbility.h"
#include "Character/MobaHeroCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Engine/Engine.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "GameplayEffect.h"
#include "Hero/MobaHeroDefinition.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaCuePalette.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

void FMobaPackageSmoke::Start()
{
	Started = 0;
	Timer = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FMobaPackageSmoke::Sample), .25f);
}

void FMobaPackageSmoke::Stop()
{
	FTSTicker::RemoveTicker(Timer);
	Timer.Reset();
}

bool FMobaPackageSmoke::ClientAssets(const AMobaGameState& State)
{
	WaitingFor = TEXT("client graphics and audio");
	if (!FApp::CanEverRender() || !State.GetWorld()->AllowAudioPlayback())
		return false;

	// Inspect the game's own asynchronous preload. A synchronous load here could mask a broken binding.
	const auto* Audio = State.BattleAudio.Get();
	WaitingFor = TEXT("audio bank + impact mix");
	if (!Audio || Audio->Clips.Num() != 70 || !Audio->ImpactDuck.IsValid())
		return false;
	TSet<const USoundCue*> Cues;
	for (const auto& Pair : Audio->Clips)
	{
		const USoundCue* Cue = Cast<USoundCue>(Pair.Value.Get());
		if (!Cue || !Cue->FirstNode)
		{
			WaitingFor = Pair.Value.ToString();
			return false;
		}
		Cues.Add(Cue);
	}
	int32 Waves = 0;
	for (TObjectIterator<USoundWave> It; It; ++It)
		if (It->GetOutermost()->GetName().StartsWith(TEXT("/Game/Assets/Audio/Waves/")))
			++Waves;
	if (Cues.Num() != 70 || Waves != 177)
	{
		WaitingFor = FString::Printf(TEXT("cues=%d waves=%d"), Cues.Num(), Waves);
		return false;
	}

	WaitingFor = TEXT("combat materials + meshes");
	const auto* FX = State.CombatEffects.Get();
	if (!FX || !FX->GuideMaterial || !FX->OverheadMaterial || FX->Styles.IsEmpty())
		return false;
	for (const auto& Pair : FX->VolumeMaterials)
		if (!IsValid(Pair.Value.Get()))
			return false;
	for (const auto& Pair : FX->VolumeMeshes)
		if (!IsValid(Pair.Value.Get()))
			return false;
	for (const FName Key : {FName("Slash"), FName("Laser"), FName("Sundial"), FName("Dome")})
		if (!FX->VolumeMaterials.Contains(Key))
			return false;
	for (const FName Key : {FName("Whirl"), FName("Ray"), FName("Crescent"), FName("Skyfall"), FName("Dome")})
		if (!FX->VolumeMeshes.Contains(Key))
			return false;

	WaitingFor = TEXT("catalog icons");
	for (const auto& Hero : State.HeroCatalog)
	{
		if (!Hero->HeroPortrait || Hero->AbilityDisplayMap.Num() < 5)
			return false;
		for (const auto& Pair : Hero->AbilityDisplayMap)
			if (!Pair.Value.Icon)
				return false;
	}
	for (const auto& Item : State.Economy->Catalog)
		if (!Item->Icon)
			return false;

	UE_LOG(LogTemp, Display, TEXT("SMOKE20 ASSETS audio=%d waves=%d mix=1 materials=%d meshes=%d styles=%d icons=1"),
	       Cues.Num(), Waves, FX->VolumeMaterials.Num(), FX->VolumeMeshes.Num(), FX->Styles.Num());
	return true;
}

bool FMobaPackageSmoke::Ready(UWorld& World)
{
	const auto* Driver = World.GetNetDriver();
	const auto* State = World.GetGameState<AMobaGameState>();
	const bool bServer = World.GetNetMode() != NM_Client;
	const bool bDedicated = World.GetNetMode() == NM_DedicatedServer;
	const int32 ExpectedConnections = bDedicated ? 2 : 1;
	const bool bCooked = FPlatformProperties::RequiresCookedData();
	const bool bEditorTools = FModuleManager::Get().IsModuleLoaded(TEXT("MobaTools"));
	WaitingFor = TEXT("connected 1v1 on Mojia");
	if (!Driver || !State || !World.HasBegunPlay() || State->HasAuthority() != bServer ||
	    World.GetOutermost()->GetName() != TEXT("/Game/Assets/Maps/L_Mojia1v1") ||
	    (bServer ? Driver->ClientConnections.Num() != ExpectedConnections : !Driver->ServerConnection) ||
	    State->PlayerArray.Num() != 2 || State->MatchResult.Phase != EMobaMatchPhase::InProgress || State->BattleStart <= 0)
		return false;
	WaitingFor = TEXT("runtime catalogs");
	if ((bCooked && bEditorTools) || State->HeroCatalog.Num() != 3 ||
	    !State->Economy || State->Economy->Catalog.Num() != 7)
		return false;
	for (const auto& Item : State->Economy->Catalog)
		if (!Item || !Item->ItemEffectClass || Item->ItemId.IsNone() || State->Economy->Find(Item->ItemId) != Item.Get())
			return false;
	for (const auto& Hero : State->HeroCatalog)
	{
		if (!Hero || State->Hero(Hero->HeroId) != Hero.Get() || !Hero->DefaultAttributesEffect ||
		    Hero->StartupAbilities.Num() != 6)
			return false;
		for (const auto& Ability : Hero->StartupAbilities)
			if (!Ability)
				return false;
	}

	WaitingFor = TEXT("two locked players on distinct teams");
	TSet<FGameplayTag> Teams;
	for (const auto& Player : State->PlayerArray)
	{
		const auto* PS = Cast<AMobaPlayerState>(Player.Get());
		if (!PS || !PS->GetTeamTag().IsValid() || !PS->bHeroLockedIn || !State->Hero(PS->SelectedHeroId))
			return false;
		Teams.Add(PS->GetTeamTag());
	}
	if (Teams.Num() != 2)
		return false;

	// Only each owner's controller, pawn and ability list must be present on a client. Fog hides the enemy pawn.
	WaitingFor = TEXT("possessed hero and replicated GAS ability list");
	int32 Verified = 0;
	int32 LocalPlayers = 0;
	FString Picks;
	for (auto It = World.GetPlayerControllerIterator(); It; ++It)
	{
		const auto* PC = Cast<AMobaPlayerController>(It->Get());
		const auto* PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
		const auto* Hero = PS ? State->Hero(PS->SelectedHeroId) : nullptr;
		const auto* Pawn = PC ? PC->GetPawn<AMobaHeroCharacter>() : nullptr;
		const auto* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
		if (!Hero || !Pawn || !Pawn->IsA(Hero->HeroPawnClass) || PC->HasAuthority() != bServer ||
		    !ASC || ASC->GetOwnerActor() != PS || ASC->GetAvatarActor() != Pawn ||
		    !PS->GetAttributeSet() || PS->GetAttributeSet()->GetHealth() <= 0 ||
		    ASC->GetActivatableAbilities().Num() < Hero->StartupAbilities.Num())
			return false;
		if (PC->IsLocalController())
			++LocalPlayers;
		if (Verified++ > 0)
			Picks.AppendChar(TEXT(','));
		Picks += PS->SelectedHeroId.ToString();
	}
	if (Verified != (bServer ? 2 : 1) || LocalPlayers != (bDedicated ? 0 : 1))
		return false;
	if (!bDedicated && !bAssetsReady)
	{
		bAssetsReady = ClientAssets(*State);
		if (!bAssetsReady)
			return false;
	}
	if (!StableFrom)
		UE_LOG(LogTemp, Display, TEXT("SMOKE20 READY mode=%s map=%s GameState=%s BattleStart=%.6f players=%d HeroCatalog=%d items=%d ASC=%d picks=%s cooked=%d tools=%d"),
		       bDedicated ? TEXT("NM_DedicatedServer") : (bServer ? TEXT("NM_ListenServer") : TEXT("NM_Client")),
		       *World.GetOutermost()->GetName(),
		       *State->GetClass()->GetName(), State->BattleStart, State->PlayerArray.Num(), State->HeroCatalog.Num(),
		       State->Economy->Catalog.Num(), Verified, *Picks, bCooked, bEditorTools);
	return true;
}

bool FMobaPackageSmoke::Sample(float)
{
	const double Now = FPlatformTime::Seconds();
	if (!Started)
		Started = Now;
	if (Now - Started > 200.)
	{
		UE_LOG(LogTemp, Error, TEXT("SMOKE20 TIMEOUT %s"), *WaitingFor);
		FPlatformMisc::RequestExitWithStatus(false, 3, TEXT("MobaPackageSmoke timeout"));
		return false;
	}
	// An early client exit removes its PlayerState from its peer. Keep the first client connected until
	// the launcher has observed a complete sample on every process, without issuing any gameplay RPC.
	if (bWaitingForPeers)
	{
		if (!FPaths::FileExists(FPaths::ProjectSavedDir() / TEXT("MobaSmoke.Release")))
			return true;
		UE_LOG(LogTemp, Display, TEXT("SMOKE20 RELEASE"));
		FPlatformMisc::RequestExit(false, TEXT("MobaPackageSmoke peers complete"));
		return false;
	}
	if (!GEngine)
		return true;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		UWorld* World = Context.World();
		if (!World || Context.WorldType != EWorldType::Game)
			continue;
		if (World->GetNetMode() == NM_Standalone)
		{
			if (World->HasBegunPlay() && !World->GetNetDriver() &&
			    FParse::Param(FCommandLine::Get(), TEXT("server")) && !IsRunningDedicatedServer())
			{
				UE_LOG(LogTemp, Display, TEXT("SMOKE20 STANDALONE mode=NM_Standalone map=%s driver=0 dedicated=0"),
				       *World->GetOutermost()->GetName());
				FPlatformMisc::RequestExit(false, TEXT("MobaPackageSmoke standalone result"));
				return false;
			}
			continue;
		}
		const bool bServer = World->GetNetMode() != NM_Client;
		if (bDraining)
		{
			if (World->GetNetDriver() && World->GetNetDriver()->ClientConnections.IsEmpty())
			{
				UE_LOG(LogTemp, Display, TEXT("SMOKE20 DRAINED connections=0"));
				FPlatformMisc::RequestExit(false, TEXT("MobaPackageSmoke server complete"));
				return false;
			}
			return true;
		}
		if (!Ready(*World))
		{
			StableFrom = 0;
			break;
		}
		if (!StableFrom)
			StableFrom = Now;
#if !UE_SERVER
		if (bAssetsReady && !bCaptured && Now - StableFrom >= 2.)
		{
			bCaptured = true;
			const auto* PC = World->GetFirstPlayerController();
			const auto* Pawn = PC ? PC->GetPawn<AMobaHeroCharacter>() : nullptr;
			const auto* Mesh = Pawn ? Pawn->GetMesh() : nullptr;
			const float Rendered = Mesh ? Mesh->GetLastRenderTimeOnScreen() : -1.f;
			const double Age = World->GetTimeSeconds() - Rendered;
			UE_LOG(LogTemp, Display, TEXT("SMOKE20 DRAW mesh=%s proxy=%d visible=%d pending=%d rendered=%.4f age=%.4f"),
			       *GetNameSafe(Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr), Mesh && Mesh->GetSceneProxy(),
			       Mesh && Mesh->IsVisible() && !Pawn->IsHidden(), Mesh && Mesh->IsPSOPrecaching(), Rendered, Age);
			if (!Mesh || !Mesh->GetSkeletalMeshAsset() || !Mesh->GetSceneProxy() || !Mesh->IsVisible() ||
			    Pawn->IsHidden() || Rendered <= 0 || Age > .75)
				UE_LOG(LogTemp, Error, TEXT("SMOKE20 local hero missing from the rendered game viewport"));
			const FString Frame = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / TEXT("MobaPackageSmoke.png"));
			FScreenshotRequest::RequestScreenshot(Frame, true, false, false, FIntRect(), true);
			UE_LOG(LogTemp, Display, TEXT("SMOKE20 FRAME %s"), *Frame);
		}
#endif
		if (Now - StableFrom < (bServer ? 18. : 23.))
			return true;
		UE_LOG(LogTemp, Display, TEXT("SMOKE20 PASS stable=%.3f"), Now - StableFrom);
		if (!bServer)
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("MobaSmokeSync")))
			{
				bWaitingForPeers = true;
				WaitingFor = TEXT("the second client");
				return true;
			}
			FPlatformMisc::RequestExit(false, TEXT("MobaPackageSmoke client complete"));
			return false;
		}
		bDraining = true;
		WaitingFor = TEXT("client disconnects");
		return true;
	}
	if (Now > ReportAt)
	{
		ReportAt = Now + 5.;
		UE_LOG(LogTemp, Display, TEXT("SMOKE20 WAIT %s"), *WaitingFor);
	}
	return true;
}
#endif
