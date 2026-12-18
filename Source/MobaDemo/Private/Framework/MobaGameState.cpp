#include "Framework/MobaGameState.h"
#include "Presentation/MobaCuePalette.h"
#include "Net/UnrealNetwork.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Presentation/MobaBattleAudio.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundMix.h"
#include "Hero/MobaHeroDefinition.h"
#include "Character/MobaHeroCharacter.h"

const UMobaHeroDefinition* AMobaGameState::Hero(FName Id) const
{
	for (const auto& Entry : HeroCatalog)
		if (Entry && Entry->HeroPawnClass && Entry->HeroId == Id && !Id.IsNone())
			return Entry;
	return nullptr;
}

FName AMobaGameState::FirstPlayableHero(FName Excluding) const
{
	for (const auto& Entry : HeroCatalog)
		if (Entry && Entry->HeroId != Excluding && Hero(Entry->HeroId))
			return Entry->HeroId;
	return NAME_None;
}

void AMobaGameState::StartBattle()
{
	if (!HasAuthority() || MatchResult.Phase != EMobaMatchPhase::HeroSelect)
		return;
	MatchResult.Phase = EMobaMatchPhase::InProgress;
	BattleStart = GetServerWorldTimeSeconds();
	HeroSelectEndTime = 0;
	OnRep_MatchResult();
	ForceNetUpdate();
}

AMobaGameState::AMobaGameState()
{
}

void AMobaGameState::AddPlayerState(APlayerState* PlayerState)
{
	const int32 PreviousCount = PlayerArray.Num();
	Super::AddPlayerState(PlayerState);
	if (PlayerArray.Num() != PreviousCount)
	{
		OnRosterChanged.Broadcast();
	}
}

void AMobaGameState::RemovePlayerState(APlayerState* PlayerState)
{
	const int32 PreviousCount = PlayerArray.Num();
	Super::RemovePlayerState(PlayerState);
	if (PlayerArray.Num() != PreviousCount)
	{
		OnRosterChanged.Broadcast();
	}
}

void AMobaGameState::EndMatch(FGameplayTag Winner)
{
	if (!HasAuthority() || MatchResult.Phase == EMobaMatchPhase::Ended || !Winner.IsValid())
		return;
	MatchResult.WinningTeamTag = Winner;
	MatchResult.Phase = EMobaMatchPhase::Ended;
	OnRep_MatchResult();
	ForceNetUpdate();
}
void AMobaGameState::OnRep_MatchResult()
{
	OnMatchResultChanged.Broadcast();
}
void AMobaGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaGameState, BattleStart);
	DOREPLIFETIME(AMobaGameState, MatchResult);
	DOREPLIFETIME(AMobaGameState, HeroSelectEndTime);
}

void AMobaGameState::BeginPlay()
{
	Super::BeginPlay();
#if WITH_EDITOR
	if (CombatEffects && GetNetMode() != NM_DedicatedServer && FApp::CanEverRender())
		CombatEffects->PrepareHitDecals();
#endif
	if (!BattleAudio || GetNetMode() == NM_DedicatedServer || !GetWorld()->AllowAudioPlayback())
		return;
	TArray<FSoftObjectPath> Paths;
	for (const auto& Entry : BattleAudio->Clips)
		if (!Entry.Value.IsNull())
			Paths.Add(Entry.Value.ToSoftObjectPath());
	if (!BattleAudio->ImpactDuck.IsNull())
		Paths.Add(BattleAudio->ImpactDuck.ToSoftObjectPath());
	LoadedCues = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths);
}

void AMobaGameState::EndPlay(const EEndPlayReason::Type Reason)
{
	LoadedCues.Reset();
	Super::EndPlay(Reason);
}
