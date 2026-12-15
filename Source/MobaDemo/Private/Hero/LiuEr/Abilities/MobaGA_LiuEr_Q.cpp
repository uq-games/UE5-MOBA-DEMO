#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_Q.h"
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

bool UMobaGA_LiuEr_Q::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (!Super::PreviewFor(ASC, Out))
		return false;
	Out.Shape = EMobaAbilityPreviewType::Line;
	Out.Width = Out.Radius * 1.15f;
	return true;
}
void UMobaGA_LiuEr_Q::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	Slash(*Hero, false);
}
