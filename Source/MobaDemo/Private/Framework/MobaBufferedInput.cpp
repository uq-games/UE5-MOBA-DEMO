#include "Framework/MobaAbilityInputComponent.h"

#include "AbilitySystem/MobaAbilityQuery.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Framework/MobaClickMoveComponent.h"
#include "Framework/MobaCombatCursor.h"
#include "Framework/MobaPlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Hero/Common/MobaHeroSkill.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

void UMobaAbilityInputComponent::ClearCombo()
{
	if (auto* World = GetWorld())
		World->GetTimerManager().ClearTimer(BufferTimer);
	BufferTimer.Invalidate();
	Buffered = {};
}

void UMobaAbilityInputComponent::ManualStrike()
{
	QueueCombo(MobaTags::Ability_Attack_Basic);
}

void UMobaAbilityInputComponent::QueueCombo(FGameplayTag Tag)
{
	AMobaHeroCharacter* Hero = nullptr;
	const auto* ASC = GetLocalASC(Hero);
	if (!ASC)
		return;

	ClearCombo();
	if (Tag != MobaTags::Ability_Attack_Basic)
	{
		AActor* Target = nullptr;
		const FMobaCombatCursor Cursor(Controller(), *Hero);
		if (!Cursor.Resolve(Buffered.Point, Target, CommittingLockRange, &Buffered.Direction))
			return;
		Buffered.Target = Target;
	}
	Buffered.Tag = Tag;
	Buffered.Pawn = Hero;
	const double Now = GetWorld()->GetTimeSeconds();
	auto& Window = Buffered.Window;
	Window.Open(Now);
	// Admit only a predicted contact inside the original 220 ms slot. GAS can confirm it later
	// (EndAbility and the follow-up effect travel separately). Never extend a cooldown or idle input.
	auto* Active = Cast<UMobaTargetedMontageAbility>(ASC->ActiveCombatInput());
	if (Active && Window.CanAdmit(Active->LocalChainContact()))
	{
		Buffered.Predecessor = Active;
		const auto* State = Controller().GetPlayerState<APlayerState>();
		const auto* Driver = GetWorld()->GetNetDriver();
		const auto* Link = Driver ? Driver->ServerConnection.Get() : nullptr;
		const double RTT = FMobaComboWindow::RoundTrip(State ? State->GetPingInMilliseconds() * .001 : 0.,
		                                              Link ? Link->AvgLag : 0., Link ? Link->RawPingInSeconds : 0.);
		// The request and its end can each need a retry. Only a previously admitted
		// command waits for this activation. No extension to the 220 ms input window.
		Window.Admit(Active->LocalChainContact(), RTT);
		UE_LOG(LogTemp, Verbose, TEXT("Buffered admit %s contact=%.4f lead=%.4f rtt=%.4f allowance=%.4f"),
		       *Tag.ToString(), Window.Contact, Window.Contact - Now, RTT, Window.ConfirmBy - Window.Contact);
	}
	// A slow frame must not run the same eligibility check several times.
	FTimerManagerTimerParameters Poll;
	Poll.bLoop = Poll.bMaxOncePerFrame = true;
	GetWorld()->GetTimerManager().SetTimer(BufferTimer, this, &UMobaAbilityInputComponent::TryCombo, .01f, Poll);
	TryCombo();
}

void UMobaAbilityInputComponent::TryCombo()
{
	AMobaHeroCharacter* Hero = nullptr;
	auto* ASC = GetLocalASC(Hero);
	const double Now = GetWorld()->GetTimeSeconds();
	auto& Window = Buffered.Window;
	if (!ASC || Buffered.Pawn.Get() != Hero || Window.Expired(Now) ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		if (Window.ConfirmBy > 0. && Now > Window.ConfirmBy)
			UE_LOG(LogTemp, Verbose, TEXT("Buffered timeout %s contact=%.4f wait=%.4f"), *Buffered.Tag.ToString(),
			       Window.Contact, Now - Window.Contact);
		ClearCombo();
		return;
	}
	const auto Tag = Buffered.Tag;
	if (Window.Contact > 0)
	{
		const auto* Previous = Buffered.Predecessor.Get();
		// An out-of-date charging tag can still block movement while confirmation is in flight.
		// Only actual cast interruption clears the admitted command early.
		if (!Previous || Previous->LocalChainContact() != Window.Contact ||
		    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) ||
		    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne))
		{
			ClearCombo();
			return;
		}
		if (Previous->IsActive() || !Previous->FollowUpReady(*ASC, Tag))
			return;
		// One dispatch opportunity on acknowledgement. Normal targeting, costs, tags and server
		// validation still apply. A failed attempt cannot wait past its original input window.
		if (Window.ConfirmBy > 0.)
			UE_LOG(LogTemp, Verbose, TEXT("Buffered ready %s contact=%.4f wait=%.4f"), *Tag.ToString(),
			       Window.Contact, Now - Window.Contact);
		Window.Acknowledge();
	}
	float Left, Duration;
	const FMobaAbilityQuery Query(*ASC, Tag);
	if (Query.Cooldown(Left, Duration) || !Query.CanAfford())
		return;
	if (ASC->CombatBusy())
	{
		if (Buffered.bInterruptedBasic || !Hero->IsInRecovery() || !ASC->ActiveInput(MobaTags::Ability_Attack_Basic))
			return;
		Hero->CancelRecovery();
		if (ASC->CombatBusy())
			return;
		// A retry can still be waiting for a target. Only this transition sends the interruption.
		Buffered.bInterruptedBasic = true;
		Controller().Server_ChannelInput(Hero, EMobaChannelCommand::InterruptBasic, FVector::ZeroVector,
		                                 MobaTags::Ability_Attack_Basic);
	}
	// CancelRecovery can change the active instance. Check again against the current spec.
	if (!ASC->CanActivateAbilityByInputTag(Tag))
		return;
	TGuardValue<bool> Replay(bPlayingRequest, true);
	if (Tag == MobaTags::Ability_Attack_Basic)
	{
		if (!Controller().MoveCommands().ManualStrike())
			return;
	}
	else
	{
		ActivateAbilityInput(Tag);
		const auto* Skill = Cast<UMobaHeroSkill>(ASC->ActiveInput(Tag));
		if (Skill && Skill->ChargeDuration() > 0)
			ReleaseCharge(Buffered.Point, Tag);
	}
	ClearCombo();
}
