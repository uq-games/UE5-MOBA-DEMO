#include "Framework/MobaGameState.h"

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
