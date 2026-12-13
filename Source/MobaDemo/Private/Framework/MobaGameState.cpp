#include "Framework/MobaGameState.h"
#include "Net/UnrealNetwork.h"
#include "Hero/MobaHeroDefinition.h"
#include "Character/MobaHeroCharacter.h"

const UMobaHeroDefinition* AMobaGameState::Hero(FName Id) const
{
	for (const auto& Entry : HeroCatalog)
		if (Entry && Entry->HeroPawnClass && Entry->HeroId == Id && !Id.IsNone())
			return Entry;
	return nullptr;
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
