#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaCharacterBase.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Framework/MobaPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"

namespace
{
	constexpr float AimDataTimeoutSeconds = 1.0f;
}

UMobaGameplayAbility::UMobaGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bServerRespectsRemoteAbilityCancellation = false;
	ActivationBlockedTags.AddTag(MobaTags::State_Dead);
	ActivationBlockedTags.AddTag(MobaTags::State_CrowdControl_Stun);
}

void UMobaGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AMobaCharacterBase* Source = ActorInfo ? Cast<AMobaCharacterBase>(ActorInfo->AvatarActor.Get()) : nullptr;
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!IsValid(Source) || !IsValid(ASC) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		FinishAttack(true);
		return;
	}
	if (!IsActive())
	{
		return;
	}

	bHitResolved = false;
	Source->ConsumeMovementInputVector();
	Source->GetCharacterMovement()->StopMovementImmediately();

	const bool bAuthority = HasAuthority(&ActivationInfo);
	if (bAuthority && ActorInfo->PlayerController.IsValid() && !IsLocallyControlled())
	{
		const FPredictionKey PredictionKey = ActivationInfo.GetActivationPredictionKey();
		AimDataDelegateHandle = ASC->AbilityTargetDataSetDelegate(Handle, PredictionKey)
			.AddUObject(this, &UMobaGameplayAbility::OnAimDataReceived);
		Source->GetWorldTimerManager().SetTimer(AimDataTimeoutHandle, this, &UMobaGameplayAbility::OnAimDataTimeout,
			AimDataTimeoutSeconds, false);
		ASC->CallReplicatedTargetDataDelegatesIfSet(Handle, PredictionKey);
		return;
	}

	const AMobaPlayerController* Controller = Cast<AMobaPlayerController>(ActorInfo->PlayerController.Get());
	const FVector Direction = IsLocallyControlled() && Controller
		? Controller->GetCombatAimDirection(*Source)
		: Source->GetActorForwardVector().GetSafeNormal2D();

	if (IsLocallyControlled() && !bAuthority)
	{
		// The payload carries only a unit direction. The server uses its own avatar location and ranges.
		auto* AimData = new FGameplayAbilityTargetData_LocationInfo();
		AimData->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		AimData->TargetLocation.LiteralTransform.SetTranslation(Direction);
		const FGameplayAbilityTargetDataHandle TargetData(AimData);
		FScopedPredictionWindow PredictionWindow(ASC, true);
		ASC->CallServerSetReplicatedTargetData(Handle, ActivationInfo.GetActivationPredictionKey(),
			TargetData, FGameplayTag(), ASC->ScopedPredictionKey);
	}

	StartAttack(Direction);
}

void UMobaGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	ClearAimWait(Handle, ActivationInfo);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MontageTimeoutHandle);
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UMobaGameplayAbility::OnAimDataReceived(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag)
{
	const FGameplayAbilityTargetData* Data = TargetData.Num() == 1 ? TargetData.Get(0) : nullptr;
	FVector Direction = FVector::ZeroVector;
	if (Data && Data->GetScriptStruct() == FGameplayAbilityTargetData_LocationInfo::StaticStruct())
	{
		const auto* AimData = static_cast<const FGameplayAbilityTargetData_LocationInfo*>(Data);
		if (AimData->TargetLocation.LocationType == EGameplayAbilityTargetingLocationType::LiteralTransform)
		{
			Direction = AimData->TargetLocation.LiteralTransform.GetTranslation();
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

void UMobaGameplayAbility::OnAimDataTimeout()
{
	FinishAttack(true);
}

void UMobaGameplayAbility::ClearAimWait(const FGameplayAbilitySpecHandle Handle,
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

void UMobaGameplayAbility::StartAttack(const FVector& Direction)
{
	AMobaCharacterBase* Source = Cast<AMobaCharacterBase>(GetAvatarActorFromActorInfo());
	if (!IsActive() || !IsValid(Source) || Source->IsDead())
	{
		FinishAttack(true);
		return;
	}

	AimDirection = Direction;
	FRotator Rotation = Source->GetActorRotation();
	Rotation.Yaw = AimDirection.Rotation().Yaw;
	Source->SetActorRotation(Rotation);

	const bool bAuthority = HasAuthority(&CurrentActivationInfo);
	if (bAuthority)
	{
		Source->ForceNetUpdate();
	}
	if (!AttackMontage)
	{
		OnMontageCompleted();
		return;
	}

	if (bAuthority && HitEventTag.IsValid())
	{
		UAbilityTask_WaitGameplayEvent* HitTask =
			UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, HitEventTag, nullptr, true, true);
		HitTask->EventReceived.AddDynamic(this, &UMobaGameplayAbility::OnHitEvent);
		HitTask->ReadyForActivation();
	}

	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, AttackMontage, 1.0f, NAME_None, true, 1.0f, 0.0f, true);
	MontageTask->OnCompleted.AddDynamic(this, &UMobaGameplayAbility::OnMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &UMobaGameplayAbility::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UMobaGameplayAbility::OnMontageInterrupted);

	// A looping or stalled montage must release the ability without granting a fallback hit.
	const float MontageTimeout = AttackMontage->GetPlayLength() / FMath::Max(AttackMontage->RateScale, 0.01f) + 1.0f;
	Source->GetWorldTimerManager().SetTimer(MontageTimeoutHandle, this, &UMobaGameplayAbility::OnMontageInterrupted,
		MontageTimeout, false);
	MontageTask->ReadyForActivation();
}

void UMobaGameplayAbility::OnHitEvent(FGameplayEventData)
{
	ResolveHitOnce();
}

void UMobaGameplayAbility::OnMontageCompleted()
{
	// Wait for completion so an interruption during blend-out cannot grant a fallback hit.
	ResolveHitOnce();
	FinishAttack(false);
}

void UMobaGameplayAbility::OnMontageInterrupted()
{
	FinishAttack(true);
}

void UMobaGameplayAbility::ResolveHitOnce()
{
	if (!IsActive() || bHitResolved || !HasAuthority(&CurrentActivationInfo))
	{
		return;
	}

	AMobaCharacterBase* Source = Cast<AMobaCharacterBase>(GetAvatarActorFromActorInfo());
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (IsValid(Source) && !Source->IsDead() && IsValid(ASC) && ASC->GetAvatarActor() == Source
		&& !ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun))
	{
		bHitResolved = true;
		ResolveHit(*Source);
	}
}

void UMobaGameplayAbility::FinishAttack(bool bWasCancelled)
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo,
			HasAuthority(&CurrentActivationInfo), bWasCancelled);
	}
}

void UMobaGameplayAbility::ResolveHit(AMobaCharacterBase&)
{
}

FVector UMobaGameplayAbility::GetAttackCenter(const AMobaCharacterBase& SourceCharacter, float ForwardOffset) const
{
	return SourceCharacter.GetActorLocation() + AimDirection * ForwardOffset;
}

void UMobaGameplayAbility::FindPawnOverlaps(const AMobaCharacterBase& SourceCharacter, float ForwardOffset, float Radius,
	TArray<FOverlapResult>& OutOverlaps) const
{
	const FVector Center = GetAttackCenter(SourceCharacter, ForwardOffset);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MobaCombatOverlap), false, &SourceCharacter);
	if (const UWorld* World = SourceCharacter.GetWorld(); World && Radius > 0.0f)
	{
		World->OverlapMultiByChannel(OutOverlaps, Center, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(Radius), QueryParams);
	}
}

float UMobaGameplayAbility::CalculateSkillDamage() const
{
	float AttackDamage = 0.0f;
	if (const UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (const UMobaAttributeSet* AttributeSet = SourceASC->GetSet<UMobaAttributeSet>())
		{
			AttackDamage = AttributeSet->GetAttackDamage();
		}
	}

	return FMath::Max(BaseDamage + AttackDamage * AttackDamageScale, 0.0f);
}

bool UMobaGameplayAbility::ApplyDamageToTarget(AActor* TargetActor, float DamageAmount) const
{
	if (!HasAuthority(&CurrentActivationInfo) || !IsValid(TargetActor) || !IsValid(DamageEffectClass)
		|| !FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f)
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
	if (!IsValid(SourceASC) || !IsValid(TargetASC) || TargetASC->GetAvatarActor() != TargetActor)
	{
		return false;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
	if (!Spec.IsValid())
	{
		return false;
	}

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(Spec, MobaTags::Data_Damage, DamageAmount);
	return SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC).WasSuccessfullyApplied();
}
