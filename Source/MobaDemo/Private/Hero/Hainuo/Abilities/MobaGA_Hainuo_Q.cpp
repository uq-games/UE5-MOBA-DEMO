#include "Hero/Hainuo/Abilities/MobaGA_Hainuo_Q.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoBolt.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;

bool UMobaGA_Hainuo_Q::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (ASC.HasMatchingGameplayTag(State_Form_Melee))
	{
		Out = {};
		Out.Shape = EMobaAbilityPreviewType::Circle;
		Out.Radius = 300;
		return true;
	}
	return Super::PreviewFor(ASC, Out);
}
void UMobaGA_Hainuo_Q::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaHainuo>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	bool Melee = ASC->HasMatchingGameplayTag(State_Form_Melee);
	auto* Stats = Hero->GetAttributeSet();
	const float AP = Stats->GetAbilityPower();
	if (Melee)
	{
		Impact(GameplayCue_Hainuo_Sweep, Hero->GetActorLocation(), 300.f);
		int32 Marked = 0;
		for (auto* Enemy : FindActorsInAimSphere(0, 300))
		{
			if (!CanHit(Hero, Enemy))
				continue;
			auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
			if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo))
				++Marked;
			if (!ApplyTaggedDamage(Enemy, CalculateSkillDamage() + 20 * (Rank() - 1), false, false, true))
				continue;
			AMobaHainuoBolt::MarkFate(Hero, Enemy, MarkEffect);
			if (CanApplyCrowdControl(Enemy))
			{
				Consume(*To, State_Debuff_HainuoSlow);
				Status(Enemy, Slow);
			}
		}
		if (Marked)
		{
			const float Mult =
			    1 + FMath::Clamp(1 - Stats->GetHealth() / FMath::Max(1.f, Stats->GetMaxHealth()), 0.f, 1.f);
			UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(),
			                             (45 + .2f * AP) * Mult * FMath::Min(3, Marked), 0);
			ASC->ModifyCooldownByTag(Cooldown_Skill_Q, -.2f * FMath::Min(5, Marked));
		}
		return;
	}
	const auto Origin = Hero->GetNavAgentLocation() + FVector(0, 0, 98);
	auto Context = MakeShared<AMobaHainuoBolt::FVolley>();
	const float Raw = CalculateSkillDamage() + 20 * (Rank() - 1);
	auto Fire = [&](TSubclassOf<AMobaProjectileBase> Class, AActor* Target, FVector From) {
		if (auto* Bolt = Cast<AMobaHainuoBolt>(
		        AMobaProjectileBase::Launch(*Hero, Class, From, GetAttackDirection().GetSafeNormal2D(), Target, DamageEffectClass, Raw)))
			Bolt->SetVolley(Context);
	};
	Fire(Shot, nullptr, Origin);
	for (auto* Target : FindActorsInAimSphere(0, GetCastRange()))
	{
		if (!CanHit(Hero, Target) || !UMobaVisionSubsystem::CanSee(Hero, Target) ||
		    FVector::DotProduct(Target->GetActorLocation() - Origin, GetAttackDirection()) <= 0)
			continue;
		auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo))
			Fire(ExtraShot, Target, Origin);
	}
}
void UMobaGA_Hainuo_Q::DecoratePreview(const AMobaHeroCharacter& Owner, FMobaIndicatorState& State) const
{
	const auto* Hero = &Owner;
	const auto& PreviewInfo = State.Preview;
	for (const auto& Weak : Hero->GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units)
	{
		auto* Other = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!IMobaCombatUnitInterface::CanAttack(Hero, Other) || Other->IsHidden() ||
		    !UMobaVisionSubsystem::CanSee(Hero, Other))
			continue;
		const FVector Delta = Other->GetActorLocation() - State.HeroLocation;
		if (Delta.Size2D() > PreviewInfo.CastRange || FVector::DotProduct(Delta, State.AimDirection) <= 0)
			continue;
		const auto* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Other);
		if (TargetASC && TargetASC->HasMatchingGameplayTag(MobaTags::State_Mark_Hainuo))
		{
			if (State.SecondaryTargetLocations.Num() < 6)
				State.SecondaryTargetLocations.Add(Other->GetActorLocation());
			if (auto* Track = Other->FindComponentByClass<UMobaStatusTimeline>())
				Track->HighlightEcho();
		}
	}
}
