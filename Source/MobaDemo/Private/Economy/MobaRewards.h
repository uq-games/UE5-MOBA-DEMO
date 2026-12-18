#pragma once

#include "GameplayTagContainer.h"

class AActor;
class AMobaGameState;
class AMobaPlayerState;

// Stateless, authoritative economy rules. Match events and timers remain on GameMode.
namespace MobaRewards
{
AMobaPlayerState* ResolveOwner(AActor* Source);
void PayIncome(const AMobaGameState& Match);
void Grant(const AMobaGameState& Match, AMobaPlayerState& Recipient, AActor& Victim, FGameplayTag UnitType);
}
