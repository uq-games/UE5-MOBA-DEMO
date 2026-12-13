#include "AbilitySystem/MobaAbilityCharges.h"
#include "Framework/MobaGameState.h"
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
		const float Delay = FMath::Max(.5f, Period);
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
