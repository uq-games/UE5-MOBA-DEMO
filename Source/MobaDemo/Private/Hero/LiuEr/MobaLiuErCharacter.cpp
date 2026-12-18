#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/Common/MobaBotPlan.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Vision/MobaVision.h"
#include "Presentation/MobaStatusTimeline.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;
float AMobaLiuErCharacter::GetEnergyRangeScale() const
{
	const auto* Stats = GetAttributeSet();
	return Stats ? 1.f + .25f * FMath::Clamp(Stats->GetEnergy() / 60.f, 0.f, 1.f) : 1.f;
}
void AMobaLiuErCharacter::AddEnergy(float Delta)
{
	if (auto* Stats = GetAttributeSet(); HasAuthority() && Stats && FMath::IsFinite(Delta))
		Stats->SetEnergy(FMath::Clamp(Stats->GetEnergy() + Delta, 0.f, Stats->GetMaxEnergy()));
}
void AMobaLiuErCharacter::ConsumeEnergy(float Amount)
{
	AddEnergy(-FMath::Max(0.f, Amount));
}

AActor* AMobaLiuErCharacter::LeapTarget() const
{
	AActor* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (const auto& Weak : GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Units)
	{
		auto* Candidate = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!IMobaCombatUnitInterface::CanAcquire(this, Candidate) ||
		    (!HasAuthority() && !UMobaStatusTimeline::Visible(Candidate)))
			continue;
		const double Dist = FVector::Dist2D(GetActorLocation(), Candidate->GetActorLocation());
		const double Score = Dist + (Candidate->IsA<AMobaHeroCharacter>() ? 0 : LeapReach);
		if (Dist <= LeapReach && Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	return Best;
}

void AMobaLiuErCharacter::RankBotActions(FMobaBotPlan& Plan) const
{
	const bool bLunge = Plan.ASC.HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
	Plan.bSafeToAttack = !bLunge || !Plan.InDanger(Plan.Point);
	if (!Plan.bBuilding && Plan.Distance < Plan.Range(Ability_Skill_Q))
		Plan.Prefer(Ability_Skill_Q);
	if (bLunge && Plan.Edge <= Plan.Reach && Plan.bSafeToAttack)
		Plan.Prefer(Ability_Attack_Basic);
	if (Plan.bVersusHero && Plan.Stats.GetEnergy() >= 30 && Plan.Distance < 400)
		Plan.Prefer(Ability_Skill_E);
	if (!Plan.bBuilding && (Plan.bWeakRival || Plan.Distance > 340) &&
	    Plan.Distance < Plan.Range(Ability_Skill_W) + 150 && !Plan.InDanger(Plan.Point))
		Plan.Prefer(Ability_Skill_W, FMobaBotPlan::EFollowUp::Release, .4f);
}
