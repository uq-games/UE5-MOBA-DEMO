#include "Framework/MobaAbilityInputComponent.h"

#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Framework/MobaClickMoveComponent.h"
#include "Framework/MobaCombatCursor.h"
#include "Framework/MobaLocalTargeting.h"
#include "Framework/MobaInputConfig.h"
#include "Framework/MobaPlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Hero/Common/MobaHeroSkill.h"
#include "Hero/MobaHeroDefinition.h"
#include "InputAction.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillIndicator.h"
#include "TimerManager.h"

AMobaPlayerController& UMobaAbilityInputComponent::Controller() const
{
	return *CastChecked<AMobaPlayerController>(GetOwner());
}

void UMobaAbilityInputComponent::BindManualStrike(UEnhancedInputComponent& Input, const UInputAction* Action)
{
	if (Action)
		Input.BindAction(Action, ETriggerEvent::Started, this, &UMobaAbilityInputComponent::ManualStrike);
}

void UMobaAbilityInputComponent::BindActions(UEnhancedInputComponent& Input, const UMobaInputConfig& Config)
{
	for (const auto& Binding : Config.AbilityBindings)
		BindAbilityInput(Input, Binding);
}

void UMobaAbilityInputComponent::CreateIndicator(TSubclassOf<AMobaSkillIndicator> IndicatorClass)
{
	if (!IndicatorClass || !Controller().IsLocalController() || GetNetMode() == NM_DedicatedServer ||
	    IsValid(SkillIndicator))
		return;
	FActorSpawnParameters Spawn;
	Spawn.Owner = GetOwner();
	Spawn.ObjectFlags |= RF_Transient;
	SkillIndicator =
	    GetWorld()->SpawnActor<AMobaSkillIndicator>(IndicatorClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
}

void UMobaAbilityInputComponent::ResetCommands()
{
	ClearCombo();
	ClearPreview();
	NextSkillFeedback = 0;
}

void UMobaAbilityInputComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ResetCommands();
	if (IsValid(SkillIndicator))
		SkillIndicator->Destroy();
	SkillIndicator = nullptr;
	Super::EndPlay(Reason);
}

bool UMobaAbilityInputComponent::CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const
{
	if (bPlayingRequest && Buffered.Pawn.Get() == &User)
	{
		Point = Buffered.Point;
		Target = Buffered.Target.Get();
		return true;
	}
	return FMobaCombatCursor(Controller(), User).Resolve(Point, Target, CommittingLockRange);
}

FVector UMobaAbilityInputComponent::AimDirection(const APawn& Hero) const
{
	if (bPlayingRequest && Buffered.Pawn.Get() == &Hero && Buffered.Tag != MobaTags::Ability_Attack_Basic)
		return Buffered.Direction;
	return FMobaCombatCursor(Controller(), Hero).Direction();
}

void UMobaAbilityInputComponent::BindAbilityInput(UEnhancedInputComponent& Input,
                                                  const FMobaAbilityInputBinding& Binding)
{
	if (!Binding.InputAction || !Binding.InputTag.IsValid())
	{
		return;
	}
	if (Binding.bPreviewOnHoldActivateOnRelease)
	{
		Input.BindAction(Binding.InputAction, ETriggerEvent::Started, this, &UMobaAbilityInputComponent::StartPreview,
		                 Binding.InputTag);
		Input.BindAction(Binding.InputAction, ETriggerEvent::Completed, this,
		                 &UMobaAbilityInputComponent::CommitPreview, Binding.InputTag);
		Input.BindAction(Binding.InputAction, ETriggerEvent::Canceled, this, &UMobaAbilityInputComponent::CancelPreview,
		                 Binding.InputTag);
	}
	else
	{
		Input.BindAction(Binding.InputAction, ETriggerEvent::Started, this,
		                 &UMobaAbilityInputComponent::ActivateAbilityInput, Binding.InputTag);
	}
}

void UMobaAbilityInputComponent::CheckSkillFeedback(FGameplayTag InputTag)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
	const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	const auto* Def = Controller().LocalHeroDefinition();
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (!ASC || !Def || !Controller().IsLocalController() || Now < NextSkillFeedback ||
	    !ASC->GetAbilityByInputTag(InputTag))
		return;
	const auto* Charges = Hero->FindComponentByClass<UMobaAbilityCharges>();
	float Left = 0, Span = 0;
	const bool Cooling = ASC->GetAbilityCooldown(InputTag, Left, Span) ||
	                     (Charges && Charges->Input == InputTag && !Charges->State.Current);
	if (Cooling || !ASC->CanAffordAbilityByInputTag(InputTag))
	{
		NextSkillFeedback = Now + 1.6;
		Controller().PlayLocalEffect(Cooling ? Def->CooldownSound : Def->LowManaSound);
	}
}

void UMobaAbilityInputComponent::ActivateAbilityInput(FGameplayTag InputTag)
{
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
	if (!Controller().IsLocalController() || !IsValid(Hero))
	{
		return;
	}
	if (UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	    ASC && ASC->GetAvatarActor() == Hero)
	{
		if (InputTag == MobaTags::Ability_Attack_Basic)
		{
			ClearCombo();
			Controller().MoveCommands().StartAttackMove();
			return;
		}
		// A non-channelled utility must not take ownership of movement or a queued attack.
		if (InputTag == MobaTags::Ability_Utility_Recovery)
		{
			CheckSkillFeedback(InputTag);
			ASC->TryActivateAbilityByInputTag(InputTag);
			return;
		}
		if (!bPlayingRequest && InputTag != MobaTags::Ability_Utility_Recall && ASC->CombatBusy())
		{
			QueueCombo(InputTag);
			return;
		}
		if (!bPlayingRequest)
			ClearCombo();
		if (InputTag == MobaTags::Ability_Utility_Recall)
		{
			Controller().MoveCommands().CancelMoveCommand();
			Controller().Server_ChannelInput(Hero, EMobaChannelCommand::Recall, FVector::ZeroVector, FGameplayTag());
			return;
		}
		const UMobaGameplayAbility* Ability = ASC->GetAbilityByInputTag(InputTag);
		if (const auto* Skill = Cast<UMobaHeroSkill>(Ability);
		    Skill && Skill->TryHandlePressedRecast(*ASC, InputTag, Hero->GetActorLocation()))
			return;
		const bool bStopsClickMove = Ability && Ability->StopsClickMove();
		if (ASC->TryActivateAbilityByInputTag(InputTag) && bStopsClickMove)
		{
			Controller().MoveCommands().CancelMoveCommand();
		}
	}
}

void UMobaAbilityInputComponent::OnMove()
{
	ClearCombo();
	if (!Controller().IsLocalController() || !Controller().GetPawn())
		return;
	FVector Point;
	AActor* Target = nullptr;
	if (!CursorPoint(*Controller().GetPawn(), Point, Target))
		Point = Controller().GetPawn()->GetActorLocation();
	if (bHoldingCharge)
		ClearPreview();
	if (auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn()))
		Hero->CancelRecovery();
	Controller().Server_ChannelInput(Controller().GetPawn(), EMobaChannelCommand::Move, Point, FGameplayTag());
}

void UMobaAbilityInputComponent::StartPreview(FGameplayTag InputTag)
{
	if (const APawn* LivingPawn = Controller().GetLivingPawn())
	{
		auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
		auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
		const auto* Skill = ASC ? Cast<UMobaHeroSkill>(ASC->GetAbilityByInputTag(InputTag)) : nullptr;
		if (Skill && Skill->ShouldBypassPreviewOnPress(*ASC))
		{
			CancelPreview(ActivePreviewInputTag);
			if (Skill->TryHandlePressedRecast(*ASC, InputTag, Hero->GetActorLocation()))
				return;
		}
		if (ActivePreviewInputTag.IsValid() && ActivePreviewInputTag != InputTag)
			CancelPreview(ActivePreviewInputTag);
		CheckSkillFeedback(InputTag);
		ActivePreviewInputTag = InputTag;
		PreviewPawn = LivingPawn;
		if (Skill && Skill->ChargeDuration() > 0)
			BeginHeldCharge();
	}
}

void UMobaAbilityInputComponent::BeginHeldCharge()
{
	auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
	if (!Controller().IsLocalController() || !Hero || PreviewPawn.Get() != Hero || Hero->IsDead() || bHoldingCharge)
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (!ASC || ASC->GetAvatarActor() != Hero)
		return;
	// Holding a charge during a basic must not interrupt it. Only wait on this specific swing.
	if (ASC->CombatBusy())
	{
		GetWorld()->GetTimerManager().SetTimer(ChargeRetry, this, &UMobaAbilityInputComponent::BeginHeldCharge, .035f);
		return;
	}
	const auto* Skill = Cast<UMobaHeroSkill>(ASC->GetAbilityByInputTag(ActivePreviewInputTag));
	if (Skill && Skill->ChargeDuration() > 0 && ASC->CanActivateAbilityByInputTag(ActivePreviewInputTag) &&
	    ASC->TryActivateAbilityByInputTag(ActivePreviewInputTag))
	{
		bHoldingCharge = true;
		ChargePreviewStart = GetWorld()->GetTimeSeconds();
		if (Skill->StopsClickMove())
			Controller().MoveCommands().CancelMoveCommand();
	}
}

void UMobaAbilityInputComponent::ReleaseCharge(FVector Point, FGameplayTag InputTag)
{
	if (const auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn()))
		if (const auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()))
			if (auto* Active = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(InputTag)))
				Active->NoteChargeRelease();
	Controller().Server_ChannelInput(Controller().GetPawn(), EMobaChannelCommand::Release, Point, InputTag);
}

void UMobaAbilityInputComponent::CommitPreview(FGameplayTag InputTag)
{
	if (InputTag == ActivePreviewInputTag)
	{
		const bool bSamePawn = PreviewPawn.IsValid() && PreviewPawn.Get() == Controller().GetLivingPawn();
		const bool Release = bHoldingCharge;
		const bool bTapDuringSwing = GetWorld()->GetTimerManager().IsTimerActive(ChargeRetry);
		bHoldingCharge = false;
		CancelPreview(InputTag);
		if (bSamePawn && Release)
		{
			FVector Point;
			AActor* Actor = nullptr;
			if (CursorPoint(*Controller().GetPawn(), Point, Actor))
				ReleaseCharge(Point, InputTag);
			else
				Controller().Server_ChannelInput(Controller().GetPawn(), EMobaChannelCommand::Move, FVector::ZeroVector,
				                                 FGameplayTag());
			return;
		}
		if (bSamePawn)
		{
			// Restrict assistance to the synchronous target-data read for a
			// single-target cast.
			const auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
			const auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
			const auto* Ability = ASC ? ASC->GetAbilityByInputTag(InputTag) : nullptr;
			FMobaAbilityPreviewInfo P;
			const bool bSingle =
			    Ability && Ability->PreviewFor(*ASC, P) && P.Shape == EMobaAbilityPreviewType::SingleTarget;
			TGuardValue<float> Scope(CommittingLockRange, bSingle ? P.CastRange : 0.f);
			ActivateAbilityInput(InputTag);
			// A quick release before the swing ends still needs the release event for a new charge.
			if (bTapDuringSwing && ASC && ASC->ActiveInput(InputTag))
			{
				FVector Point;
				AActor* Actor = nullptr;
				if (CursorPoint(*Hero, Point, Actor))
					ReleaseCharge(Point, InputTag);
			}
		}
	}
}

void UMobaAbilityInputComponent::CancelPreview(FGameplayTag InputTag)
{
	if (InputTag != ActivePreviewInputTag)
		return;
	if (bHoldingCharge && PreviewPawn.IsValid() && PreviewPawn.Get() == Controller().GetPawn())
		Controller().Server_ChannelInput(Controller().GetPawn(), EMobaChannelCommand::Move, FVector::ZeroVector, {});
	ClearPreview();
}

void UMobaAbilityInputComponent::ClearPreview()
{
	GetWorld()->GetTimerManager().ClearTimer(ChargeRetry);
	bHoldingCharge = false;
	ActivePreviewInputTag = {};
	PreviewPawn.Reset();
	if (IsValid(SkillIndicator))
		SkillIndicator->HidePreview();
}

void UMobaAbilityInputComponent::UpdateSkillPreview()
{
	if (!ActivePreviewInputTag.IsValid())
	{
		return;
	}

	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(Controller().GetLivingPawn());
	if (!Hero || PreviewPawn.Get() != Hero)
	{
		// A camera update must never dispatch a reliable gameplay command.
		ClearPreview();
		return;
	}
	if (!IsValid(SkillIndicator))
	{
		return;
	}

	const UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	const UMobaGameplayAbility* Ability = ASC ? ASC->GetAbilityByInputTag(ActivePreviewInputTag) : nullptr;
	FMobaAbilityPreviewInfo Preview;
	if (!Ability || !Ability->PreviewFor(*ASC, Preview))
	{
		SkillIndicator->HidePreview();
		return;
	}

	FMobaIndicatorState State;
	State.HeroLocation = Hero->GetActorLocation();
	State.AimDirection = AimDirection(*Hero);
	State.AimCenter = State.HeroLocation;
	if (Preview.Shape == EMobaAbilityPreviewType::Line)
	{
		State.AimCenter += State.AimDirection * (Preview.ForwardOffset + Preview.CastRange * .5f);
		if (const auto* Skill = Cast<UMobaHeroSkill>(Ability))
		{
			State.Preview = Preview;
			Skill->DecoratePreview(*Hero, State);
		}
	}
	else if (Preview.Shape == EMobaAbilityPreviewType::TargetLocationCircle ||
	         Preview.Shape == EMobaAbilityPreviewType::SingleTarget)
	{
		FVector Point;
		AActor* CursorActor = nullptr;
		if (CursorPoint(*Hero, Point, CursorActor))
		{
			if (Preview.Shape == EMobaAbilityPreviewType::SingleTarget)
			{
				if (auto* Target = MobaLocalTargeting::Assist(*Hero, Point, CursorActor, Preview.CastRange))
				{
					State.bTargetLocked = true;
					State.AimCenter = Target->GetActorLocation();
					Preview.Radius = CastChecked<IMobaCombatUnitInterface>(Target)->GetCombatRadius() + 45.f;
				}
			}
			else
				State.AimCenter += (Point - State.HeroLocation).GetClampedToMaxSize2D(Preview.CastRange);
		}
	}
	State.Preview = Preview;
	const auto* Charge = Cast<UMobaHeroSkill>(Ability);
	State.bIsCharging = bHoldingCharge && Charge && Charge->IsCharging(*ASC);
	if (State.bIsCharging)
		State.ChargeProgress = FMath::Clamp(
		    (GetWorld()->GetTimeSeconds() - ChargePreviewStart) / FMath::Max(.01f, Charge->ChargeDuration()), 0., 1.);
	float Remaining, Duration;
	State.bOnCooldown = !State.bIsCharging && ASC->GetAbilityCooldown(ActivePreviewInputTag, Remaining, Duration);
	State.bReady = State.bIsCharging || ASC->CanActivateAbilityByInputTag(ActivePreviewInputTag);
	State.bCanAffordCost = ASC->CanAffordAbilityByInputTag(ActivePreviewInputTag);
	SkillIndicator->ShowPreviewState(State);
}

void UMobaAbilityInputComponent::ClearCombo()
{
	GetWorld()->GetTimerManager().ClearTimer(BufferTimer);
	Buffered = {};
}

void UMobaAbilityInputComponent::ManualStrike()
{
	QueueCombo(MobaTags::Ability_Attack_Basic);
}

void UMobaAbilityInputComponent::QueueCombo(FGameplayTag Tag)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Controller().GetPawn());
	if (!Controller().IsLocalController() || !Hero || Hero->IsDead())
		return;
	ClearCombo();
	AActor* Actor = nullptr;
	if (Tag != MobaTags::Ability_Attack_Basic && !CursorPoint(*Hero, Buffered.Point, Actor))
		return;
	Buffered.Direction = AimDirection(*Hero);
	Buffered.Target = Actor;
	Buffered.Tag = Tag;
	Buffered.Pawn = Hero;
	Buffered.Expires = GetWorld()->GetTimeSeconds() + .22;
	// Admit only a predicted contact inside the original 220 ms slot. GAS can confirm it later
	// (EndAbility and the follow-up effect travel separately). Never extend a cooldown or idle input.
	const auto* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	auto* Active = ASC ? Cast<UMobaTargetedMontageAbility>(ASC->ActiveCombatInput()) : nullptr;
	if (Active && Active->LocalChainContact() > 0 && Active->LocalChainContact() <= Buffered.Expires)
	{
		Buffered.Predecessor = Active;
		Buffered.Contact = Active->LocalChainContact();
		const auto* State = Controller().GetPlayerState<APlayerState>();
		const auto* Driver = GetWorld()->GetNetDriver();
		const auto* Link = Driver ? Driver->ServerConnection.Get() : nullptr;
		const double RTT = FMath::Max(State ? State->GetPingInMilliseconds() * .001 : 0.,
		                              Link ? double(Link->AvgLag) : 0.);
		// The request and its end can each need a retry. Only a previously admitted
		// command waits for this activation. No extension to the 220 ms input window.
		const double Allowance = FMath::Clamp(3. * RTT + .12, .12, .90);
		Buffered.ConfirmBy = Buffered.Contact + Allowance;
		UE_LOG(LogTemp, Verbose, TEXT("Buffered admit %s contact=%.4f lead=%.4f rtt=%.4f allowance=%.4f"),
		       *Tag.ToString(), Buffered.Contact, Buffered.Contact - GetWorld()->GetTimeSeconds(), RTT, Allowance);
	}
	// A slow frame must not run the same eligibility check several times.
	FTimerManagerTimerParameters Poll;
	Poll.bLoop = Poll.bMaxOncePerFrame = true;
	GetWorld()->GetTimerManager().SetTimer(BufferTimer, this, &UMobaAbilityInputComponent::TryCombo, .01f, Poll);
	TryCombo();
}

void UMobaAbilityInputComponent::TryCombo()
{
	auto* Hero = Cast<AMobaHeroCharacter>(Buffered.Pawn.Get());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!ASC || !Controller().IsLocalController() || Controller().GetPawn() != Hero || ASC->GetAvatarActor() != Hero ||
	    Hero->IsDead() || Now > FMath::Max(Buffered.Expires, Buffered.ConfirmBy) ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		if (Buffered.ConfirmBy > 0. && Now > Buffered.ConfirmBy)
			UE_LOG(LogTemp, Verbose, TEXT("Buffered timeout %s contact=%.4f wait=%.4f"), *Buffered.Tag.ToString(),
			       Buffered.Contact, Now - Buffered.Contact);
		ClearCombo();
		return;
	}
	const auto Tag = Buffered.Tag;
	if (Buffered.Contact > 0)
	{
		const auto* Previous = Buffered.Predecessor.Get();
		// An out-of-date charging tag can still block movement while confirmation is in flight.
		// Only actual cast interruption clears the admitted command early.
		if (!Previous || Previous->LocalChainContact() != Buffered.Contact ||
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
		if (Buffered.ConfirmBy > 0.)
			UE_LOG(LogTemp, Verbose, TEXT("Buffered ready %s contact=%.4f wait=%.4f"), *Tag.ToString(),
			       Buffered.Contact, Now - Buffered.Contact);
		Buffered.ConfirmBy = 0;
	}
	float Left, Duration;
	if (ASC->GetAbilityCooldown(Tag, Left, Duration) || !ASC->CanAffordAbilityByInputTag(Tag))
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
