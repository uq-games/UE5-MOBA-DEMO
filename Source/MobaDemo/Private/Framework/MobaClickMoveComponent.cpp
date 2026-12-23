#include "Framework/MobaClickMoveComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Framework/MobaLocalTargeting.h"
#include "Character/MobaHeroCharacter.h"
#include "Engine/World.h"
#include "Framework/MobaPlayerController.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaMoveFeedback.h"
#include "Vision/MobaVision.h"

UMobaClickMoveComponent::UMobaClickMoveComponent()
{
	BasicAttackInputTag = MobaTags::Ability_Attack_Basic;
}

void UMobaClickMoveComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetController().IsLocalController() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FTimerManagerTimerParameters Poll;
	Poll.bLoop = Poll.bMaxOncePerFrame = true;
	GetWorld()->GetTimerManager().SetTimer(IdleTimer, this, &UMobaClickMoveComponent::ConsiderIdleAttack, .08f, Poll);
	if (!MoveFeedbackClass)
		return;
	FActorSpawnParameters Spawn;
	Spawn.Owner = GetOwner();
	Spawn.ObjectFlags |= RF_Transient;
	MoveFeedback =
	    GetWorld()->SpawnActor<AMobaMoveFeedback>(MoveFeedbackClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
}

void UMobaClickMoveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ChaseTimer);
		World->GetTimerManager().ClearTimer(IdleTimer);
	}
	if (IsValid(MoveFeedback))
	{
		MoveFeedback->Destroy();
	}
	MoveFeedback = nullptr;
	Super::EndPlay(EndPlayReason);
}

AMobaPlayerController& UMobaClickMoveComponent::GetController() const
{
	return *CastChecked<AMobaPlayerController>(GetOwner());
}

AActor* UMobaClickMoveComponent::GetAimTarget() const
{
	return CombatAimTarget.Get();
}

void UMobaClickMoveComponent::UpdateMovement(float DeltaTime)
{
	if (ChaseTimer.IsValid() && !IsChaseTargetValid())
	{
		CancelChase();
	}
	FollowCachedPath(DeltaTime);
}

void UMobaClickMoveComponent::StopAutoMove()
{
	if (APawn* ControlledPawn = PathPawn.Get(); ControlledPawn && ControlledPawn == GetController().GetPawn())
	{
		ControlledPawn->ConsumeMovementInputVector();
	}
	CachedPathPoints.Reset();
	LastProjectedMoveGoal.Reset();
	MoveDirection = FVector::ZeroVector;
	PathPawn.Reset();
	CurrentPathIndex = INDEX_NONE;
	if (IsValid(MoveFeedback))
	{
		MoveFeedback->ClearDestination();
	}
}

void UMobaClickMoveComponent::OnMoveStarted()
{
	AttackMovePawn.Reset();
	UE_LOG(LogTemp, Verbose, TEXT("Move pressed allowed=%d"), CanIssueMoveCommand());
	CancelChase();
	AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	FHitResult Hit;
	if (Hero && GetController().TraceCombatCursor(*Hero, Hit))
	{
		AActor* Enemy = Hit.GetActor();
		if (MobaLocalTargeting::CanSelect(*Hero, Enemy))
		{
			if (!CanIssueMoveCommand())
			{
				bSuppressContinuousMove = true;
				return;
			}
			UE_LOG(LogTemp, Verbose, TEXT("Move command acquired %s"), *GetNameSafe(Enemy));
			StopAutoMove();
			OnMoveEnded();
			bSuppressContinuousMove = true;
			ChasePawn = Hero;
			ChaseTarget = Enemy;
			FTimerManagerTimerParameters Poll;
			Poll.bLoop = Poll.bMaxOncePerFrame = true;
			GetWorld()->GetTimerManager().SetTimer(ChaseTimer, this, &UMobaClickMoveComponent::UpdateChase,
			                                       ChaseUpdateInterval, Poll);
			UpdateChase();
			return;
		}
	}

	GetController().InterruptIdleAttack();
	bMoveInputHeld = true;
	bSuppressContinuousMove = false;
	IssueMoveToCursor(true);
}

void UMobaClickMoveComponent::OnMoveTriggered()
{
	if (bMoveInputHeld && !bSuppressContinuousMove)
	{
		IssueMoveToCursor(false);
	}
}

void UMobaClickMoveComponent::OnMoveEnded()
{
	bMoveInputHeld = false;
	if (IsValid(MoveFeedback))
	{
		MoveFeedback->ClearCursorPreview();
	}
}

void UMobaClickMoveComponent::StartAttackMove()
{
	auto* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	FVector Point;
	if (!GetController().IsLocalController() || !Hero || Hero->IsHardMovementBlocked() ||
	    !ResolveGround(Point))
		return;
	CancelMoveCommand();
	AttackMovePawn = Hero;
	AttackMoveGoal = Point;
	bWaitingForTarget = true;
	ConsiderIdleAttack();
}

void UMobaClickMoveComponent::CancelMoveCommand()
{
	AttackMovePawn.Reset();
	bWaitingForTarget = false;
	bSuppressContinuousMove = true;
	CancelChase();
	StopAutoMove();
	OnMoveEnded();
}

void UMobaClickMoveComponent::ResetCommands()
{
	CancelMoveCommand();
	CombatAimTarget.Reset();
	bIdleAttackActive = false;
	LastRepathTime = -1.f;
}

bool UMobaClickMoveComponent::IsChaseTargetValid() const
{
	const AMobaCharacterBase* Hero = Cast<AMobaCharacterBase>(ChasePawn.Get());
	const AActor* Enemy = ChaseTarget.Get();
	return Hero && Hero == GetController().GetPawn() && !Hero->IsDead() &&
	       MobaLocalTargeting::CanSelect(*Hero, Enemy);
}

void UMobaClickMoveComponent::CancelChase()
{
	if (ChaseTimer.IsValid())
	{
		if (auto* World = GetWorld())
			World->GetTimerManager().ClearTimer(ChaseTimer);
		ChaseTimer.Invalidate();
		StopAutoMove();
	}
	ChaseTarget.Reset();
	ChasePawn.Reset();
}

void UMobaClickMoveComponent::UpdateChase()
{
	if (!IsChaseTargetValid())
	{
		CancelChase();
		return;
	}
	if (!CanIssueMoveCommand())
	{
		StopAutoMove();
		return;
	}

	AMobaHeroCharacter* Hero = CastChecked<AMobaHeroCharacter>(ChasePawn.Get());
	const AActor* Enemy = ChaseTarget.Get();
	UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	const auto* BasicAttack =
	    ASC && ASC->GetAvatarActor() == Hero ? ASC->GetAbilityByInputTag(BasicAttackInputTag) : nullptr;
	const float Range = BasicAttack ? BasicAttack->GetCastRangeFor(*ASC) : 0.f;
	if (Range <= 0.f)
	{
		CancelChase();
		return;
	}
	if (IMobaCombatUnitInterface::EdgeDistance(*Hero, *Enemy) <= Range)
	{
		StopAutoMove();
		// The click authorizes one attack. GAS reads this direction synchronously
		// during local activation.
		TGuardValue<TWeakObjectPtr<AActor>> AimGuard(CombatAimTarget, ChaseTarget);
		if (ASC->TryActivateAbilityByInputTag(BasicAttackInputTag))
		{
			CancelMoveCommand();
		}
		return;
	}

	const float Radius = CastChecked<IMobaCombatUnitInterface>(Enemy)->GetCombatRadius();
	const float StandOff = FMath::Max(0.f, Range - PathAcceptanceRadius - 20.f);
	const FVector Approach = (Hero->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
	FVector Goal = Enemy->GetActorLocation() + Approach * (Radius + StandOff);
	Goal.Z = Hero->GetNavAgentLocation().Z;
	UpdatePathToLocation(*Hero, Goal, false);
}

void UMobaClickMoveComponent::UpdateMoveCursorPreview()
{
	if (!IsValid(MoveFeedback) || !bMoveInputHeld || bSuppressContinuousMove)
	{
		return;
	}

	// Use the current camera even on frames where the move command keeps its
	// cached path.
	FVector Point;
	if (CanIssueMoveCommand() && ResolveGround(Point))
	{
		MoveFeedback->ShowCursorPreview(Point, FVector::UpVector);
	}
	else
	{
		MoveFeedback->ClearCursorPreview();
	}
}

bool UMobaClickMoveComponent::CanIssueMoveCommand() const
{
	const AMobaHeroCharacter* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	return IsValid(Hero) && !Hero->IsMoveCommandBlocked();
}

void UMobaClickMoveComponent::MoveFromPeek(FVector Fallback)
{
	if (!GetController().IsLocalController() || !CanIssueMoveCommand())
		return;
	CancelMoveCommand();
	APawn* Pawn = GetController().GetPawn();
	FVector Point;
	// A pointer captured by Slate can be outside the viewport. Prefer the same
	// ground ray as an ordinary right click, then use the point being inspected.
	if (!ResolveGround(Point))
		Point = Fallback;
	UpdatePathToLocation(*Pawn, Point, true);
	if (!LastProjectedMoveGoal.IsSet() && !Point.Equals(Fallback))
		UpdatePathToLocation(*Pawn, Fallback, true);
}

bool UMobaClickMoveComponent::YieldToManualInput()
{
	if (!bIdleAttackActive)
		return false;
	bIdleAttackActive = false;
	auto* Hero = Cast<AMobaHeroCharacter>(GetController().GetPawn());
	auto* ASC = Hero ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!ASC || ASC->GetAvatarActor() != Hero || Hero->MovingBySkill())
		return false;
	if (Hero->IsInRecovery())
	{
		Hero->CancelRecovery();
		// The server must release its montage too before it validates the next cast.
		return true;
	}
	if (auto* Basic = Cast<UMobaTargetedMontageAbility>(ASC->ActiveInput(BasicAttackInputTag));
	    Basic && Basic->CanRetreatBeforeContact())
	{
		Basic->K2_CancelAbility();
		return true;
	}
	return false;
}

bool UMobaClickMoveComponent::ManualStrike()
{
	return TryBasicAttack(true);
}

void UMobaClickMoveComponent::ConsiderIdleAttack()
{
	TryBasicAttack(false);
}

void UMobaClickMoveComponent::ResumeAttackMove(AMobaCharacterBase& Hero)
{
	// The A order outlives its current path. Repath once on losing a target or entering brush.
	if (AttackMovePawn.Get() != &Hero || (!bWaitingForTarget && PathPawn.IsValid()) || !CanIssueMoveCommand())
		return;
	bWaitingForTarget = false;
	UpdatePathToLocation(Hero, AttackMoveGoal, true);
	if (!PathPawn.IsValid())
		AttackMovePawn.Reset();
}

bool UMobaClickMoveComponent::TryBasicAttack(bool bManualStrike)
{
	using namespace MobaTags;
	auto& PC = GetController();
	auto* Hero = Cast<AMobaHeroCharacter>(PC.GetPawn());
	auto* ASC = IsValid(Hero) ? Cast<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent()) : nullptr;
	if (!ASC || ASC->GetAvatarActor() != Hero || !Hero->IsLocallyControlled() || !PC.IsLocalController() ||
	    !Hero->IsTargetableForCombat())
	{
		bIdleAttackActive = false;
		AttackMovePawn.Reset();
		return false;
	}

	const bool bAdvancing = AttackMovePawn.Get() == Hero;
	if (bIdleAttackActive && !ASC->ActiveInput(BasicAttackInputTag))
		bIdleAttackActive = false;
	if (bIdleAttackActive || Hero->IsHardMovementBlocked() || Hero->MovingBySkill() || ChaseTimer.IsValid() ||
	    bMoveInputHeld || ASC->HasMatchingGameplayTag(State_Ability_Recalling) ||
	    ASC->HasMatchingGameplayTag(State_Combat_Casting))
		return false;
	if (!bManualStrike)
	{
		if (PC.HasSkillPreview() || PC.HasBufferedInput())
			return false;
		if (!bAdvancing && (!bAutoAttack || ASC->WaitingForFollowUp() || PathPawn.IsValid() ||
		                    Hero->GetVelocity().SizeSquared2D() > FMath::Square(85.f)))
			return false;
	}

	const auto* Vision = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	const auto* Attack = ASC->GetAbilityByInputTag(BasicAttackInputTag);
	if (!Attack || !Vision)
		return false;
	for (const auto& Spec : ASC->GetActivatableAbilities())
		if (Spec.IsActive())
			return false;

	if (!bManualStrike && (ASC->HasMatchingGameplayTag(State_InBush) || Vision->BushAt(Hero->GetActorLocation()) >= 0))
	{
		ResumeAttackMove(*Hero);
		return false;
	}

	AActor* Best = MobaLocalTargeting::Prioritize(*Hero, *Vision, Attack->GetCastRangeFor(*ASC));
	if (!Best)
	{
		ResumeAttackMove(*Hero);
		return false;
	}
	if (bManualStrike)
		CancelMoveCommand();
	else if (bAdvancing && !bWaitingForTarget)
	{
		StopAutoMove();
		bWaitingForTarget = true;
	}
	if (!ASC->CanActivateAbilityByInputTag(BasicAttackInputTag))
		return false;
	TGuardValue<TWeakObjectPtr<AActor>> Aim(CombatAimTarget, TWeakObjectPtr<AActor>(Best));
	bIdleAttackActive = ASC->TryActivateAbilityByInputTag(BasicAttackInputTag);
	return bIdleAttackActive;
}
