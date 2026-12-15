#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Vision/MobaVision.h"
#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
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
		if (!IMobaCombatUnitInterface::CanAttack(this, Candidate) || !UMobaVisionSubsystem::CanSee(this, Candidate) ||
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
