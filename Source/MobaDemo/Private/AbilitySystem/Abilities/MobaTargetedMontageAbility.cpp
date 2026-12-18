#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "Character/MobaHeroCharacter.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/World.h"
#include "Combat/MobaCombatAimInterface.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MobaGameplayTags.h"

UMobaTargetedMontageAbility::UMobaTargetedMontageAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

void UMobaTargetedMontageAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                  const FGameplayAbilityActorInfo* ActorInfo,
                                                  const FGameplayAbilityActivationInfo ActivationInfo,
                                                  const FGameplayEventData* TriggerEventData)
{
	AActor* Source = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!IsValid(Source) || !IsValid(ASC) || (!UsesCursorData() && !CommitAbility(Handle, ActorInfo, ActivationInfo)))
	{
		FinishAttack(true);
		return;
	}
	if (!IsActive())
	{
		return;
	}

	SwingStart = GetWorld()->GetTimeSeconds();
	PredictedContact = 0;
	bHitResolved = false;
	RequestedTarget.Reset();
	CursorLocation = Source->GetActorLocation();
	if (auto* Character = Cast<ACharacter>(Source); bStopMovementOnActivate && Character)
	{
		Character->ConsumeMovementInputVector();
		Character->GetCharacterMovement()->StopMovementImmediately();
	}

	const bool bAuthority = HasAuthority(&ActivationInfo);
	if (bAuthority && ActorInfo->PlayerController.IsValid() && !IsLocallyControlled())
	{
		const FPredictionKey PredictionKey = ActivationInfo.GetActivationPredictionKey();
		AimDataDelegateHandle = ASC->AbilityTargetDataSetDelegate(Handle, PredictionKey)
		                            .AddUObject(this, &UMobaTargetedMontageAbility::OnAimDataReceived);
		Source->GetWorldTimerManager().SetTimer(
		    AimDataTimeoutHandle, this, &UMobaTargetedMontageAbility::OnAimDataTimeout, AimDataTimeoutSeconds, false);
		ASC->CallReplicatedTargetDataDelegatesIfSet(Handle, PredictionKey);
		return;
	}

	const APawn* Pawn = Cast<APawn>(Source);
	const auto* Controller = Pawn ? Cast<IMobaCombatAimInterface>(Pawn->GetController()) : nullptr;
	if (Controller)
		RequestedTarget = Controller->GetCombatAimTarget();
	const FVector Direction = IsLocallyControlled() && Controller ? Controller->GetCombatAimDirection(*Pawn)
	                                                              : Source->GetActorForwardVector().GetSafeNormal2D();

	if (UsesCursorData())
	{
		AActor* CursorActor = nullptr;
		if (!Controller || !Controller->CursorPoint(*Pawn, CursorLocation, CursorActor))
		{
			FinishAttack(true);
			return;
		}
		RequestedTarget = Cast<IMobaCombatUnitInterface>(CursorActor) ? CursorActor : nullptr;
	}
	if (IsLocallyControlled() && !bAuthority)
	{
		// A clicked actor is a preference. The server independently checks range, hostility and the hit volume.
		auto* AimData = new FGameplayAbilityTargetData_LocationInfo();
		AimData->SourceLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		AimData->SourceLocation.LiteralTransform.SetTranslation(CursorLocation);
		AimData->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		AimData->TargetLocation.LiteralTransform.SetTranslation(Direction);
		FGameplayAbilityTargetDataHandle TargetData(AimData);
		if (RequestedTarget.IsValid())
		{
			auto* Selection = new FGameplayAbilityTargetData_ActorArray();
			Selection->TargetActorArray.Add(RequestedTarget);
			TargetData.Add(Selection);
		}
		FScopedPredictionWindow PredictionWindow(ASC, true);
		ASC->CallServerSetReplicatedTargetData(Handle, ActivationInfo.GetActivationPredictionKey(), TargetData,
		                                       FGameplayTag(), ASC->ScopedPredictionKey);
	}

	StartAttack(Direction);
}

void UMobaTargetedMontageAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
                                             const FGameplayAbilityActorInfo* ActorInfo,
                                             const FGameplayAbilityActivationInfo ActivationInfo,
                                             bool bReplicateEndAbility, bool bWasCancelled)
{
	// EndAbility can be entered from a task's multicast. Detach here, let GAS destroy the tasks.
	UnbindContact();
	if (auto* Task = Playback.Get())
	{
		Task->OnCompleted.RemoveDynamic(this, &UMobaTargetedMontageAbility::OnMontageCompleted);
		Task->OnInterrupted.RemoveDynamic(this, &UMobaTargetedMontageAbility::OnMontageInterrupted);
		Task->OnCancelled.RemoveDynamic(this, &UMobaTargetedMontageAbility::OnMontageInterrupted);
	}
	Playback.Reset();
	if (auto* Hero = ActorInfo ? Cast<AMobaHeroCharacter>(ActorInfo->AvatarActor.Get()) : nullptr)
	{
		if (bHitResolved && Hero->HasAuthority())
			Hero->SetRecoveryClip(nullptr);
		if (bWasCancelled)
			Hero->CancelPredictedStage(ActivationInfo.GetActivationPredictionKey());
	}
	if (bWasCancelled)
		PredictedContact = 0;
	ContactAction = nullptr;
	ExpectedClip.Reset();
	ClearAimWait(Handle, ActivationInfo);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MontageTimeoutHandle);
		World->GetTimerManager().ClearTimer(StrikeTimer);
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UMobaTargetedMontageAbility::OnAimDataReceived(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag)
{
	const FGameplayAbilityTargetData* Data =
	    (TargetData.Num() == 1 || TargetData.Num() == 2) ? TargetData.Get(0) : nullptr;
	FVector Direction = FVector::ZeroVector;
	if (Data && Data->GetScriptStruct() == FGameplayAbilityTargetData_LocationInfo::StaticStruct())
	{
		const auto* AimData = static_cast<const FGameplayAbilityTargetData_LocationInfo*>(Data);
		if (AimData->TargetLocation.LocationType == EGameplayAbilityTargetingLocationType::LiteralTransform)
		{
			if (UsesCursorData() &&
			    AimData->SourceLocation.LocationType == EGameplayAbilityTargetingLocationType::LiteralTransform)
				CursorLocation = AimData->SourceLocation.LiteralTransform.GetTranslation();
			Direction = AimData->TargetLocation.LiteralTransform.GetTranslation();
		}
	}

	if (TargetData.Num() == 2)
	{
		const auto* Selection = TargetData.Get(1);
		if (Selection && Selection->GetScriptStruct() == FGameplayAbilityTargetData_ActorArray::StaticStruct())
		{
			const auto& Actors = static_cast<const FGameplayAbilityTargetData_ActorArray*>(Selection)->TargetActorArray;
			if (Actors.Num() == 1 && CanSelect(GetAvatarActorFromActorInfo(), Actors[0].Get()))
			{
				RequestedTarget = Actors[0];
			}
		}
	}
	ClearAimWait(CurrentSpecHandle, CurrentActivationInfo);
	if (Direction.ContainsNaN() || !FMath::IsNearlyZero(Direction.Z) || !Direction.IsNormalized())
	{
		FinishAttack(true);
		return;
	}

	StartAttack(Direction.GetSafeNormal2D());
}

void UMobaTargetedMontageAbility::OnAimDataTimeout()
{
	FinishAttack(true);
}

void UMobaTargetedMontageAbility::ClearAimWait(const FGameplayAbilitySpecHandle Handle,
                                               const FGameplayAbilityActivationInfo& ActivationInfo)
{
	if (AimDataDelegateHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			const FPredictionKey PredictionKey = ActivationInfo.GetActivationPredictionKey();
			ASC->AbilityTargetDataSetDelegate(Handle, PredictionKey).Remove(AimDataDelegateHandle);
			ASC->ConsumeClientReplicatedTargetData(Handle, PredictionKey);
		}
		AimDataDelegateHandle.Reset();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AimDataTimeoutHandle);
	}
}

void UMobaTargetedMontageAbility::StartAttack(const FVector& Direction)
{
	AActor* Source = GetAvatarActorFromActorInfo();
	const auto* Unit = Cast<IMobaCombatUnitInterface>(Source);
	if (!IsActive() || !Unit || Unit->IsUnitDead())
	{
		FinishAttack(true);
		return;
	}

	if (UsesCursorData() && (CursorLocation.ContainsNaN() || !ValidateCursor(Source) ||
	                         !CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)))
	{
		FinishAttack(true);
		return;
	}
	AimDirection = Direction;
	if (bOrientToAimDirection)
	{
		FRotator Rotation = Source->GetActorRotation();
		Rotation.Yaw = AimDirection.Rotation().Yaw;
		Source->SetActorRotation(Rotation);
	}

	const bool bAuthority = HasAuthority(&CurrentActivationInfo);
	if (bAuthority)
	{
		Source->ForceNetUpdate();
	}
	UAnimMontage* Montage = PrepareAttack(Source);
	if (!bAuthority && IsLocallyControlled() && ChainContactDelay() > 0.f)
		PredictedContact = SwingStart + ChargeDuration() + ChainContactDelay();
	// Replicated stage montages replace each other before landing. The owning
	// prediction must stay active until GAS receives the authoritative end.
	if (!bAuthority && UsesStagedMotion())
	{
		// Presentation only. No local movement, gameplay event task or hit resolution.
		if (Montage && ChargeDuration() <= 0.f)
			if (auto* Hero = Cast<AMobaHeroCharacter>(Source))
				Hero->PredictStage(Montage, CurrentActivationInfo.GetActivationPredictionKey());
		return;
	}
	if (bAuthority && BeginSequence(Source))
	{
		if (Montage && IsActive())
			CastChecked<AMobaHeroCharacter>(Source)->Stage(Montage, CurrentActivationInfo.GetActivationPredictionKey());
		return;
	}
	if (!Montage)
	{
		OnMontageCompleted();
		return;
	}

	if (bAuthority)
		ArmContact(Montage, StrikeTime);

	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
	    this, NAME_None, Montage, 1.0f, NAME_None, !ReleaseAtContact(), 1.0f, 0.0f, true);
	Playback = MontageTask;
	MontageTask->OnCompleted.AddDynamic(this, &UMobaTargetedMontageAbility::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &UMobaTargetedMontageAbility::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UMobaTargetedMontageAbility::OnMontageInterrupted);

	// A looping or stalled montage must release the ability without granting a fallback hit.
	const float MontageTimeout = Montage->GetPlayLength() / FMath::Max(Montage->RateScale, 0.01f) + 1.0f;
	Source->GetWorldTimerManager().SetTimer(MontageTimeoutHandle, this,
	                                        &UMobaTargetedMontageAbility::OnMontageInterrupted, MontageTimeout, false);
	MontageTask->ReadyForActivation();
}

void UMobaTargetedMontageAbility::NoteChargeRelease()
{
	if (IsActive() && IsLocallyControlled() && PredictedContact > 0 && ChargeDuration() > 0.f)
		PredictedContact = FMath::Min(PredictedContact, GetWorld()->GetTimeSeconds() + ChainContactDelay());
}

void UMobaTargetedMontageAbility::UnbindContact()
{
	if (auto* Wait = HitListener.Get())
		Wait->EventReceived.RemoveDynamic(this, &UMobaTargetedMontageAbility::OnHitEvent);
	HitListener.Reset();
}

void UMobaTargetedMontageAbility::ArmContact(UAnimMontage* Clip, float ContactSeconds, TFunction<void()> OnContact)
{
	if (!HasAuthority(&CurrentActivationInfo) || !IsActive())
		return;
	UnbindContact();
	GetWorld()->GetTimerManager().ClearTimer(StrikeTimer);
	ExpectedClip = Clip;
	ContactAction = MoveTemp(OnContact);
	if (Clip && HitEventTag.IsValid())
	{
		auto* Wait = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, HitEventTag, nullptr, false, true);
		HitListener = Wait;
		Wait->EventReceived.AddDynamic(this, &UMobaTargetedMontageAbility::OnHitEvent);
		Wait->ReadyForActivation();
	}
	// Give the server mesh a tick to deliver its own notify. Never accept a client hit time.
	if (ContactSeconds > 0)
		GetWorld()->GetTimerManager().SetTimer(StrikeTimer, this, &UMobaTargetedMontageAbility::ResolveHitOnce,
		                                      ContactSeconds + (HitEventTag.IsValid() ? .065f : 0.f), false);
}

void UMobaTargetedMontageAbility::OnHitEvent(FGameplayEventData Payload)
{
	if (!bHitResolved && IsActive() && ExpectedClip.IsValid() && Payload.OptionalObject == ExpectedClip.Get() &&
	    Payload.Instigator == GetAvatarActorFromActorInfo())
	{
		UE_LOG(LogTemp, Verbose, TEXT("Authoritative montage contact %s"), *ExpectedClip->GetName());
		ResolveHitOnce();
	}
}

void UMobaTargetedMontageAbility::OnMontageCompleted()
{
	// Wait for completion so an interruption during blend-out cannot grant a fallback hit.
	ResolveHitOnce();
	FinishAttack(false);
}

void UMobaTargetedMontageAbility::OnMontageInterrupted()
{
	FinishAttack(true);
}

void UMobaTargetedMontageAbility::ResolveHitOnce()
{
	if (!IsActive() || bHitResolved || !HasAuthority(&CurrentActivationInfo))
	{
		return;
	}

	AActor* Source = GetAvatarActorFromActorInfo();
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Unit = Cast<IMobaCombatUnitInterface>(Source);
	if (IsValid(Source) && Unit && !Unit->IsUnitDead() && IsValid(ASC) && ASC->GetAvatarActor() == Source &&
	    !ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) &&
	    !ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne))
	{
		bHitResolved = true;
		GetWorld()->GetTimerManager().ClearTimer(StrikeTimer);
		if (ContactAction)
		{
			auto Action = MoveTemp(ContactAction);
			Action();
			return;
		}
		ResolveHit(Source);
		if (ReleaseAtContact() && IsActive())
		{
			// Release Casting now. An unopposed recovery continues in the slot,
			// otherwise the next montage blends it out.
			FinishAttack(false);
			return;
		}
		if (auto* Hero = Cast<AMobaHeroCharacter>(Source); Hero && IsActive() && !Hero->IsDead())
			Hero->SetRecoveryClip(ASC->GetCurrentMontage());
	}
	else if (ContactAction)
	{
		// A rejected staged contact must release its movement and delegate too.
		FinishAttack(true);
	}
}

bool UMobaTargetedMontageAbility::CanRetreatBeforeContact() const
{
	return IsActive() && !UsesStagedMotion() && !bHitResolved && StrikeTime > 0 &&
	       GetWorld()->GetTimeSeconds() - SwingStart < StrikeTime - .09f;
}

void UMobaTargetedMontageAbility::FinishAttack(bool bWasCancelled)
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, HasAuthority(&CurrentActivationInfo),
		           bWasCancelled);
	}
}

void UMobaTargetedMontageAbility::ResolveHit_Implementation(AActor*)
{
}

UAnimMontage* UMobaTargetedMontageAbility::NextAttack(AActor* Source)
{
	if (auto* Hero = Cast<AMobaHeroCharacter>(Source); Hero && !Attacks.IsEmpty())
	{
		return Attacks[Hero->TakeComboIndex(Attacks.Num())].Get();
	}
	return AttackMontage;
}
void UMobaTargetedMontageAbility::Stage(int32 Index)
{
	if (auto* Hero = Cast<AMobaHeroCharacter>(GetAvatarActorFromActorInfo()); Hero && Stages.IsValidIndex(Index))
		Hero->Stage(Stages[Index]);
}
