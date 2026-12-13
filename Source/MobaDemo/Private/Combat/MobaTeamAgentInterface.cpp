#include "Combat/MobaTeamAgentInterface.h"
#include "GameFramework/Actor.h"

bool IMobaTeamAgentInterface::AreHostile(const AActor* First, const AActor* Second)
{
	if (!IsValid(First) || !IsValid(Second) || First == Second
		|| !First->Implements<UMobaTeamAgentInterface>() || !Second->Implements<UMobaTeamAgentInterface>())
	{
		return false;
	}
	const FGameplayTag FirstTeam = Execute_GetMobaTeamTag(First);
	const FGameplayTag SecondTeam = Execute_GetMobaTeamTag(Second);
	return FirstTeam.IsValid() && SecondTeam.IsValid() && FirstTeam != SecondTeam;
}
