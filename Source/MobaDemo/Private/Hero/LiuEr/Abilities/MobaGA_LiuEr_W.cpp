#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_W.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Combat/MobaCombatAimInterface.h"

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
FVector UMobaGA_LiuEr_W::BotReleasePoint(const FVector& Origin, const FVector& Target) const
{
	// Strike starts at the landing point. Aim short to keep the victim inside the rectangle.
	const FVector Delta = Target - Origin;
	return Target - Delta.GetSafeNormal2D() * FMath::Min(110., Delta.Size2D() * .4);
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
  const FVector Heading = Delta.SizeSquared2D() < UE_SMALL_NUMBER ? GetAttackDirection() : Delta.GetSafeNormal2D();
  const FVector Landing = LandingPoint(*Hero, Box, Delta, Heading);
  // ForwardOffset constrains the jump only. The near edge of the strike
  // starts at the feet after the sweep, including a shortened jump at a wall.
  Box.ForwardOffset = 0.f;
  Hero->SetActorRotation(Heading.Rotation());
  Travel(
      *Hero, Landing, .38f, VaultHeight,
      [this, Hero, Heading, Box]() { Slash(*Hero, true, Hero->GetActorLocation(), Heading, Box); },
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
	return SweepDash(Hero, Distance, Heading, VaultHeight);
}

void UMobaGA_LiuEr_W::DecoratePreview(const AMobaHeroCharacter& Hero, FMobaIndicatorState& State) const
{
	const auto* Aim = Cast<IMobaCombatAimInterface>(Hero.GetController());
	FVector Point;
	AActor* Target = nullptr;
	if (!Aim || !Aim->CursorPoint(Hero, Point, Target))
		return;
	const FVector Delta = Point - Hero.GetActorLocation();
	if (Delta.SizeSquared2D() >= UE_SMALL_NUMBER)
		State.AimDirection = Delta.GetSafeNormal2D();
	const auto& Box = State.Preview;
	State.Landing = LandingPoint(Hero, Box, Delta, State.AimDirection);
	State.AimCenter = State.Landing + State.AimDirection * (Box.CastRange * .5);
	State.bShowLanding = true;
}
