#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_Attack.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "MobaGameplayTags.h"
#include "Vision/MobaVision.h"

using namespace MobaTags;

float UMobaGA_LiuEr_Attack::GetCastRangeFor(
    const UAbilitySystemComponent &ASC) const {
  return ASC.HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack)
             ? AMobaLiuErCharacter::LeapReach
             : Super::GetCastRangeFor(ASC);
}
UAnimMontage *UMobaGA_LiuEr_Attack::PrepareAttack(AActor *Source) {
  auto *ASC = GetAbilitySystemComponentFromActorInfo();
  bEnhanced = ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
  if (bEnhanced && Source->HasAuthority())
    Consume(*ASC, State_Buff_LiuErEnhancedAttack);
  return bEnhanced && HeavyMontage ? HeavyMontage.Get() : NextAttack(Source);
}
bool UMobaGA_LiuEr_Attack::BeginSequence(AActor *Source) {
  if (!bEnhanced)
    return false;
  auto *Hero = CastChecked<AMobaLiuErCharacter>(Source);
  TWeakObjectPtr<AActor> Lock = Hero->LeapTarget();
  const FVector Start = Hero->GetActorLocation();
  FVector Goal = Start;
  if (auto *Target = Lock.Get()) {
    const FVector Dir = (Target->GetActorLocation() - Start).GetSafeNormal2D();
    Hero->SetActorRotation(Dir.Rotation());
    Goal = SafeDash(
        *Hero,
        FMath::Max(0.f, IMobaCombatUnitInterface::EdgeDistance(*Hero, *Target) -
                            38.f),
        Dir);
  }
  Travel(
      *Hero, Goal, LeapTime, Lock.IsValid() ? 145.f : 0.f,
      [this, Hero, Lock]() {
        const FVector Point =
            Hero->GetActorLocation() + Hero->GetActorForwardVector() * 96.f;
        Impact(GameplayCue_LiuEr_Finisher, Point, 210);
        auto *Victim = Lock.Get();
        if (CanHit(Hero, Victim) &&
            UMobaVisionSubsystem::CanSee(Hero, Victim) &&
            IMobaCombatUnitInterface::EdgeDistance(*Hero, *Victim) <= 185 &&
            ApplyBasicAttackDamage(Victim, 2.25f * CalculateSkillDamage(),
                                   true))
          Hero->AddEnergy(2);
      },
      HeavyMontage, LeapTime);
  return true;
}
void UMobaGA_LiuEr_Attack::ResolveHit_Implementation(AActor *Source) {
  auto *Hero = CastChecked<AMobaLiuErCharacter>(Source);
  if (!bEnhanced)
    if (auto *Target = PickTarget(
            Source, GetCastRangeFor(*Hero->GetAbilitySystemComponent())))
      if (ApplyBasicAttackDamage(Target, CalculateSkillDamage())) {
        Impact(GameplayCue_LiuEr_Strike, Target->GetActorLocation(), 80);
        Hero->AddEnergy(2);
      }
}
