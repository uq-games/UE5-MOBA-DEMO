#include "Hero/Milady/Abilities/MobaGA_Milady_E.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaSignalDevice.h"
#include "AbilitySystemComponent.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

bool UMobaGA_Milady_E::ValidateCursor(AActor* Source)
{
	auto* Enemy = RequestedTarget.Get();
	return CanSelect(Source, Enemy) &&
	       FVector::Dist2D(Source->GetActorLocation(), Enemy->GetActorLocation()) <= GetCastRange();
}
void UMobaGA_Milady_E::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaMilady>(Source);
	if (ValidateCursor(Source))
	{
		auto* Enemy = RequestedTarget.Get();
		AMobaProjectileBase::Launch(*Hero, Signal, Hero->GetActorLocation(), GetAttackDirection(), Enemy,
		                            DamageEffectClass, Rank());
	}
}
