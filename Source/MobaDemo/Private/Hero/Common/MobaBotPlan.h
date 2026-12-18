#pragma once

#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"

class UMobaAttributeSet;

// A one-evaluation snapshot. No retained pawn/controller pointers or behavior-tree state.
// Heroes choose ordered inputs. The controller still owns visibility, steering, timers and execution.
struct FMobaBotPlan
{
	enum class EFollowUp : uint8 { None, Release, PressAgain };
	struct FOption
	{
		FGameplayTag Input;
		EFollowUp FollowUp;
		float Delay;
	};

	const UMobaAbilitySystemComponent& ASC;
	const UMobaAttributeSet& Stats;
	TFunctionRef<bool(FVector)> InDanger;
	FVector Origin, Point;
	float Distance, Edge, Reach;
	bool bVersusHero, bWeakRival, bBuilding, bHasSupport;

	bool bSafeToAttack = true;
	TArray<FOption, TInlineAllocator<4>> Options;

	float Range(FGameplayTag Tag) const
	{
		const auto* GA = ASC.GetAbilityByInputTag(Tag);
		return GA ? GA->GetCastRangeFor(ASC) : 0.f;
	}

	void Prefer(FGameplayTag Input, EFollowUp FollowUp = EFollowUp::None, float Delay = 0.f)
	{
		Options.Add({Input, FollowUp, Delay});
	}
};
