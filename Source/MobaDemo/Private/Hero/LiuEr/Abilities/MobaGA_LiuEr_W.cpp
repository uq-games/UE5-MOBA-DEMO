#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_W.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Combat/MobaCombatAimInterface.h"
#include "Vision/MobaVision.h"

using namespace MobaTags;

bool UMobaGA_LiuEr_W::BeginSequence(AActor *Source) {
  auto *Hero = CastChecked<AMobaLiuErCharacter>(Source);

  Step = 0;
  Phase = EPhase::Charging;
  PhaseEffect = Status(Hero, SequenceEffect);
  Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this,
                                        &UMobaGA_LiuEr_W::Advance, .05f, true);
  return true;
}
bool UMobaGA_LiuEr_W::IsCharging(const UAbilitySystemComponent &ASC) const {
  return ASC.HasMatchingGameplayTag(State_Ability_LiuErWCharging);
}
bool UMobaGA_LiuEr_W::TryHandleActiveInputRelease(const FGameplayTag &Input,
                                                  const FVector &Point) {
  if (Input != StartupInputTag || Phase != EPhase::Charging)
    return false;
  ReleaseW(Point);
  return true;
}
bool UMobaGA_LiuEr_W::TryHandleCursorRedirect(const FVector &) {
  if (Phase != EPhase::Charging)
    return false;
  K2_CancelAbility();
  return true;
}
void UMobaGA_LiuEr_W::ReleaseW(FVector Point) {
  if (Phase != EPhase::Charging || !IsActive() ||
      !HasAuthority(&CurrentActivationInfo) || Point.ContainsNaN())
    return;
  auto *Hero = CastChecked<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
  const FVector Delta = Point - Hero->GetActorLocation();
  Hero->GetWorldTimerManager().ClearTimer(SequenceTimer);
  Phase = EPhase::Travelling;
  Hero->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(PhaseEffect);
  PhaseEffect.Invalidate();
  Stage(0);
  // Freeze the footprint at release, before movement or any other energy gain.
  FMobaAbilityPreviewInfo Box;
  if (!PreviewFor(*Hero->GetAbilitySystemComponent(), Box)) {
    K2_CancelAbility();
    return;
  }
  const FVector Origin = Hero->GetActorLocation();
  const FVector Heading = Delta.SizeSquared2D() < UE_SMALL_NUMBER ? GetAttackDirection() : Delta.GetSafeNormal2D();
  const FVector Landing = LandingPoint(*Hero, Box, Delta, Heading);
  Hero->SetActorRotation(Heading.Rotation());
  Travel(
      *Hero, Landing, .38f, 130.f,
      [this, Hero, Origin, Heading, Box]() { Slash(*Hero, true, Origin, Heading, Box); },
      Stages.IsValidIndex(0) ? Stages[0].Get() : nullptr, .38f);
}
void UMobaGA_LiuEr_W::Advance() {
  auto *Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
  if (!IsActive())
    return;
  if (!IsValid(Hero) || Hero->IsDead()) {
    K2_CancelAbility();
    return;
  }

  ++Step;
  Hero->AddEnergy(1);
  if (Step >= 30)
    ReleaseW(CursorLocation);
  return;
}

void UMobaGA_LiuEr_W::EndAbility(FGameplayAbilitySpecHandle H,
                                 const FGameplayAbilityActorInfo *Info,
                                 FGameplayAbilityActivationInfo Activation,
                                 bool Replicate, bool Cancelled) {
  if (auto *World = GetWorld())
    World->GetTimerManager().ClearTimer(SequenceTimer);
  auto Old = Phase;
  Phase = EPhase::Idle;
  if (auto *ASC =
          Cast<UMobaAbilitySystemComponent>(Info->AbilitySystemComponent.Get());
      ASC && HasAuthority(&Activation)) {
    if (PhaseEffect.IsValid())
      ASC->RemoveActiveGameplayEffect(PhaseEffect);
    PhaseEffect.Invalidate();
    if (Cancelled && Old == EPhase::Charging)
      ASC->RefundCooldownFraction(Cooldown_Skill_W, .2f);
  }
  Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}

FVector UMobaGA_LiuEr_W::LandingPoint(const AMobaHeroCharacter& Hero, const FMobaAbilityPreviewInfo& Box,
                                     FVector Delta, FVector Heading)
{
	const float Distance = FMath::Clamp<float>(Delta.Size2D(), Box.ForwardOffset + 15.f,
	                                          Box.ForwardOffset + Box.CastRange);
	return SweepDash(Hero, Distance, Heading);
}

void UMobaGA_LiuEr_W::DecoratePreview(const AMobaHeroCharacter& Hero, FMobaIndicatorState& State) const
{
	const auto* Aim = Cast<IMobaCombatAimInterface>(Hero.GetController());
	FVector Point;
	AActor* Target = nullptr;
	if (!Aim || !Aim->CursorPoint(Hero, Point, Target))
		return;
	const FVector Delta = Point - Hero.GetActorLocation();
	if (!Delta.IsNearlyZero())
		State.AimDirection = Delta.GetSafeNormal2D();
	const auto& Box = State.Preview;
	State.AimCenter = State.HeroLocation + State.AimDirection * (Box.ForwardOffset + Box.CastRange * .5);
	State.Landing = LandingPoint(Hero, Box, Delta, State.AimDirection);
	State.bShowLanding = true;
}
