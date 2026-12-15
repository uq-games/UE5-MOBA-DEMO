#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_W.h"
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

bool UMobaGA_LiuEr_W::BeginSequence(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	Step = 0;
	Phase = EPhase::Charging;
	PhaseEffect = Status(Hero, SequenceEffect);
	Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr_W::Advance, .05f, true);
	return true;
}
bool UMobaGA_LiuEr_W::IsCharging(const UAbilitySystemComponent& ASC) const
{
	return ASC.HasMatchingGameplayTag(State_Ability_LiuErWCharging);
}
bool UMobaGA_LiuEr_W::TryHandleActiveInputRelease(const FGameplayTag& Input, const FVector& Point)
{
	if (Input != StartupInputTag || Phase != EPhase::Charging)
		return false;
	ReleaseW(Point);
	return true;
}
bool UMobaGA_LiuEr_W::TryHandleCursorRedirect(const FVector&)
{
	if (Phase != EPhase::Charging)
		return false;
	K2_CancelAbility();
	return true;
}
void UMobaGA_LiuEr_W::ReleaseW(FVector Point)
{
	if (Phase != EPhase::Charging || !IsActive() || !HasAuthority(&CurrentActivationInfo) || Point.ContainsNaN())
		return;
	auto* Hero = CastChecked<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	const FVector Delta = Point - Hero->GetActorLocation();
	Hero->GetWorldTimerManager().ClearTimer(SequenceTimer);
	Phase = EPhase::Travelling;
	Hero->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(PhaseEffect);
	PhaseEffect.Invalidate();
	Stage(0);
	const FVector Landing =
	    SafeDash(*Hero, FMath::Min<float>(Delta.Size2D(), GetCastRangeFor(*Hero->GetAbilitySystemComponent())),
		         Delta.GetSafeNormal2D());
	Travel(*Hero, Landing, .24f, 190.f, [this, Hero]() {
		Stage(1);
		Slash(*Hero, true);
	});
}
void UMobaGA_LiuEr_W::Advance()
{
	auto* Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	if (!IsActive())
		return;
	if (!IsValid(Hero) || Hero->IsDead())
	{
		Complete(true);
		return;
	}
	auto* ASC = Hero->GetAbilitySystemComponent();
	++Step;
	Hero->AddEnergy(1);
	if (Step >= 30)
		ReleaseW(CursorLocation);
	return;
}
