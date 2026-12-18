#include "AbilitySystem/MobaAbilityCharges.h"
#include "Framework/MobaGameState.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
UMobaAbilityCharges::UMobaAbilityCharges()
{
	SetIsReplicatedByDefault(true);
	Input = MobaTags::Ability_Skill_W;
}
void UMobaAbilityCharges::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
		State.Current = Capacity;
}
void UMobaAbilityCharges::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UMobaAbilityCharges, State, COND_OwnerOnly);
	// The interval depends on rank when recharge starts. A subsequent level up must not move the dial.
	DOREPLIFETIME_CONDITION(UMobaAbilityCharges, Period, COND_OwnerOnly);
}
bool UMobaAbilityCharges::Spend()
{
	if (!GetOwner()->HasAuthority() || State.Current < 1)
		return false;
	--State.Current;
	Schedule();
	return true;
}
void UMobaAbilityCharges::Schedule()
{
	if (State.Current < Capacity && !Timer.IsValid())
	{
		auto *ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
		Period =
		    16 -
		    .8f * (UMobaGameplayAbility::GetSkillRankForHeroLevel(UMobaGameplayAbility::HeroLevel(ASC), false) - 1);
		float Delay = Period;
#if !UE_BUILD_SHIPPING
		Delay *= FMath::Clamp(TestTimeScale, .01f, 1.f);
#endif
		State.NextCharge = GetWorld()->GetTimeSeconds() + Delay;
		GetWorld()->GetTimerManager().SetTimer(Timer, this, &UMobaAbilityCharges::Recover, Delay, false);
	}
	GetOwner()->ForceNetUpdate();
}
void UMobaAbilityCharges::Recover()
{
	Stop();
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	if (!GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	State.Current = FMath::Min(Capacity, State.Current + 1);
	Schedule();
}
void UMobaAbilityCharges::Stop()
{
	GetWorld()->GetTimerManager().ClearTimer(Timer);
	State.NextCharge = 0;
}
void UMobaAbilityCharges::EndPlay(const EEndPlayReason::Type Reason)
{
	Stop();
	Super::EndPlay(Reason);
}
