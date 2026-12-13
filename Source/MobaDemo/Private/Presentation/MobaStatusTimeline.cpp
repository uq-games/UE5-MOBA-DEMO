#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystemComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

using namespace MobaTags;
UMobaStatusTimeline::UMobaStatusTimeline()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}
void UMobaStatusTimeline::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMobaStatusTimeline, Clocks);
	DOREPLIFETIME(UMobaStatusTimeline, Lifetime);
}
float UMobaStatusTimeline::Now() const
{
	const auto* GS = GetWorld()->GetGameState();
	return GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}
bool UMobaStatusTimeline::Visible(const AActor* Actor)
{
	if (!IsValid(Actor) || Actor->IsHidden() || Actor->GetNetMode() == NM_DedicatedServer)
		return false;
	if (const auto* Bar = Actor->FindComponentByClass<UWidgetComponent>(); Bar && !Bar->IsVisible())
		return false;
	if (Actor->HasAuthority())
	{
		auto* PC = Actor->GetWorld()->GetFirstPlayerController();
		if (!PC || !PC->GetPawn() || !UMobaVisionSubsystem::CanSee(PC->GetPawn(), Actor))
			return false;
	}
	return true;
}
bool UMobaStatusTimeline::Inspectable(FGameplayTag Tag)
{
	static const FGameplayTagContainer Tags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
	    State_CrowdControl_Stun, State_CrowdControl_Airborne, State_CrowdControl_Root, State_CrowdControl_Unstoppable,
	    State_Combat_Untargetable, State_Ability_Recalling, State_Ability_CloudRecall, State_Debuff_LiuErSunk,
	    State_Debuff_MiladySlow, State_Debuff_MiladyUltSlow, State_Debuff_HainuoSlow, State_Debuff_Slow,
	    State_Mark_Hainuo, State_Mark_MiladyUlt, State_Summon_Activating, State_Ability_HainuoDomain,
	    State_Buff_MechFrenzy, State_Buff_LiuErEnhancedAttack, State_Form_Melee});
	return Tags.HasTagExact(Tag);
}
void UMobaStatusTimeline::Bind(UAbilitySystemComponent* ASC)
{
	if (!GetOwner()->HasAuthority() || Bound.Get() == ASC)
		return;
	Unbind();
	if (!ASC)
		return;
	Bound = ASC;
	ASC->RegisterGenericGameplayTagEvent().AddUObject(this, &UMobaStatusTimeline::TagChanged);
	ASC->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(this, &UMobaStatusTimeline::Added);
	ASC->OnAnyGameplayEffectRemovedDelegate().AddUObject(this, &UMobaStatusTimeline::Removed);
	Schedule();
}
void UMobaStatusTimeline::Unbind()
{
	if (auto* ASC = Bound.Get())
	{
		ASC->RegisterGenericGameplayTagEvent().RemoveAll(this);
		ASC->OnActiveGameplayEffectAddedDelegateToSelf.RemoveAll(this);
		ASC->OnAnyGameplayEffectRemovedDelegate().RemoveAll(this);
	}
	Bound.Reset();
	if (GetWorld())
		GetWorld()->GetTimerManager().ClearTimer(Pending);
}
void UMobaStatusTimeline::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	Changed.Clear();
	Super::EndPlay(Reason);
}
void UMobaStatusTimeline::TagChanged(FGameplayTag Tag, int32)
{
	if (Inspectable(Tag) || Tag == State_Dead)
		Schedule();
}
void UMobaStatusTimeline::Added(UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
{
	Schedule();
}
void UMobaStatusTimeline::Removed(const FActiveGameplayEffect&)
{
	Schedule();
}
void UMobaStatusTimeline::Schedule()
{
	// A refresh can remove and reapply the same tag during one GAS scope lock.
	if (!Pending.IsValid())
		Pending = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UMobaStatusTimeline::Collect);
}
const FMobaStatusClock* UMobaStatusTimeline::Clock(FGameplayTag Tag) const
{
	return Clocks.FindByPredicate([Tag](const FMobaStatusClock& Entry) { return Entry.Tag == Tag; });
}
void UMobaStatusTimeline::SetSummonLifetime(float Seconds)
{
	if (!GetOwner()->HasAuthority())
		return;
	Lifetime.Span = Seconds;
	Lifetime.End = Now() + Seconds;
	OnRep_Clocks();
}
void UMobaStatusTimeline::SetFlightTime(float Seconds)
{
	if (GetOwner()->HasAuthority())
		FlightTime = Seconds;
}
void UMobaStatusTimeline::Collect()
{
	Pending.Invalidate();
	auto* ASC = Bound.Get();
	if (!ASC || ASC->GetAvatarActor() != GetOwner())
		return;
	const float Time = Now();
	TArray<FMobaStatusClock> Next;
	bool Dirty = false;
	if (!ASC->HasMatchingGameplayTag(State_Dead))
		for (const FGameplayTag& Tag : ASC->GetOwnedGameplayTags())
		{
			if (!Inspectable(Tag))
				continue;
			const auto* Previous = Clock(Tag);
			FMobaStatusClock& Entry = Next.AddDefaulted_GetRef();
			Entry.Tag = Tag;
			const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
			for (const auto& Pair : ASC->GetActiveEffectsTimeRemainingAndDuration(Query))
				if (Pair.Value > 0 && Time + Pair.Key > Entry.End)
				{
					Entry.Span = Pair.Value;
					Entry.End = Time + Pair.Key;
				}
			// These ability phases use infinite GEs removed by timers or completion of the nav route.
			if (Entry.Span <= 0)
			{
				if (Previous)
					Entry = *Previous;
				else
				{
					if (Tag == State_Ability_Recalling)
						Entry.Span = 4;
					if (Tag == State_Ability_CloudRecall)
						Entry.Span = FlightTime;
					if (Tag == State_Combat_Untargetable)
						Entry.Span = .46f;
					Entry.End = Time + Entry.Span;
				}
			}
			Dirty |=
			    !Previous || !FMath::IsNearlyEqual(Entry.End, Previous->End, .002f) || Entry.Span != Previous->Span;
		}
	if (Dirty || Next.Num() != Clocks.Num())
	{
		Clocks = MoveTemp(Next);
		GetOwner()->ForceNetUpdate();
		OnRep_Clocks();
	}
}
void UMobaStatusTimeline::OnRep_Clocks()
{
	if (GetNetMode() != NM_DedicatedServer)
		Changed.Broadcast();
}
