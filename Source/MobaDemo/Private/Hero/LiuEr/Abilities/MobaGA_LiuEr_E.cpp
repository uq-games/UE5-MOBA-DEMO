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

float UMobaGA_LiuEr_E::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	const float Energy = ASC.GetNumericAttribute(UMobaAttributeSet::GetEnergyAttribute());
	return Preview.Radius + (Energy >= 60 ? 160.f : Energy >= 30 ? 80.f : 0.f);
}
bool UMobaGA_LiuEr_E::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	Out = Preview;
	Out.CastRange = Out.Radius = GetCastRangeFor(ASC);
	return true;
}
void UMobaGA_LiuEr_E::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	const float Radius = GetCastRangeFor(*Hero->GetAbilitySystemComponent());
	const int32 Tier = FMath::RoundToInt((Radius - Preview.Radius) / 80);
	GrantFollowUp(Hero);
	Hero->ConsumeEnergy(Tier * 30.f);
	Impact(GameplayCue_LiuEr_Slam, Hero->GetActorLocation(), Radius);
	for (auto* Target : FindActorsInAimSphere(0, Radius))
	{
		if (!CanHit(Hero, Target) || FVector::Dist2D(Target->GetActorLocation(), Hero->GetActorLocation()) > Radius)
			continue;
		if (ApplyBasicAttackDamage(Target, (CalculateSkillDamage() + 60 * (Rank() - 1)) * (1 + .25f * Tier)) &&
		    CanApplyCrowdControl(Target))
			if (auto* Unit = Cast<ACharacter>(Target))
			{
				Status(Target, AirborneEffect);
				Unit->LaunchCharacter(FVector(0, 0, 540), true, true);
			}
	}
}
