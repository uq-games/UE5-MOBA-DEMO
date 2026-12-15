#include "Hero/Milady/Abilities/MobaGA_Milady_Q.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaSignalDevice.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

void UMobaGA_Milady_Q::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaMilady>(Source);
	Hero->Fly(GetAttackDirection(), CalculateSkillDamage() + 10 * (Rank() - 1));
}
bool UMobaGA_Milady_Q::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (!Super::PreviewFor(ASC, Out))
		return false;
	Out.SecondaryAngleDeg = 18;
	return true;
}
bool UMobaGA_Milady_Q::ShouldBypassPreviewOnPress(const UAbilitySystemComponent& ASC) const
{
	const auto* Skills = Cast<UMobaAbilitySystemComponent>(&ASC);
	return ASC.HasMatchingGameplayTag(State_Ability_MiladyQActive) || (Skills && Skills->ActiveInput(StartupInputTag));
}
bool UMobaGA_Milady_Q::TryHandlePressedRecast(UAbilitySystemComponent& ASC, const FGameplayTag& Input,
                                              const FVector&) const
{
	auto* Hero = Cast<AMobaMilady>(ASC.GetAvatarActor());
	if (!Hero || Input != StartupInputTag || !ShouldBypassPreviewOnPress(ASC))
		return false;
	Hero->Server_SplitDrone();
	return true;
}
