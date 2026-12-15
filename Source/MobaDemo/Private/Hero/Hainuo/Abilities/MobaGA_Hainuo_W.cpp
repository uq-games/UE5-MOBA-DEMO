#include "Hero/Hainuo/Abilities/MobaGA_Hainuo_W.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoBolt.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Vision/MobaVision.h"
using namespace MobaTags;

UAnimMontage *UMobaGA_Hainuo_W::PrepareAttack(AActor *Source) {
  if (HasAuthority(&CurrentActivationInfo))
    CastChecked<AMobaHainuo>(Source)->Record();
  return Super::PrepareAttack(Source);
}
bool UMobaGA_Hainuo_W::BeginSequence(AActor *Source) {
  auto *Hero = CastChecked<AMobaHainuo>(Source);
  ArmContact(AttackMontage, StrikeTime, [this, Hero]() {
    Hero->GetMesh()->ForceClothNextUpdateTeleportAndReset();
    const auto Start = Hero->GetActorLocation();
    const auto Goal = SafeDash(*Hero, 450);
    Impact(GameplayCue_Hainuo_PortalIn, Start, 120);
    Impact(GameplayCue_Hainuo_PortalIn, (Start + Goal) * .5, 85);
    Travel(*Hero, Goal, .28f, 0, [this, Hero]() {
      Hero->GetMesh()->ForceClothNextUpdateTeleportAndReset();
      ResolveHit(Hero);
    });
  });
  return true;
}
void UMobaGA_Hainuo_W::ResolveHit_Implementation(AActor *Source) {
  auto *Hero = CastChecked<AMobaHainuo>(Source);
  auto *ASC = CastChecked<UMobaAbilitySystemComponent>(
      Hero->GetAbilitySystemComponent());
  bool Melee = ASC->HasMatchingGameplayTag(State_Form_Melee);
  Impact(GameplayCue_Hainuo_PortalOut, Hero->GetActorLocation(), 120);
  bool Close = false;
  for (auto *Enemy : FindActorsInAimSphere(0, 550))
    if (Enemy->IsA<AMobaHeroCharacter>() && CanHit(Hero, Enemy) &&
        UMobaVisionSubsystem::CanSee(Hero, Enemy) &&
        FVector::Dist2D(Hero->GetActorLocation(), Enemy->GetActorLocation()) <=
            550) {
      Close = true;
      break;
    }
  Hero->ChangeForm(Close, true, HalfMelee, FullMelee);
  if (!Close) {
    Consume(*ASC, State_Buff_HainuoHaste);
    Status(Hero, Melee ? Haste : HalfHaste);
  }
}
void UMobaGA_Hainuo_W::DecoratePreview(const AMobaHeroCharacter &Owner,
                                       FMobaIndicatorState &State) const {
  const auto *Hero = &Owner;
  const auto &PreviewInfo = State.Preview;
  const FVector End =
      State.HeroLocation + State.AimDirection * PreviewInfo.CastRange;
  bool bMelee = false;
  for (const auto &Weak :
       Hero->GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units) {
    auto *Other = Weak.IsValid() ? Weak->GetOwner() : nullptr;
    if (!IMobaCombatUnitInterface::CanAttack(Hero, Other) ||
        Other->IsHidden() || !UMobaVisionSubsystem::CanSee(Hero, Other))
      continue;
    if (Other->IsA<AMobaHeroCharacter>() &&
        FVector::Dist2D(End, Other->GetActorLocation()) <= 550) {
      bMelee = true;
      break;
    }
  }
  State.bUseCustomAccentColor = true;
  State.CustomAccentColor =
      bMelee ? FLinearColor(.95f, .76f, .25f) : FLinearColor(.12f, .78f, 1);
}
