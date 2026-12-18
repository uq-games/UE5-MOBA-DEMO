#include "MobaAnimTools.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "MobaMetricTools.h"
#include "Engine/World.h"

void UMobaAnimTools::ConfigureProbe(AActor* Unit, FName Field, float Value)
{
	if (!IsValid(Unit) || !Unit->HasAuthority() || Unit->GetWorld()->WorldType != EWorldType::PIE)
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Unit));
	if (!ASC)
		return;
#if !UE_BUILD_SHIPPING
	if (Field == "Crit")
	{
		using Mode = UMobaAbilitySystemComponent::ECritOverride;
		ASC->CritOverride = Value > 0 ? Mode::ForceCrit : (Value < 0 ? Mode::ForceNoCrit : Mode::None);
	}
	if (Field == "ChargeScale")
		if (auto* Stock = Unit->FindComponentByClass<UMobaAbilityCharges>())
			Stock->TestTimeScale = Value;
#endif
	if (Field == "Energy")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetEnergyAttribute(), Value);
	if (Field == "LifeSteal")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetLifeStealAttribute(), Value);
	if (Field == "MaxHealth")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetMaxHealthAttribute(), Value);
	if (Field == "Health")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetHealthAttribute(), Value);
	if (Field == "Mana")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetManaAttribute(), Value);
	if (Field == "Armor")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetArmorAttribute(), Value);
	ASC->ForceReplication();
}
FVector UMobaAnimTools::SkillProbe(AActor* Unit, FName Input)
{
	auto* ASC = Cast<UMobaAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Unit));
	FGameplayTag Key = FGameplayTag::RequestGameplayTag(Input, false);
	auto* Skill = ASC ? ASC->GetAbilityByInputTag(Key) : nullptr;
	if (!Skill)
		return FVector::ZeroVector;
	float Left, Duration;
	ASC->GetAbilityCooldown(Key, Left, Duration);
	return FVector(Skill->GetCastRangeFor(*ASC), Left, Duration);
}
TArray<float> UMobaAnimTools::DamageProbe(AActor* Unit, bool Reset)
{
	UWorld* World = IsValid(Unit) && Unit->HasAuthority() ? Unit->GetWorld() : nullptr;
	auto* Meter = World ? World->GetSubsystem<UMobaMetricTools>() : nullptr;
	return Meter ? Meter->ReadDamage(*Unit, Reset) : TArray<float>();
}
