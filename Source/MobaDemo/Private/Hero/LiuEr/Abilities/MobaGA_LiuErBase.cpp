#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Economy/MobaRecovery.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

float UMobaGA_LiuErBase::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	const auto* Hero = Cast<AMobaLiuErCharacter>(ASC.GetAvatarActor());
	return GetCastRange() * (Hero ? Hero->GetEnergyRangeScale() : 1.f);
}
bool UMobaGA_LiuErBase::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (!Super::PreviewFor(ASC, Out))
		return false;
	float Scale = GetCastRangeFor(ASC) / FMath::Max(1.f, GetCastRange());
	Out.Radius *= Scale;
	Out.Width *= Scale;
	Out.ForwardOffset *= Scale;
	Out.CastRange *= Scale;
	return true;
}
UAnimMontage* UMobaGA_LiuErBase::PrepareAttack(AActor* Source)
{
	return NextAttack(Source);
}
bool UMobaGA_LiuErBase::FollowUpReady(const UAbilitySystemComponent& ASC, FGameplayTag Next) const
{
	// The end RPC may beat the effect delta. Never predict a light swing for a queued heavy follow-up.
	return Next != Ability_Attack_Basic || !ReleaseAtContact() || ASC.HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
}

void UMobaGA_LiuErBase::GrantFollowUp(AActor* Source)
{
	if (HasAuthority(&CurrentActivationInfo))
	{
		auto* ASC = GetAbilitySystemComponentFromActorInfo();
		Consume(*ASC, State_Buff_LiuErEnhancedAttack);
		Status(Source, EnhancedEffect);
	}
}
TArray<AActor*> UMobaGA_LiuErBase::ScanRectangle(const FVector& Origin, FVector Direction, float Length,
                                                 float HalfWidth, float ForwardOffset) const
{
	TArray<AActor*> Result;
	AActor* Source = GetAvatarActorFromActorInfo();
	const FVector Forward = Direction.GetSafeNormal2D();
	if (!IsActive() || !IsValid(Source) || !Source->HasAuthority() || Forward.IsNearlyZero())
		return Result;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	// Broad phase uses the same registered combat units as vision. Z never changes the horizontal hit footprint.
	for (const auto& Weak : GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units)
	{
		auto* Target = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!CanHit(Source, Target))
			continue;
		const FVector Delta = Target->GetActorLocation() - Origin;
		const double X = Delta.Dot(Forward);
		const float Radius = CastChecked<IMobaCombatUnitInterface>(Target)->GetCombatRadius();
		if (X >= ForwardOffset && X <= ForwardOffset + Length && FMath::Abs(Delta.Dot(Right)) <= HalfWidth + Radius)
			Result.AddUnique(Target);
	}
	return Result;
}

void UMobaGA_LiuErBase::Slash(AMobaLiuErCharacter& Hero, bool bVault, FVector Origin, FVector Direction,
                              const FMobaAbilityPreviewInfo& Box)
{
	GrantFollowUp(&Hero);
	Impact(bVault ? GameplayCue_LiuEr_Slam : GameplayCue_LiuEr_Cleave, Origin + Direction * (Box.ForwardOffset + Box.CastRange * .5),
	       Box.CastRange * .5f, Direction);
	const float AD = Hero.GetAttributeSet()->GetAttackDamage();
	const float Damage = bVault ? 170 + 34 * (Rank() - 1) + 1.5f * AD : CalculateSkillDamage() + 25 * (Rank() - 1);
	float Heal = 0;
	bool Hit = false;
	for (auto* Target : ScanRectangle(Origin, Direction, Box.CastRange, Box.Width * .5f, Box.ForwardOffset))
	{
		if (!CanHit(&Hero, Target))
			continue;
		auto Type = CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag();
		if (!ApplyBasicAttackDamage(Target, Damage))
			continue;
		Hit = true;
		if (Type.MatchesTag(Unit_Structure))
			continue;
		if (!bVault)
			Heal += (60 + 10 * (Rank() - 1) + .35f * AD) * (Type.MatchesTag(Unit_Hero) ? 1.f : .5f);
		if (CanHit(&Hero, Target) && CanApplyCrowdControl(Target))
		{
			Status(Target, StunEffect);
			Status(Target, SunkEffect);
		}
	}
	if (Hit || bVault)
		Hero.AddEnergy(15);
	if (Heal > 0)
		UMobaRecoveryEffect::Restore(Hero.GetAbilitySystemComponent(), UMobaRecoveryEffect::StaticClass(), Heal, 0);
}
