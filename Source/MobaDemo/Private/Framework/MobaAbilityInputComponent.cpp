#include "Framework/MobaAbilityInputComponent.h"

#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilityQuery.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Framework/MobaClickMoveComponent.h"
#include "Framework/MobaCombatCursor.h"
#include "Framework/MobaLocalTargeting.h"
#include "Framework/MobaInputConfig.h"
#include "Framework/MobaPlayerController.h"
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

UMobaAbilitySystemComponent* UMobaAbilityInputComponent::GetLocalASC(AMobaHeroCharacter*& OutHero) const
{
	const auto& PC = Controller();
	OutHero = Cast<AMobaHeroCharacter>(PC.GetPawn());
	if (!PC.IsLocalController() || !IsValid(OutHero) || !OutHero->IsLocallyControlled() || OutHero->IsDead())
		return nullptr;
	// PlayerState survives a pawn switch. Ignore input until both sides of the local binding agree.
	auto* ASC = Cast<UMobaAbilitySystemComponent>(OutHero->GetAbilitySystemComponent());
	return IsValid(ASC) && ASC->GetAvatarActor() == OutHero ? ASC : nullptr;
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
	AMobaHeroCharacter* Hero = nullptr;
	const auto* ASC = GetLocalASC(Hero);
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (!ASC || Now < NextSkillFeedback)
		return;
	const auto* Def = Controller().LocalHeroDefinition();
	const FMobaAbilityQuery Query(*ASC, InputTag);
	if (!Def || !Query.Definition())
		return;
	const auto* Charges = Hero->FindComponentByClass<UMobaAbilityCharges>();
	float Left = 0, Span = 0;
	const bool Cooling = Query.Cooldown(Left, Span) ||
	                     (Charges && Charges->Input == InputTag && !Charges->State.Current);
	if (Cooling || !Query.CanAfford())
	{
		NextSkillFeedback = Now + 1.6;
		Controller().PlayLocalEffect(Cooling ? Def->CooldownSound : Def->LowManaSound);
	}
}

void UMobaAbilityInputComponent::ActivateAbilityInput(FGameplayTag InputTag)
{
	AMobaHeroCharacter* Hero = nullptr;
	auto* ASC = GetLocalASC(Hero);
	if (!ASC)
		return;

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
	AMobaHeroCharacter* Hero = nullptr;
	auto* ASC = GetLocalASC(Hero);
	if (!ASC)
		return;
	const auto* Ability = ASC->GetAbilityByInputTag(InputTag);
	if (!Ability)
		return;
	const auto* Skill = Cast<UMobaHeroSkill>(Ability);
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
	PreviewPawn = Hero;
	if (Skill && Skill->ChargeDuration() > 0)
		BeginHeldCharge();
}

void UMobaAbilityInputComponent::BeginHeldCharge()
{
	AMobaHeroCharacter* Hero = nullptr;
	auto* ASC = GetLocalASC(Hero);
	if (!ASC || PreviewPawn.Get() != Hero || bHoldingCharge)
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
	AMobaHeroCharacter* Hero = nullptr;
	const auto* ASC = GetLocalASC(Hero);
	if (!ASC)
		return;
	if (auto* Active = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(InputTag)))
		Active->NoteChargeRelease();
	Controller().Server_ChannelInput(Hero, EMobaChannelCommand::Release, Point, InputTag);
}

void UMobaAbilityInputComponent::CommitPreview(FGameplayTag InputTag)
{
	if (InputTag != ActivePreviewInputTag)
		return;

	AMobaHeroCharacter* Hero = nullptr;
	const auto* ASC = GetLocalASC(Hero);
	const bool bSamePawn = ASC && PreviewPawn.Get() == Hero;
	const bool bRelease = bHoldingCharge;
	const bool bTapDuringSwing = GetWorld()->GetTimerManager().IsTimerActive(ChargeRetry);
	ClearPreview();
	if (!bSamePawn)
		return;

	FVector Point;
	AActor* Target = nullptr;
	if (bRelease)
	{
		if (CursorPoint(*Hero, Point, Target))
			ReleaseCharge(Point, InputTag);
		else
			Controller().Server_ChannelInput(Hero, EMobaChannelCommand::Move, FVector::ZeroVector, {});
		return;
	}

	const auto* Ability = ASC->GetAbilityByInputTag(InputTag);
	FMobaAbilityPreviewInfo Preview;
	const bool bSingle = Ability && Ability->PreviewFor(*ASC, Preview) &&
	                     Preview.Shape == EMobaAbilityPreviewType::SingleTarget;
	// Restrict assistance to the synchronous target-data read for this single-target cast.
	TGuardValue<float> Scope(CommittingLockRange, bSingle ? Preview.CastRange : 0.f);
	ActivateAbilityInput(InputTag);
	// A tap before the swing ends still needs a release if the charge just started.
	if (bTapDuringSwing && ASC->ActiveInput(InputTag) && CursorPoint(*Hero, Point, Target))
		ReleaseCharge(Point, InputTag);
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
	if (auto* World = GetWorld())
		World->GetTimerManager().ClearTimer(ChargeRetry);
	ChargeRetry.Invalidate();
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

	AMobaHeroCharacter* Hero = nullptr;
	const auto* ASC = GetLocalASC(Hero);
	if (!ASC || PreviewPawn.Get() != Hero)
	{
		// A camera update must never dispatch a reliable gameplay command.
		ClearPreview();
		return;
	}
	if (!IsValid(SkillIndicator))
	{
		return;
	}

	const FMobaAbilityQuery Query(*ASC, ActivePreviewInputTag);
	const auto* Ability = Query.Definition();
	FMobaAbilityPreviewInfo Preview;
	if (!Ability || !Ability->PreviewFor(*ASC, Preview))
	{
		SkillIndicator->HidePreview();
		return;
	}

	FMobaIndicatorState State;
	State.HeroLocation = Hero->GetActorLocation();
	State.AimCenter = State.HeroLocation;
	if (Preview.Shape == EMobaAbilityPreviewType::Line)
	{
		State.AimDirection = AimDirection(*Hero);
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
	State.bOnCooldown = !State.bIsCharging && Query.Cooldown(Remaining, Duration);
	State.bReady = State.bIsCharging || Query.CanActivate();
	State.bCanAffordCost = Query.CanAfford();
	SkillIndicator->ShowPreviewState(State);
}
