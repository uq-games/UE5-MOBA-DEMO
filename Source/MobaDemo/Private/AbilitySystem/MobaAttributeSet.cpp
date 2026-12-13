#include "AbilitySystem/MobaAttributeSet.h"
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
}

void UMobaAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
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
	else if (Attribute == GetMoveSpeedAttribute() || Attribute == GetShieldAttribute() || Attribute == GetAbilityPowerAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UMobaAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float LocalIncomingDamage = GetIncomingDamage();
		SetIncomingDamage(0.0f);

		const AActor* Owner = Data.Target.GetOwner();
		if (!IsValid(Owner) || !Owner->HasAuthority() || !FMath::IsFinite(LocalIncomingDamage) || LocalIncomingDamage <= 0.0f)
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
		if (Data.Target.HasMatchingGameplayTag(MobaTags::State_Debug_God)) return;
#endif
		const float PreviousHealth = GetHealth();
		const float MitigatedDamage = FMath::Min(PreviousHealth + GetShield(),
			LocalIncomingDamage * (100.0f / (100.0f + FMath::Max(GetArmor(), 0.0f))));
		const float Absorbed = FMath::Min(GetShield(), MitigatedDamage);
		const float HealthDamage = MitigatedDamage - Absorbed;
		if (Absorbed > 0) SetShield(GetShield() - Absorbed);
		if (HealthDamage > 0) SetHealth(FMath::Max(0.f, PreviousHealth - HealthDamage));
		AActor* Attacker = Data.EffectSpec.GetEffectContext().GetEffectCauser();
		if (!Cast<IMobaCombatUnitInterface>(Attacker))
		{
			Attacker = Data.EffectSpec.GetEffectContext().GetInstigator();
			if (const auto* State = Cast<APlayerState>(Attacker))
				Attacker = State->GetPawn();
		}
		if (Absorbed > 0)
		{
			UE_LOG(LogTemp, Verbose, TEXT("Shield absorbed %f"), Absorbed);
			OnShieldAbsorbedDamage.Broadcast(Victim, Attacker, Absorbed);
		}
		if (HealthDamage > 0 && IsValid(Victim))
		{
			FGameplayCueParameters Cue(Data.EffectSpec.GetEffectContext());
			Cue.RawMagnitude = HealthDamage;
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
