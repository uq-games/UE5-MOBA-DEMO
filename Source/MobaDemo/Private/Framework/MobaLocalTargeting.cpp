#include "Framework/MobaLocalTargeting.h"

#include "AbilitySystem/MobaAttributeSet.h"
#include "Character/MobaCharacterBase.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Vision/MobaVision.h"

bool MobaLocalTargeting::CanSelect(const APawn& Hero, const AActor* Unit)
{
	return Unit != &Hero && IMobaCombatUnitInterface::CanAcquire(&Hero, Unit) && !Unit->IsHidden();
}

AActor* MobaLocalTargeting::Assist(const APawn& Hero, FVector Point, AActor* Direct, float Range)
{
	auto Eligible = [&](AActor* Unit)
	{
		if (!CanSelect(Hero, Unit) || FVector::Dist2D(Hero.GetActorLocation(), Unit->GetActorLocation()) > Range)
			return false;
		if (CastChecked<IMobaCombatUnitInterface>(Unit)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
		{
			const auto* Bar = UMobaStatusTimeline::FindHealthBar(*Unit);
			return Bar && Bar->IsVisible();
		}
		return true;
	};
	if (Eligible(Direct))
		return Direct;
	AActor* Best = nullptr;
	double BestScore = MAX_dbl;
	const auto* Vision = Hero.GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	if (!Vision)
		return nullptr;
	for (const auto& Weak : Vision->Units)
	{
		auto* Unit = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!Eligible(Unit))
			continue;
		const double Distance = FVector::Dist2D(Point, Unit->GetActorLocation());
		const auto Type = CastChecked<IMobaCombatUnitInterface>(Unit)->GetUnitTypeTag();
		const double Score = Distance + (Type.MatchesTag(MobaTags::Unit_Hero) ? 0. : 150.);
		if (Distance <= 140 && Score < BestScore)
		{
			Best = Unit;
			BestScore = Score;
		}
	}
	return Best;
}

AActor* MobaLocalTargeting::Prioritize(const APawn& Hero, const UMobaVisionSubsystem& Sight, float Range)
{
	using namespace MobaTags;
	AActor* Best = nullptr;
	int32 Priority = MAX_int32;
	float BestDistance = MAX_flt;
	for (const auto& Weak : Sight.Units)
	{
		auto* Enemy = Weak.IsValid() ? Weak->GetOwner() : nullptr;
		if (!CanSelect(Hero, Enemy))
			continue;
		const float Distance = IMobaCombatUnitInterface::EdgeDistance(Hero, *Enemy);
		if (Distance > Range)
			continue;
		const auto Type = CastChecked<IMobaCombatUnitInterface>(Enemy)->GetUnitTypeTag();
		int32 Rank = 4;
		if (Type.MatchesTag(Unit_Hero))
			Rank = 0;
		else if (Type.MatchesTag(Unit_Minion) || Type.MatchesTag(Unit_Summon))
		{
			const auto* Unit = Cast<AMobaCharacterBase>(Enemy);
			const auto* Stats = Unit ? Unit->GetAttributeSet() : nullptr;
			Rank = Stats && Stats->GetHealth() <= Stats->GetMaxHealth() * .3f ? 1 : 2;
		}
		else if (Type.MatchesTag(Unit_Neutral))
			Rank = 3;
		else if (!Type.MatchesTag(Unit_Structure))
			continue;
		if (Rank < Priority || (Rank == Priority && Distance < BestDistance))
		{
			Best = Enemy;
			BestDistance = Distance;
			Priority = Rank;
		}
	}
	return Best;
}
