#include "Framework/MobaGameState.h"
#include "Net/UnrealNetwork.h"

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
	DOREPLIFETIME(AMobaGameState, MatchResult);
}
