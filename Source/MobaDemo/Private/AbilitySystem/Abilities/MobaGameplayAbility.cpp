#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Presentation/MobaBattleAudio.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaRecovery.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UMobaGameplayAbility::CommitExecute(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                         FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::CommitExecute(Handle, ActorInfo, ActivationInfo);
	if (ActorInfo && ActorInfo->IsLocallyControlled() && ActorInfo->AvatarActor.IsValid())
	{
		auto* Source = ActorInfo->AvatarActor.Get();
		UMobaBattleAudio::Emit(Source, CastSound(), Source->GetActorLocation(), .66f);
	}
}

const TSoftObjectPtr<USoundBase>& UMobaGameplayAbility::CastSound() const
{
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	return AlternateSoundTag.IsValid() && ASC && ASC->HasMatchingGameplayTag(AlternateSoundTag)
	           ? AlternateSound : ActivationSound;
}

UMobaGameplayAbility::UMobaGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bServerRespectsRemoteAbilityCancellation = false;
	ActivationBlockedTags.AddTag(MobaTags::State_Match_Ended);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_Recalling);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_CloudRecall);
	ActivationBlockedTags.AddTag(MobaTags::State_Dead);
	ActivationBlockedTags.AddTag(MobaTags::State_CrowdControl_Stun);
	ActivationBlockedTags.AddTag(MobaTags::State_CrowdControl_Airborne);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_LiuErWCharging);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_LiuErCombo);
	ActivationBlockedTags.AddTag(MobaTags::State_Ability_LiuErUltStrikes);
}

bool UMobaGameplayAbility::GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& OutInfo) const
{
	OutInfo = FMobaAbilityPreviewInfo();
	return false;
}

float UMobaGameplayAbility::CalculateSkillDamage() const
{
	float AbilityPower = 0.f;
	float AttackDamage = 0.0f;
	if (const UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (const UMobaAttributeSet* AttributeSet = SourceASC->GetSet<UMobaAttributeSet>())
		{
			AbilityPower = AttributeSet->GetAbilityPower();
			AttackDamage = AttributeSet->GetAttackDamage();
		}
	}

	return FMath::Max(BaseDamage + AttackDamage * AttackDamageScale + AbilityPower * AbilityPowerScale, 0.0f);
}

bool UMobaGameplayAbility::ApplyDamageToTarget(AActor* TargetActor, float DamageAmount) const
{
	return ApplyTaggedDamage(TargetActor, DamageAmount, false, false);
}

bool UMobaGameplayAbility::ApplyTaggedDamage(AActor* TargetActor, float DamageAmount, bool bBasic, bool bCrit,
                                             bool bMagic) const
{
	if (!IsActive() || !HasAuthority(&CurrentActivationInfo) || !IsValid(TargetActor) || !IsValid(DamageEffectClass) ||
	    !FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f)
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
	if (!IsValid(SourceASC) || SourceASC->GetAvatarActor() != GetAvatarActorFromActorInfo() || !IsValid(TargetASC) ||
	    TargetASC->GetAvatarActor() != TargetActor)
	{
		return false;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
	if (!Spec.IsValid())
	{
		return false;
	}

	if (bBasic)
		Spec.Data->AddDynamicAssetTag(MobaTags::Data_Damage_BasicAttack);
	if (bBasic && IsEmpoweredHit())
		Spec.Data->AddDynamicAssetTag(MobaTags::Data_Damage_Empowered);
	if (bCrit)
		Spec.Data->AddDynamicAssetTag(MobaTags::Data_Damage_Crit);
	if (bMagic)
		Spec.Data->AddDynamicAssetTag(MobaTags::Data_Damage_Magic);
	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(Spec, MobaTags::Data_Damage, DamageAmount);
	return SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC).WasSuccessfullyApplied();
}

bool UMobaGameplayAbility::CanApplyCrowdControl(const AActor* Target)
{
	auto* Unit = Cast<IMobaCombatUnitInterface>(Target);
	auto* ASC = IsValid(Target) ? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Target))
	                            : nullptr;
	return ASC && Unit && Unit->IsTargetableForCombat() &&
	       !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure) &&
	       !ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Unstoppable);
}
bool UMobaGameplayAbility::ApplyBasicAttackDamage(AActor* Target, float Raw, bool bCanCrit, bool* OutWasCrit) const
{
	const auto* ASC = Cast<UMobaAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const bool Crit = bCanCrit && ASC && ASC->RollCrit();
	if (OutWasCrit)
		*OutWasCrit = Crit;
	return ApplyBasicAttackDamageWithCrit(Target, Raw, Crit);
}
bool UMobaGameplayAbility::ApplyBasicAttackDamageWithCrit(AActor* Target, float Raw, bool bForceCrit) const
{
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const float Scale = bForceCrit && ASC
	                        ? FMath::Max(1.f, ASC->GetNumericAttribute(UMobaAttributeSet::GetCritDamageAttribute()))
	                        : 1.f;
	return ApplyTaggedDamage(Target, Raw * Scale, true, bForceCrit);
}
int32 UMobaGameplayAbility::HeroLevel(const UAbilitySystemComponent* ASC)
{
	const auto* Owner = ASC ? ASC->GetOwner() : nullptr;
	const auto* Inv = Owner ? Owner->FindComponentByClass<UMobaInventoryComponent>() : nullptr;
	return Inv ? Inv->Wallet.Level : 1;
}
int32 UMobaGameplayAbility::Rank(const UAbilitySystemComponent* ASC) const
{
	return GetSkillRankForHeroLevel(HeroLevel(ASC), StartupInputTag == MobaTags::Ability_Skill_E);
}
bool UMobaGameplayAbility::CheckCost(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                     FGameplayTagContainer* Tags) const
{
	if (ManaBase <= 0)
		return Super::CheckCost(H, Info, Tags);
	auto* ASC = Info ? Info->AbilitySystemComponent.Get() : nullptr;
	return ASC &&
	       ASC->GetNumericAttribute(UMobaAttributeSet::GetManaAttribute()) >= ManaBase + ManaPerRank * (Rank(ASC) - 1);
}
void UMobaGameplayAbility::ApplyCost(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                     FGameplayAbilityActivationInfo Activation) const
{
	if (ManaBase <= 0)
		return Super::ApplyCost(H, Info, Activation);
	// The instant recovery GE accepts signed magnitudes. The cost is predicted with the same key.
	auto Spec = MakeOutgoingGameplayEffectSpec(UMobaRecoveryEffect::StaticClass(), 1);
	if (!Spec.IsValid())
		return;
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Heal, 0);
	Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Mana, -ManaBase - ManaPerRank * (Rank() - 1));
	ApplyGameplayEffectSpecToOwner(H, Info, Activation, Spec);
}
void UMobaGameplayAbility::ApplyCooldown(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                         FGameplayAbilityActivationInfo Activation) const
{
	if (CooldownBase <= 0)
		return Super::ApplyCooldown(H, Info, Activation);
	auto Spec = MakeOutgoingGameplayEffectSpec(CooldownGameplayEffectClass, 1);
	if (!Spec.IsValid())
		return;
	Spec.Data->SetDuration(CooldownBase - CooldownStep * (Rank() - 1), true);
	ApplyGameplayEffectSpecToOwner(H, Info, Activation, Spec);
}
