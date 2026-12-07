#include "Framework/MobaGameMode.h"
#include "Character/MobaHeroCharacter.h"
#include "EngineUtils.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerStart.h"
#include "MobaGameplayTags.h"

namespace
{
	APlayerStart* FindTeamPlayerStart(UWorld* World, const FGameplayTag& TeamTag)
	{
		if (!TeamTag.IsValid())
		{
			return nullptr;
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

		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			APlayerStart* Start = *It;
			if (IsValid(Start) && (Start->PlayerStartTag == TagName
				|| (!MapStartTag.IsNone() && Start->PlayerStartTag == MapStartTag)))
			{
				return Start;
			}
		}
		return nullptr;
	}
}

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

		const FGameplayTag TeamTag = BlueCount <= RedCount ? MobaTags::Team_Blue : MobaTags::Team_Red;
		PS->SetTeamTag(TeamTag);

		// InitNewPlayer caches a start before the team is assigned; RestartPlayer prefers that cache.
		if (APlayerStart* TeamStart = FindTeamPlayerStart(GetWorld(), TeamTag))
		{
			NewPlayer->StartSpot = TeamStart;
		}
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

	if (APlayerStart* Start = FindTeamPlayerStart(GetWorld(), PS->GetTeamTag()))
	{
		return Start;
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

void AMobaGameMode::ScheduleHeroRespawn(AMobaHeroCharacter& Hero) const
{
	if (AMobaPlayerState* Player = Hero.GetPlayerState<AMobaPlayerState>(); HasAuthority() && IsValid(Player))
	{
		Player->ScheduleRespawn(&Hero, RespawnDelay);
	}
}

bool AMobaGameMode::TryRespawnHero(AMobaHeroCharacter& Hero) const
{
	if (!HasAuthority() || !IsValid(Hero.GetController()))
	{
		return false;
	}
	const APlayerStart* Start = FindTeamPlayerStart(GetWorld(), Hero.GetTeamTag());
	return Start && Hero.RespawnAt(*Start);
}
