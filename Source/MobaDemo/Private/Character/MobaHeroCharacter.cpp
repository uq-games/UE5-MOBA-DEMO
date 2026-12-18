#include "Character/MobaHeroCharacter.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Combat/MobaCollision.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Net/UnrealNetwork.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Presentation/MobaDamageNumber.h"
#include "Framework/MobaPlayerController.h"
#include "Vision/MobaVision.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"

AMobaHeroCharacter::AMobaHeroCharacter()
{
	SetReplicateMovement(true);
	UnitTypeTag = MobaTags::Unit_Hero;
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	}
}

void AMobaHeroCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	AMobaPlayerState* MobaPlayerState = GetPlayerState<AMobaPlayerState>();
	AttachAbilitySystem(MobaPlayerState);
	if (IsValid(MobaPlayerState))
	{
		const auto* Match = GetWorld()->GetGameState<AMobaGameState>();
		const auto* Def = Match ? Match->Hero(MobaPlayerState->SelectedHeroId) : nullptr;
		MobaPlayerState->InitializeDefaultAttributes(Def ? Def->DefaultAttributesEffect : DefaultAttributesEffect,
		                                             this);
		MobaPlayerState->InitializeStartupAbilities(Def ? Def->StartupAbilities : StartupAbilities, this);
		if (Match && Match->MatchResult.Phase == EMobaMatchPhase::Ended && AbilitySystemComponent.IsValid() &&
		    !AbilitySystemComponent->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
			AbilitySystemComponent->AddLooseGameplayTag(MobaTags::State_Match_Ended, 1,
			                                            EGameplayTagReplicationState::TagOnly);
	}
}

void AMobaHeroCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	AttachAbilitySystem(GetPlayerState<AMobaPlayerState>());
}

void AMobaHeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreAnimationRate();
	GetWorldTimerManager().ClearTimer(StageExpiry);
	FinishMeshEase();
	StopKinetic();
	if (HasAuthority() && AbilitySystemComponent.IsValid() && AbilitySystemComponent->GetAvatarActor() == this)
	{
		FGameplayTagContainer Recovery(MobaTags::Ability_Utility_Recovery);
		AbilitySystemComponent->CancelAbilities(&Recovery);
	}
	DetachAbilitySystem();
	Super::EndPlay(EndPlayReason);
}

FGameplayTag AMobaHeroCharacter::GetTeamTag() const
{
	const AMobaPlayerState* MobaPlayerState = GetPlayerState<AMobaPlayerState>();
	return IsValid(MobaPlayerState) ? MobaPlayerState->GetTeamTag() : FGameplayTag();
}

void AMobaHeroCharacter::AttachAbilitySystem(AMobaPlayerState* MobaPlayerState)
{
	UMobaAbilitySystemComponent* ASC =
	    IsValid(MobaPlayerState) ? Cast<UMobaAbilitySystemComponent>(MobaPlayerState->GetAbilitySystemComponent())
		                         : nullptr;
	if (!IsValid(ASC))
	{
		// Unpossessing can replicate a null PlayerState while the old avatar still needs its attributes.
		return;
	}
	const bool bNewAvatar = AbilitySystemComponent.Get() != ASC || ASC->GetAvatarActor() != this;
	if (AbilitySystemComponent.Get() != ASC)
	{
		DetachAbilitySystem();
	}

	AbilitySystemComponent = ASC;
	AttributeSet = MobaPlayerState->GetAttributeSet();
	ASC->InitAbilityActorInfo(MobaPlayerState, this);
	if (bNewAvatar && GetNetMode() != NM_DedicatedServer && WeaponCue.IsValid())
		ASC->InvokeGameplayCueEvent(WeaponCue, EGameplayCueEvent::WhileActive, ASC->MakeEffectContext());
	BindCombatStateCallbacks();
	BindAttributeCallbacks();
	RefreshMovementSpeed();
	BindHealthBarWidget();
}

void AMobaHeroCharacter::DetachAbilitySystem()
{
	Playback.Reset();
	UnbindCombatStateCallbacks();
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (ASC && ASC->GetAvatarActor() == this && GetNetMode() != NM_DedicatedServer && WeaponCue.IsValid())
		ASC->InvokeGameplayCueEvent(WeaponCue, EGameplayCueEvent::Removed, ASC->MakeEffectContext());
	if (ASC && MoveSpeedChangedDelegateHandle.IsValid())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute())
		    .Remove(MoveSpeedChangedDelegateHandle);
	}
	if (ASC)
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetHealthAttribute()).Remove(HealthChanged);
		ASC->AbilityCommittedCallbacks.Remove(CastCommitted);
	}
	HealthChanged.Reset();
	CastCommitted.Reset();
	MoveSpeedChangedDelegateHandle.Reset();
	AbilitySystemComponent.Reset();
	AttributeSet.Reset();
}

void AMobaHeroCharacter::BindAttributeCallbacks()
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!ASC || !AttributeSet.IsValid() || MoveSpeedChangedDelegateHandle.IsValid())
	{
		return;
	}

	if (GetNetMode() != NM_DedicatedServer)
		HealthChanged = ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetHealthAttribute())
		                    .AddUObject(this, &AMobaHeroCharacter::HealthFeedback);
	if (HasAuthority())
		CastCommitted = ASC->AbilityCommittedCallbacks.AddUObject(this, &AMobaHeroCharacter::CastFeedback);
	MoveSpeedChangedDelegateHandle =
	    ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute())
	        .AddUObject(this, &AMobaHeroCharacter::OnMoveSpeedChanged);
}

void AMobaHeroCharacter::OnMoveSpeedChanged(const FOnAttributeChangeData&)
{
	RefreshMovementSpeed();
}

void AMobaHeroCharacter::RefreshMovementSpeed()
{
	const UMobaAttributeSet* Attributes = AttributeSet.Get();
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!Attributes || !MoveComp)
	{
		return;
	}

	const float MoveSpeed = Attributes->GetMoveSpeed();
	if (MoveSpeed > 0.0f)
	{
		MoveComp->MaxWalkSpeed = MoveSpeed;
	}
}

void AMobaHeroCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaHeroCharacter, PendingHealAmount);
	DOREPLIFETIME(AMobaHeroCharacter, MotionStage);
	DOREPLIFETIME_CONDITION(AMobaHeroCharacter, RecoveryClip, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AMobaHeroCharacter, ComboIndex, COND_OwnerOnly);
}

void AMobaHeroCharacter::SetPendingHealAmount(float Amount)
{
	if (!HasAuthority() || !FMath::IsFinite(Amount) || FMath::IsNearlyEqual(PendingHealAmount, Amount))
		return;
	PendingHealAmount = FMath::Max(0.f, Amount);
	OnRep_PendingHeal();
	ForceNetUpdate();
	// Health itself travels on the owning PlayerState. Schedule both channels together.
	if (APlayerState* PS = GetPlayerState())
		PS->ForceNetUpdate();
}

void AMobaHeroCharacter::OnRep_PendingHeal()
{
	OnPendingHealChanged.Broadcast();
}

// Multi-stage actions can outlive the predicting client's first montage task.
// Replicate their current section even to the owner and to newly relevant clients.
void AMobaHeroCharacter::Stage(UAnimMontage* Clip, const FPredictionKey& Activation)
{
	if (!HasAuthority())
		return;
	// Only loops persist until a gameplay transition. Expire one-shots so re-entering
	// vision cannot replay a stale finisher and a later identical attack replicates.
	GetWorldTimerManager().ClearTimer(StageExpiry);
	if (Clip && (Clip->CompositeSections.IsEmpty() || Clip->CompositeSections.Last().NextSectionName.IsNone()))
	{
		GetWorldTimerManager().SetTimer(StageExpiry,
		                                FTimerDelegate::CreateWeakLambda(this, [this]() { Stage(nullptr); }),
		                                Clip->GetPlayLength(), false);
	}
	const FMobaMontageStage Previous = MotionStage;
	MotionStage.Clip = Clip;
	MotionStage.Activation = Activation;
	++MotionStage.Sequence;
	OnRep_Stage(Previous);
	ForceNetUpdate();
}

void AMobaHeroCharacter::OnRep_Stage(const FMobaMontageStage& Previous)
{
	if (auto* Anim = GetMesh()->GetAnimInstance(); Anim && (!MotionStage.Clip || !IsDead()))
		Playback.Apply(*Anim, MotionStage, Previous.Clip, !HasAuthority() && IsLocallyControlled());
}

void AMobaHeroCharacter::PredictStage(UAnimMontage* Clip, const FPredictionKey& Activation)
{
	if (auto* Anim = GetMesh()->GetAnimInstance(); Anim && !HasAuthority() && IsLocallyControlled())
		Playback.Predict(*Anim, Clip, Activation);
}

void AMobaHeroCharacter::CancelPredictedStage(const FPredictionKey& Activation)
{
	if (auto* Anim = GetMesh()->GetAnimInstance(); Anim && !HasAuthority() && IsLocallyControlled())
		Playback.Cancel(*Anim, Activation);
}

int32 AMobaHeroCharacter::TakeComboIndex(int32 Count)
{
	if (Count <= 0)
		return INDEX_NONE;
	const int32 Index = ComboIndex % Count;
	ComboIndex = (Index + 1) % Count;
	return Index;
}

void AMobaHeroCharacter::StartKineticDash(FVector StartLoc, FVector TargetLoc, float DurationSeconds,
                                          TFunction<void()> OnComplete, TFunction<void()> OnInterrupted)
{
	StartKineticArcLeap(StartLoc, TargetLoc, DurationSeconds, 0, MoveTemp(OnComplete), MoveTemp(OnInterrupted));
}
void AMobaHeroCharacter::StartKineticArcLeap(FVector StartLoc, FVector TargetLoc, float DurationSeconds,
                                             float ApexHeight, TFunction<void()> OnLanded,
                                             TFunction<void()> OnInterrupted)
{
	if (!HasAuthority())
		return;
	if (MovingBySkill() || TargetLoc.ContainsNaN() || DurationSeconds <= 0)
	{
		if (OnInterrupted)
			OnInterrupted();
		return;
	}
	MotionStart = StartLoc;
	MotionTarget = TargetLoc;
	MotionTime = GetWorld()->GetTimeSeconds();
	MotionDuration = DurationSeconds;
	MotionHeight = ApexHeight;
	Arrived = MoveTemp(OnLanded);
	Interrupted = MoveTemp(OnInterrupted);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	ForceNetUpdate();
	MovementFrame = GetWorldTimerManager().SetTimerForNextTick(this, &AMobaHeroCharacter::AdvanceKinetic);
}
void AMobaHeroCharacter::AdvanceKinetic()
{
	if (!MovingBySkill())
		return;
	auto* ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || ASC->GetAvatarActor() != this || IsDead() ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended) ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun) ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Root) ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Airborne))
	{
		FinishKinetic(false);
		return;
	}
	const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - MotionTime) / MotionDuration, 0.f, 1.f);
	FVector Next = FMath::Lerp(MotionStart, MotionTarget, FMath::InterpEaseOut(0.f, 1.f, Alpha, 1.8f));
	Next.Z += MotionHeight * FMath::Sin(Alpha * PI);
	FHitResult Hit;
	const auto* Body = GetCapsuleComponent();
	const auto Shape = FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius(), Body->GetScaledCapsuleHalfHeight() - 2.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(KineticArc), false, this);
	const FVector Current = GetActorLocation();
	GetWorld()->SweepSingleByObjectType(Hit, Current, Next, FQuat::Identity,
	                                    MobaCollision::TerrainAndStructureObjects(), Shape, Query);
	SetActorLocation(Hit.bBlockingHit ? FMath::Lerp(Current, Next, FMath::Max(0.f, Hit.Time - .01f)) : Next, false);
	// Character movement already replicates the intermediate steps. Only expedite the transitions.
	if (Hit.bBlockingHit || Alpha >= 1)
	{
		FinishKinetic(!Hit.bBlockingHit);
		return;
	}
	MovementFrame = GetWorldTimerManager().SetTimerForNextTick(this, &AMobaHeroCharacter::AdvanceKinetic);
}
void AMobaHeroCharacter::StopKinetic(bool bArrived)
{
	if (!MovingBySkill())
		return;
	GetWorldTimerManager().ClearTimer(MovementFrame);
	MotionDuration = 0;
	ForceNetUpdate();
	Arrived = nullptr;
	Interrupted = nullptr;
	auto* Move = GetCharacterMovement();
	if (Move->MovementMode == MOVE_Flying && !IsDead())
	{
		// End the swept arc on its actual floor. Preserve gravity on an interrupted jump.
		FFindFloorResult Floor;
		Move->FindFloor(GetActorLocation(), Floor, false);
		const bool bSupported = Floor.IsWalkableFloor() && Floor.GetDistanceToFloor() <= 18.f;
		Move->SetMovementMode(bArrived || bSupported ? MOVE_Walking : MOVE_Falling);
		UE_LOG(LogTemp, Verbose, TEXT("P16 kinetic arrival=%d supported=%d floor=%.2f walking=%d"),
		       bArrived, bSupported, Floor.GetDistanceToFloor(), Move->IsMovingOnGround());
	}
}
void AMobaHeroCharacter::FinishKinetic(bool Success)
{
	auto Callback = Success ? MoveTemp(Arrived) : MoveTemp(Interrupted);
	StopKinetic(Success);
	if (Callback)
		Callback();
}

void AMobaHeroCharacter::HealthFeedback(const FOnAttributeChangeData& Data)
{
	const float Amount = Data.NewValue - Data.OldValue;
	if (Amount < 1 || Data.OldValue <= 0 || IsDead() || !RecoveryNumber || IsHidden() ||
	    GetNetMode() == NM_DedicatedServer)
		return;
	if (auto* Number = GetWorld()->SpawnActor<AMobaDamageNumber>(
	        RecoveryNumber, GetActorLocation() + FVector(0, 0, 110), FRotator::ZeroRotator))
		Number->ShowDamage(Amount, EMobaNumberStyle::Healing);
}
void AMobaHeroCharacter::CastFeedback(UGameplayAbility* Ability)
{
	auto* Skill = Cast<UMobaGameplayAbility>(Ability);
	if (!HasAuthority() || !Skill || Skill->CastSound().IsNull())
		return;
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* PC = Cast<AMobaPlayerController>(It->Get());
		if (PC && PC->GetPawn() != this && UMobaVisionSubsystem::CanSee(PC->GetPawn(), this))
			PC->Client_PlayFeedback(Skill->CastSound().ToSoftObjectPath(), GetActorLocation());
	}
}

void AMobaHeroCharacter::PlayLocalHitStop(float Duration, float SlowRate)
{
	if (GetNetMode()==NM_DedicatedServer || !GetMesh() || IsDead()) return;
	if (!HitStopTimer.IsValid()) SavedAnimRate=GetMesh()->GlobalAnimRateScale;
	GetMesh()->GlobalAnimRateScale=SavedAnimRate*SlowRate;
	GetWorldTimerManager().SetTimer(HitStopTimer,this,&AMobaHeroCharacter::RestoreAnimationRate,Duration,false);
}
void AMobaHeroCharacter::RestoreAnimationRate()
{
	if (!HitStopTimer.IsValid()) return;
	GetWorldTimerManager().ClearTimer(HitStopTimer);
	if (GetMesh()) GetMesh()->GlobalAnimRateScale=SavedAnimRate;
}
void AMobaHeroCharacter::SetRecoveryClip(UAnimMontage* Clip)
{
	if (!HasAuthority() || RecoveryClip==Clip) return;
	RecoveryClip=Clip;
	ForceNetUpdate();
}
void AMobaHeroCharacter::CancelRecovery()
{
	if (!RecoveryClip || IsDead() || IsHardMovementBlocked()) return;
	if (auto* Anim=GetMesh()->GetAnimInstance(); Anim && Anim->Montage_IsPlaying(RecoveryClip))
		Anim->Montage_Stop(.14f, RecoveryClip);
	if (HasAuthority()) SetRecoveryClip(nullptr);
}

void AMobaHeroCharacter::FinishMeshEase()
{
	if (GetWorldTimerManager().IsTimerActive(EaseTimer))
	{
		GetWorldTimerManager().ClearTimer(EaseTimer);
		GetMesh()->SetRelativeLocation(EaseBase);
		GetMesh()->ForceClothNextUpdateTeleportAndReset();
	}
}

void AMobaHeroCharacter::EaseMeshHome(FVector Base)
{
	if (GetNetMode() == NM_DedicatedServer)
		return;
	EaseBase = Base;
	const FVector From = GetMesh()->GetRelativeLocation();
	const double Start = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(EaseTimer, FTimerDelegate::CreateWeakLambda(this, [this, From, Start]()
	{
		const float T = (GetWorld()->GetTimeSeconds() - Start) / .19f;
		if (T >= 1 || IsDead())
			FinishMeshEase();
		else
			GetMesh()->SetRelativeLocation(FMath::Lerp(From, EaseBase, FMath::SmoothStep(0.f, 1.f, T)));
	}), .016f, true);
}
