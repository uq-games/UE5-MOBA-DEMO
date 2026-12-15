#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_E.h"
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

bool UMobaGA_LiuEr_E::BeginSequence(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	Step = 0;
	Heading = GetAttackDirection();
	Phase = EPhase::Strikes;
	PhaseEffect = Status(Hero, SequenceEffect);
	Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr_E::Advance, .15f, true, .01f);
	return true;
}
bool UMobaGA_LiuEr_E::TryHandleCursorRedirect(const FVector& Point)
{
	if ((Phase == EPhase::Channel || Phase == EPhase::Strikes) && HasAuthority(&CurrentActivationInfo) &&
	    !Point.ContainsNaN())
	{
		FVector Dir = (Point - GetAvatarActorFromActorInfo()->GetActorLocation()).GetSafeNormal2D();
		if (!Dir.IsNearlyZero())
			Heading = Dir;
	}
	return true;
}
void UMobaGA_LiuEr_E::Advance()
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
	switch (Phase)
	{
	case EPhase::Strikes: {
		auto Targets = FindActorsInAimSphere(0, Preview.Radius * Hero->GetEnergyRangeScale());
		Targets.RemoveAll(
		    [this, Hero](AActor* T) { return !CanHit(Hero, T) || !UMobaVisionSubsystem::CanSee(Hero, T); });
		if (!Targets.IsEmpty())
		{
			auto* Target = Targets[FMath::RandHelper(Targets.Num())];
			FGameplayCueParameters Hit(ASC->MakeEffectContext());
			Hit.Location = Target->GetActorLocation();
			Hit.RawMagnitude = 85;
			Hit.NormalizedMagnitude = Step * .25f;
			ASC->ExecuteGameplayCue(GameplayCue_LiuEr_Slam, Hit);
			ApplyDamageToTarget(Target, 25 + 10 * (Rank() - 1) + .35f * Hero->GetAttributeSet()->GetAttackDamage());
		}
		if (Step == 4 && IsActive())
		{
			ASC->RemoveActiveGameplayEffect(PhaseEffect);
			Phase = EPhase::Channel;
			Stage(0);
			PhaseEffect = Status(Hero, ChannelEffect);
			Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr_E::Advance, .45f, false);
		}
		return;
	}
	case EPhase::Channel: {
		Stage(1);
		const auto Start = Hero->GetActorLocation();
		Phase = EPhase::Travelling;
		Travel(*Hero, SafeDash(*Hero, GetCastRangeFor(*ASC), Heading), .18f, 0,
		       [this, Hero, Start]() { FinishRush(*Hero, Start); });
	}
		return;
	default:
		return;
	}
}
void UMobaGA_LiuEr_E::FinishRush(AMobaLiuErCharacter& Hero, FVector Start)
{
	const float Energy = Hero.GetAttributeSet()->GetEnergy();
	int32 Tier = Energy >= 60 ? 2 : (Energy >= 30 ? 1 : 0);
	const float Reach = GetCastRangeFor(*Hero.GetAbilitySystemComponent());
	auto Candidates = FindActorsInAimSphere(0, Reach + 200);
	Hero.ConsumeEnergy(30 * Tier);
	const FVector Path = Hero.GetActorLocation() + Heading * 100 - Start;
	auto* ASC = Hero.GetAbilitySystemComponent();
	FGameplayCueParameters Trail(ASC->MakeEffectContext());
	Trail.Location = Start + Path * .5;
	Trail.Normal = Path.GetSafeNormal2D();
	Trail.NormalizedMagnitude = Tier == 2 ? 1.f : 0.f;
	Trail.RawMagnitude = FMath::Max(1.f, float(Path.Size2D() * .5));
	ASC->ExecuteGameplayCue(GameplayCue_LiuEr_Rush, Trail);
	for (auto* Target : Candidates)
	{
		if (!CanHit(&Hero, Target))
			continue;
		FVector Closest =
		    FMath::ClosestPointOnSegment(Target->GetActorLocation(), Start, Hero.GetActorLocation() + Heading * 100);
		if (FVector::Dist2D(Closest, Target->GetActorLocation()) > 150)
			continue;
		if (ApplyBasicAttackDamage(Target, (CalculateSkillDamage() + 60 * (Rank() - 1)) * (1 + .25f * Tier)) &&
		    Tier > 0 && CanApplyCrowdControl(Target))
			if (auto* Unit = Cast<ACharacter>(Target))
			{
				if (Tier == 2)
				{
					Status(Target, AirborneEffect);
					Unit->LaunchCharacter(Heading * 385 + FVector(0, 0, 320), true, true);
				}
				else
					Unit->LaunchCharacter(Heading * 420.f + FVector(0.f, 0.f, 80.f), true, true);
			}
	}
}
