#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Combat/MobaUnitDeathListener.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "GameplayEffectExtension.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

UMobaAttributeSet::UMobaAttributeSet()
{
	InitCritDamage(1.5f);
}

void UMobaAttributeSet::OnRep_CritChance(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, CritChance, Previous);
}
void UMobaAttributeSet::OnRep_CritDamage(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, CritDamage, Previous);
}
void UMobaAttributeSet::OnRep_Energy(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Energy, Previous);
}
void UMobaAttributeSet::OnRep_MaxEnergy(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, MaxEnergy, Previous);
}
void UMobaAttributeSet::OnRep_DamageReduction(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, DamageReduction, Previous);
}
void UMobaAttributeSet::OnRep_LifeSteal(const FGameplayAttributeData& Previous)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, LifeSteal, Previous);
}
void UMobaAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	if (Attribute == GetMaxEnergyAttribute() && GetEnergy() > NewValue && GetOwningAbilitySystemComponent() &&
	    GetOwningAbilitySystemComponent()->IsOwnerActorAuthoritative())
		SetEnergy(FMath::Max(0.f, NewValue));
}

void UMobaAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, CritChance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, CritDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Energy, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, MaxEnergy, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, DamageReduction, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, LifeSteal, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, AbilityPower, COND_None, REPNOTIFY_Always);

	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, MaxMana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, AttackDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Armor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, MoveSpeed, COND_None, REPNOTIFY_Always);
}

void UMobaAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetCritChanceAttribute() || Attribute == GetLifeStealAttribute())
		NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
	if (Attribute == GetCritDamageAttribute())
		NewValue = FMath::Max(1.f, NewValue);
	if (Attribute == GetMaxEnergyAttribute())
		NewValue = FMath::Max(0.f, NewValue);
	if (Attribute == GetEnergyAttribute())
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxEnergy());
	if (Attribute == GetDamageReductionAttribute())
		NewValue = FMath::Clamp(NewValue, 0.f, .9f);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
	}
	else if (Attribute == GetMaxManaAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetMoveSpeedAttribute() || Attribute == GetShieldAttribute() ||
	         Attribute == GetAbilityPowerAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UMobaAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	const auto& Changed = Data.EvaluatedData.Attribute;
	if (Changed == GetCritChanceAttribute())
		SetCritChance(FMath::Clamp(GetCritChance(), 0.f, 1.f));
	if (Changed == GetLifeStealAttribute())
		SetLifeSteal(FMath::Clamp(GetLifeSteal(), 0.f, 1.f));
	if (Changed == GetCritDamageAttribute())
		SetCritDamage(FMath::Max(1.f, GetCritDamage()));
	if (Changed == GetDamageReductionAttribute())
		SetDamageReduction(FMath::Clamp(GetDamageReduction(), 0.f, .9f));
	if (Changed == GetMaxEnergyAttribute())
		SetMaxEnergy(FMath::Max(0.f, GetMaxEnergy()));
	if (Changed == GetEnergyAttribute() || Changed == GetMaxEnergyAttribute())
		SetEnergy(FMath::Clamp(GetEnergy(), 0.f, GetMaxEnergy()));

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float LocalIncomingDamage = GetIncomingDamage();
		SetIncomingDamage(0.0f);

		const AActor* Owner = Data.Target.GetOwner();
		if (!IsValid(Owner) || !Owner->HasAuthority() || !FMath::IsFinite(LocalIncomingDamage) ||
		    LocalIncomingDamage <= 0.0f)
		{
			return;
		}

		AActor* Victim = Data.Target.GetAvatarActor();
		auto* Unit = Cast<IMobaCombatUnitInterface>(Victim);
		if (!IsValid(Victim) || !Unit || !Unit->IsTargetableForCombat())
		{
			return;
		}

#if !UE_BUILD_SHIPPING
		if (Data.Target.HasMatchingGameplayTag(MobaTags::State_Debug_God))
			return;
#endif
		const float PreviousHealth = GetHealth();
		const float MitigatedDamage = FMath::Min(
		    PreviousHealth + GetShield(), LocalIncomingDamage * (1.f - FMath::Clamp(GetDamageReduction(), 0.f, .9f)) *
		                                      (100.0f / (100.0f + FMath::Max(GetArmor(), 0.0f))));
		const float Absorbed = FMath::Min(GetShield(), MitigatedDamage);
		const float HealthDamage = MitigatedDamage - Absorbed;
		if (Absorbed > 0)
			SetShield(GetShield() - Absorbed);
		if (HealthDamage > 0)
			SetHealth(FMath::Max(0.f, PreviousHealth - HealthDamage));
		AActor* Attacker = Data.EffectSpec.GetEffectContext().GetEffectCauser();
		if (!Cast<IMobaCombatUnitInterface>(Attacker))
		{
			Attacker = Data.EffectSpec.GetEffectContext().GetInstigator();
			if (const auto* State = Cast<APlayerState>(Attacker))
				Attacker = State->GetPawn();
		}
		if (IsValid(Attacker) && Attacker != Victim && MitigatedDamage > 0 &&
		    (Data.Target.HasMatchingGameplayTag(MobaTags::State_Ability_Recalling) ||
		     Data.Target.HasMatchingGameplayTag(MobaTags::State_Ability_CloudRecall)))
		{
			FGameplayTagContainer Recall(MobaTags::Ability_Utility_Recall);
			Data.Target.CancelAbilities(&Recall);
		}
		if (Absorbed > 0)
		{
			UE_LOG(LogTemp, Verbose, TEXT("Shield absorbed %f"), Absorbed);
			OnShieldAbsorbedDamage.Broadcast(Victim, Attacker, Absorbed);
		}
		if (HealthDamage > 0 && IsValid(Victim))
		{
			if (Data.EffectSpec.GetDynamicAssetTags().HasTagExact(MobaTags::Data_Damage_BasicAttack) &&
			    !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure) && IsValid(Attacker) && Victim != Attacker)
			{
				auto* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Attacker);
				const auto* Stats = Source ? Source->GetSet<UMobaAttributeSet>() : nullptr;
				if (Stats && Stats->GetHealth() > 0 && Stats->GetLifeSteal() > 0 &&
				    !Source->HasMatchingGameplayTag(MobaTags::State_Dead))
					Source->SetNumericAttributeBase(
					    GetHealthAttribute(),
					    FMath::Min(Stats->GetMaxHealth(), Stats->GetHealth() + HealthDamage * Stats->GetLifeSteal()));
			}
			FGameplayCueParameters Cue(Data.EffectSpec.GetEffectContext());
			Cue.RawMagnitude = HealthDamage;
			if (Data.EffectSpec.GetDynamicAssetTags().HasTagExact(MobaTags::Data_Damage_Crit))
				Cue.AggregatedSourceTags.AddTag(MobaTags::Data_Damage_Crit);
			if (Data.EffectSpec.GetDynamicAssetTags().HasTagExact(MobaTags::Data_Damage_Empowered))
				Cue.AggregatedSourceTags.AddTag(MobaTags::Data_Damage_Empowered);
			if (Data.EffectSpec.GetDynamicAssetTags().HasTagExact(MobaTags::Data_Damage_Magic))
				Cue.AggregatedSourceTags.AddTag(MobaTags::Data_Damage_Magic);
			if (IsValid(Victim))
			{
				Cue.Location = Victim->GetActorLocation();
			}
			Data.Target.ExecuteGameplayCue(MobaTags::GameplayCue_Combat_Hit, Cue);
			if (auto* Listener = Cast<IMobaUnitDeathListener>(Victim->GetWorld()->GetAuthGameMode()))
				Listener->NotifyUnitDamaged(*Victim, Attacker, HealthDamage);
		}
		if (HealthDamage > 0 && GetHealth() <= 0.0f && IsValid(Victim))
		{
			Unit->HandleUnitDeath(Attacker);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetShieldAttribute())
	{
		SetShield(FMath::Max(GetShield(), 0.f));
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxHealthAttribute())
	{
		SetMaxHealth(FMath::Max(GetMaxHealth(), 1.0f));
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.0f, GetMaxMana()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxManaAttribute())
	{
		SetMaxMana(FMath::Max(GetMaxMana(), 0.0f));
		SetMana(FMath::Clamp(GetMana(), 0.0f, GetMaxMana()));
	}
	else if (Data.EvaluatedData.Attribute == GetMoveSpeedAttribute())
	{
		SetMoveSpeed(FMath::Max(GetMoveSpeed(), 0.0f));
	}
}

void UMobaAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Shield, OldValue);
}

void UMobaAttributeSet::OnRep_AbilityPower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, AbilityPower, OldValue);
}

void UMobaAttributeSet::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Health, OldHealth);
}

void UMobaAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, MaxHealth, OldMaxHealth);
}

void UMobaAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldMana)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Mana, OldMana);
}

void UMobaAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldMaxMana)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, MaxMana, OldMaxMana);
}

void UMobaAttributeSet::OnRep_AttackDamage(const FGameplayAttributeData& OldAttackDamage)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, AttackDamage, OldAttackDamage);
}

void UMobaAttributeSet::OnRep_Armor(const FGameplayAttributeData& OldArmor)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Armor, OldArmor);
}

void UMobaAttributeSet::OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, MoveSpeed, OldMoveSpeed);
}
