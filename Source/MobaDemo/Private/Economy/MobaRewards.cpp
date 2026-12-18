#include "Economy/MobaRewards.h"

#include "AbilitySystemComponent.h"
#include "AI/MobaNeutralCamp.h"
#include "Character/MobaHeroCharacter.h"
#include "Character/MobaSummonCharacter.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "MobaGameplayTags.h"

AMobaPlayerState* MobaRewards::ResolveOwner(AActor* Source)
{
	// Follow summoner ownership without awarding autonomous lane or structure kills.
	for (int32 Depth = 0; Depth < 4 && IsValid(Source); ++Depth, Source = Source->GetOwner())
	{
		if (auto* PS = Cast<AMobaPlayerState>(Source))
			return PS;
		if (auto* Hero = Cast<AMobaHeroCharacter>(Source))
			return Hero->GetPlayerState<AMobaPlayerState>();
		// Possession changes a pawn's Owner to the AI controller. The summon keeps the actual hero separately.
		if (auto* Summon = Cast<AMobaSummonCharacter>(Source))
		{
			auto* Summoner = Cast<AMobaHeroCharacter>(Summon->SummonerActor.Get());
			return Summoner ? Summoner->GetPlayerState<AMobaPlayerState>() : nullptr;
		}
		if (const auto* Unit = Cast<IMobaCombatUnitInterface>(Source))
		{
			const auto Type = Unit->GetUnitTypeTag();
			if (Type.MatchesTag(MobaTags::Unit_Minion) || Type.MatchesTag(MobaTags::Unit_Structure) ||
			    Type.MatchesTag(MobaTags::Unit_Neutral))
				return nullptr;
		}
	}
	return nullptr;
}

void MobaRewards::PayIncome(const AMobaGameState& Match)
{
	if (!Match.HasAuthority() || Match.MatchResult.Phase != EMobaMatchPhase::InProgress || !Match.Economy)
		return;
	for (APlayerState* Player : Match.PlayerArray)
		if (auto* PS = Cast<AMobaPlayerState>(Player); PS && PS->Inventory)
			PS->Inventory->Award(Match.Economy->PassiveGold, 0);
}

void MobaRewards::Grant(const AMobaGameState& Match, AMobaPlayerState& Recipient, AActor& Victim, FGameplayTag UnitType)
{
	if (!Match.HasAuthority() || Match.MatchResult.Phase != EMobaMatchPhase::InProgress || !Recipient.Inventory ||
	    !Match.Economy || !Victim.Implements<UMobaTeamAgentInterface>() ||
	    Recipient.GetTeamTag() == IMobaTeamAgentInterface::Execute_GetMobaTeamTag(&Victim))
		return;
	if (const auto* Reward = Match.Economy->Rewards.Find(UnitType))
	{
		const int32 Before = Recipient.Inventory->Wallet.Level;
		Recipient.Inventory->Award(Reward->Gold, Reward->Experience);
		if (auto* PC = Cast<AMobaPlayerController>(Recipient.GetOwner()))
			PC->Client_Reward(Victim.GetActorLocation(), Reward->Gold, Recipient.Inventory->Wallet.Level > Before);
	}
	if (auto* Creep = Cast<AMobaNeutralCreepCharacter>(&Victim))
	{
		if (auto* ASC = Recipient.GetAbilitySystemComponent())
		{
			for (const auto Effect : {Creep->KillBuffEffectClass, Creep->ManaRegenEffectClass})
				if (const auto* GE = Effect.GetDefaultObject())
					ASC->ApplyGameplayEffectToSelf(GE, 1, ASC->MakeEffectContext());
		}
	}
}
