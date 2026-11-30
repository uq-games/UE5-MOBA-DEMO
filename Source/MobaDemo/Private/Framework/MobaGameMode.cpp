#include "Framework/MobaGameMode.h"
#include "EngineUtils.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerStart.h"
#include "MobaGameplayTags.h"

AMobaGameMode::AMobaGameMode()
{
}

void AMobaGameMode::PostLogin(APlayerController* NewPlayer)
{
	if (!IsValid(NewPlayer))
	{
		return;
	}

	AMobaPlayerState* PS = NewPlayer->GetPlayerState<AMobaPlayerState>();
	if (IsValid(PS))
	{
		int32 BlueCount = 0;
		int32 RedCount = 0;

		if (IsValid(GameState))
		{
			for (APlayerState* ExistingPS : GameState->PlayerArray)
			{
				if (ExistingPS == PS)
				{
					continue;
				}

				const AMobaPlayerState* MobaPS = Cast<AMobaPlayerState>(ExistingPS);
				if (!IsValid(MobaPS))
				{
					continue;
				}

				if (MobaPS->GetTeamTag() == MobaTags::Team_Blue)
				{
					++BlueCount;
				}
				else if (MobaPS->GetTeamTag() == MobaTags::Team_Red)
				{
					++RedCount;
				}
			}
		}

		PS->SetTeamTag(BlueCount <= RedCount ? MobaTags::Team_Blue : MobaTags::Team_Red);
	}

	Super::PostLogin(NewPlayer);
}

AActor* AMobaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (!IsValid(Player))
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const AMobaPlayerState* PS = Player->GetPlayerState<AMobaPlayerState>();
	if (!IsValid(PS))
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const FGameplayTag TeamTag = PS->GetTeamTag();
	if (!TeamTag.IsValid())
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const FName TagName = TeamTag.GetTagName();
	FName MapStartTag = NAME_None;
	if (TeamTag == MobaTags::Team_Blue)
	{
		MapStartTag = FName(TEXT("Team_Blue"));
	}
	else if (TeamTag == MobaTags::Team_Red)
	{
		MapStartTag = FName(TEXT("Team_Red"));
	}

	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		APlayerStart* Start = *It;
		if (IsValid(Start) && (Start->PlayerStartTag == MapStartTag || Start->PlayerStartTag == TagName))
		{
			return Start;
		}
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}
