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

void UMobaGA_LiuEr_Q::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	FMobaAbilityPreviewInfo Box;
	if (PreviewFor(*Hero->GetAbilitySystemComponent(), Box))
		Slash(*Hero, false, Hero->GetActorLocation(), GetAttackDirection(), Box);
}
