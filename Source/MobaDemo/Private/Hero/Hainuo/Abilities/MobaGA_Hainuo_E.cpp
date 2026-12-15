#include "Hero/Hainuo/Abilities/MobaGA_Hainuo_E.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoBolt.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Structure/MobaTurretActor.h"
#include "EngineUtils.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
using namespace MobaTags;

bool UMobaGA_Hainuo_E::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                          const FGameplayAbilityActorInfo* Info,
                                          const FGameplayTagContainer* SourceTags,
                                          const FGameplayTagContainer* TargetTags,
                                          FGameplayTagContainer* OptionalRelevantTags) const
{
	auto* Hero = Info ? Cast<AMobaHainuo>(Info->AvatarActor.Get()) : nullptr;
	return Hero && Hero->CanRecall() &&
	       Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
bool UMobaGA_Hainuo_E::BeginSequence(AActor* Source)
{
	Protection = Status(Source, Recall);
	UMobaRecoveryEffect::Restore(GetAbilitySystemComponentFromActorInfo(), UMobaRecoveryEffect::StaticClass(),
	                             120 + 40 * (Rank() - 1), 0);
	Source->GetWorldTimerManager().SetTimer(Pulse, this, &UMobaGA_Hainuo_E::ResolveDomain, 1.5f, false);
	return true;
}
void UMobaGA_Hainuo_E::ResolveDomain()
{
	auto* Hero = Cast<AMobaHainuo>(GetAvatarActorFromActorInfo());
	if (!IsActive())
		return;
	if (IsValid(Hero) && !Hero->IsDead() && Hero->HasAuthority())
	{
		const FVector Origin = Hero->GetActorLocation();
		Impact(GameplayCue_Hainuo_Shock, Origin, Preview.Radius);
		for (auto* Target : FindActorsInAimSphere(0, Preview.Radius))
		{
			if (!CanHit(Hero, Target))
				continue;
			if (ApplyTaggedDamage(Target, CalculateSkillDamage() + 60 * (Rank() - 1), false, false, true))
				AMobaHainuoBolt::MarkFate(Hero, Target, MarkEffect);
		}
		Stage(0);
		Hero->Rewind();
		for (TActorIterator<AMobaTurretActor> It(GetWorld()); It; ++It)
			if (It->GetMobaTeamTag_Implementation() == Hero->GetTeamTag() &&
			    FVector::Dist2D(It->GetActorLocation(), Origin) <= Preview.Radius)
				It->RewindTower();
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
void UMobaGA_Hainuo_E::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                  FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (GetWorld())
		GetWorld()->GetTimerManager().ClearTimer(Pulse);
	if (Protection.IsValid() && Info && Info->AbilitySystemComponent.IsValid())
		Info->AbilitySystemComponent->RemoveActiveGameplayEffect(Protection);
	Protection.Invalidate();
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
