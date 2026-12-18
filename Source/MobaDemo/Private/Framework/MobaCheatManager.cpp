#include "Framework/MobaCheatManager.h"
#include "Misc/CommandLine.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaLaneSpawner.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "Economy/MobaInventoryComponent.h"
#include "MobaGameplayTags.h"
#include "EngineUtils.h"

namespace MobaDemoCommand
{
enum EAction : uint8
{
	Gold,
	Level,
	Reset,
	Wave,
	God
};
} // namespace MobaDemoCommand
void UMobaCheatManager::Submit(uint8 Action, int32 Value)
{
#if !UE_BUILD_SHIPPING
	if (auto *PC = Cast<AMobaPlayerController>(GetOuter()))
		PC->Server_DemoCommand(Action, Value);
#endif
}
void UMobaCheatManager::MobaAddGold(int32 Amount)
{
	Submit(MobaDemoCommand::Gold, Amount);
}
void UMobaCheatManager::MobaSetLevel(int32 TargetLevel)
{
	Submit(MobaDemoCommand::Level, TargetLevel);
}
void UMobaCheatManager::MobaResetCooldowns()
{
	Submit(MobaDemoCommand::Reset);
}
void UMobaCheatManager::MobaSpawnWave()
{
	Submit(MobaDemoCommand::Wave);
}
void UMobaCheatManager::MobaToggleGod()
{
	Submit(MobaDemoCommand::God);
}

void AMobaPlayerController::Server_DemoCommand_Implementation(uint8 Action, int32 Value)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority() || (GetWorld()->WorldType != EWorldType::PIE && GetNetMode() != NM_Standalone &&
							!FParse::Param(FCommandLine::Get(), TEXT("MobaDemoCheats"))))
		return;
	auto *PS = GetPlayerState<AMobaPlayerState>();
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	if (!GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress || !PS || PS->GetOwner() != this || !GetPawn() ||
		!PS->Inventory)
		return;
	auto *ASC = PS->GetAbilitySystemComponent();
	auto *Inv = PS->Inventory.Get();
	if (!ASC || !PS->GetAttributeSet())
		return;
	switch (Action)
	{
	case MobaDemoCommand::Gold:
		Inv->Award(FMath::Clamp(Value, 0, 1000000), 0);
		break;
	case MobaDemoCommand::Level:
		// Growth is additive. Never forge a lower level while retaining the higher attributes.
		Inv->Award(0, 0);
		while (Inv->Wallet.Level < FMath::Clamp(Value, 1, 15))
		{
			const int32 Old = Inv->Wallet.Level;
			Inv->Award(0, FMath::Max(0, Inv->Wallet.NextLevelExp - Inv->Wallet.Experience));
			if (Old == Inv->Wallet.Level)
				break;
		}
		break;
	case MobaDemoCommand::Reset: {
		FGameplayTagContainer CooldownTags;
		for (const auto &Spec : ASC->GetActivatableAbilities())
			if (Spec.Ability)
				if (const auto *CDs = Spec.Ability->GetCooldownTags())
					CooldownTags.AppendTags(*CDs);
		if (!CooldownTags.IsEmpty())
			ASC->RemoveActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags));
		PS->GetAttributeSet()->SetMana(PS->GetAttributeSet()->GetMaxMana());
		if (auto *Charges = GetPawn()->FindComponentByClass<UMobaAbilityCharges>())
		{
			Charges->Stop();
			Charges->State.Current = Charges->Capacity;
			GetPawn()->ForceNetUpdate();
		}
		break;
	}
	case MobaDemoCommand::Wave:
		for (TActorIterator<AMobaLaneSpawner> It(GetWorld()); It; ++It)
			It->BeginWave();
		break;
	case MobaDemoCommand::God:
		if (ASC->HasMatchingGameplayTag(MobaTags::State_Debug_God))
			ASC->RemoveLooseGameplayTag(MobaTags::State_Debug_God, 1, EGameplayTagReplicationState::TagOnly);
		else
			ASC->AddLooseGameplayTag(MobaTags::State_Debug_God, 1, EGameplayTagReplicationState::TagOnly);
		break;
	default:
		return;
	}
	PS->ForceNetUpdate();
#endif
}
