#include "AI/MobaNeutralAIController.h"
#include "AI/MobaNeutralCamp.h"
#include "AI/MobaNeutralNodes.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Vision/MobaVision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Framework/MobaGameMode.h"
#include "AbilitySystem/Effects/MobaRecoveryEffect.h"
#include "MobaGameplayTags.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

void AMobaNeutralAIController::OnPossess(APawn* Unit)
{
	Super::OnPossess(Unit);
	auto* C = Cast<AMobaNeutralCreepCharacter>(Unit);
	if (!HasAuthority() || !C)
		return;
	C->Anchor(C->GetActorLocation());
	State = C->bReturningHome                                    ? EState::Returning
	        : C->GetUnitTypeTag() == MobaTags::Unit_Neutral_Crab ? EState::Patrol
	                                                             : EState::Idle;
	PatrolStep = -1;
	LastHeal = LastUpdate = GetWorld()->GetTimeSeconds();
	NextAttack = ResumeAt = 0;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaNeutralAIController::Damaged);
	auto* Tree = C->BehaviorTreeAsset.Get();
	UBlackboardComponent* Board = nullptr;
	if (ensure(Tree && Tree->BlackboardAsset && UseBlackboard(Tree->BlackboardAsset, Board)))
	{
		Board->SetValueAsVector(MobaBB::Home, C->SpawnHome);
		Board->SetValueAsBool(MobaBB::Blocked, true);
		Board->SetValueAsFloat(MobaBB::Patience, C->Patience);
		ensure(RunBehaviorTree(Tree));
	}
}
void AMobaNeutralAIController::OnUnPossess()
{
	if (auto* BT = Cast<UBehaviorTreeComponent>(GetBrainComponent()))
		BT->StopTree(EBTStopMode::Forced);
	StopMovement();
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	Target.Reset();
	Super::OnUnPossess();
}
FVector AMobaNeutralAIController::GetCombatAimDirection(const APawn& Avatar) const
{
	return Target.IsValid() ? (Target->GetActorLocation() - Avatar.GetActorLocation()).GetSafeNormal2D()
	                        : Avatar.GetActorForwardVector();
}
void AMobaNeutralAIController::Damaged(AActor& Victim, AActor* Attacker, float Damage)
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!HasAuthority() || !C || C != &Victim || C->IsDead() || State == EState::Returning ||
	    !IMobaCombatUnitInterface::CanAttack(C, Attacker))
		return;
	if (State != EState::Engaged)
	{
		C->SetPatience(1, true, false);
		LastUpdate = GetWorld()->GetTimeSeconds();
		if (auto* Stats = C->GetAttributeSet())
			C->GetCharacterMovement()->MaxWalkSpeed = Stats->GetMoveSpeed();
	}
	if (Target.Get() != Attacker)
		StopMovement();
	Target = Attacker;
	State = EState::Engaged;
}

bool AMobaNeutralAIController::CanSeePrey(const AMobaNeutralCreepCharacter& Creep) const
{
	auto* Enemy = Target.Get();
	if (!IMobaCombatUnitInterface::CanAcquire(&Creep, Enemy))
		return false;
	// Neutral camps have no team vision bit. Share a bush or require a reveal.
	const auto* Vision = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	const int32 Bush = Vision->BushAt(Enemy->GetActorLocation());
	const auto* Unit = Cast<IAbilitySystemInterface>(Enemy);
	const auto* ASC = Unit ? Unit->GetAbilitySystemComponent() : nullptr;
	return Bush < 0 || Bush == Vision->BushAt(Creep.GetActorLocation()) ||
	       (ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Revealed));
}

void AMobaNeutralAIController::EvaluateCamp()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	auto* Board = GetBlackboardComponent();
	if (!HasAuthority() || !C || !Board)
		return;
	const double Now = GetWorld()->GetTimeSeconds();
	const float Delta = Now - LastUpdate;
	LastUpdate = Now;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(C->GetAbilitySystemComponent());
	if (!ASC || C->IsDead() || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		Board->SetValueAsBool(MobaBB::Blocked, true);
		Board->SetValueAsBool(MobaBB::Returning, false);
		Board->ClearValue(MobaBB::Target);
		Target.Reset();
		StopMovement();
		return;
	}
	const bool Visible = State == EState::Engaged && CanSeePrey(*C);
	const float Distance = FVector::Dist2D(C->GetActorLocation(), C->SpawnHome);
	const float HardLimit = 1.4f * C->LeashRadius;
	if (State == EState::Engaged)
	{
		const bool Outside = !Visible || Distance > C->LeashRadius ||
		                     FVector::Dist2D(Target->GetActorLocation(), C->SpawnHome) > C->LeashRadius + 80.f;
		const float Rate = !Visible || Distance > HardLimit ? -.75f : Outside ? -.38f : .18f;
		const float Value = C->Patience + Delta * Rate;
		if (Value <= 0)
		{
			State = EState::Returning;
			LastHeal = Now;
			Target.Reset();
			StopMovement();
			C->SetPatience(0, true, true);
			ASC->CancelAllAbilities();
			ASC->RemoveActiveEffectsWithGrantedTags(MobaTags::MovementImpairments());
		}
		else
			C->SetPatience(Value, true, false);
	}
	const auto* Ability = ASC->GetAbilityByInputTag(MobaTags::Ability_Attack_Basic);
	AttackRange = Ability ? Ability->GetCastRange() : 0.f;
	const bool InRange =
	    Visible && Target.IsValid() && IMobaCombatUnitInterface::EdgeDistance(*C, *Target) <= AttackRange;
	const bool Lost = State == EState::Engaged && (!Visible || (Distance >= HardLimit && !InRange));
	Board->SetValueAsBool(MobaBB::Returning, C->bReturningHome);
	Board->SetValueAsFloat(MobaBB::Patience, C->Patience);
	Board->SetValueAsBool(MobaBB::Blocked, Lost || C->IsMoveCommandBlocked());
	Board->SetValueAsBool(MobaBB::InRange, InRange);
	Board->SetValueAsObject(MobaBB::Target, Visible ? Target.Get() : nullptr);
}

void AMobaNeutralAIController::NeutralReturnHome()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!C || State != EState::Returning || C->IsDead() || !C->GetAttributeSet())
		return;
	auto* ASC = C->GetAbilitySystemComponent();
	const auto* Stats = C->GetAttributeSet();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool AtHome = FVector::Dist2D(C->GetActorLocation(), C->SpawnHome) <= 65.;
	const float Factor = AtHome ? 1.f : .35f * (Now - LastHeal);
	LastHeal = Now;
	UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(), Stats->GetMaxHealth() * Factor,
	                             Stats->GetMaxMana() * Factor);
	if (AtHome)
	{
		StopMovement();
		C->GetCharacterMovement()->MaxWalkSpeed = Stats->GetMoveSpeed();
		State = C->GetUnitTypeTag() == MobaTags::Unit_Neutral_Crab ? EState::Patrol : EState::Idle;
		ResumeAt = Now + .65;
		C->SetPatience(1, false, false);
		GetBlackboardComponent()->SetValueAsBool(MobaBB::Returning, false);
		GetBlackboardComponent()->SetValueAsFloat(MobaBB::Patience, 1);
		return;
	}
	C->GetCharacterMovement()->MaxWalkSpeed = FMath::Max(380.f, Stats->GetMoveSpeed()) * 1.35f;
	if (GetMoveStatus() == EPathFollowingStatus::Idle)
		MoveToLocation(C->SpawnHome, 40.f, false, true, true, false, nullptr, true);
}

void AMobaNeutralAIController::NeutralAttack()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!C || C->IsMoveCommandBlocked() || !CanSeePrey(*C))
		return;
	StopMovement();
	C->SetActorRotation(GetCombatAimDirection(*C).Rotation());
	auto* ASC = Cast<UMobaAbilitySystemComponent>(C->GetAbilitySystemComponent());
	const double Now = GetWorld()->GetTimeSeconds();
	if (ASC && Now >= NextAttack && IMobaCombatUnitInterface::EdgeDistance(*C, *Target) <= AttackRange &&
	    ASC->TryActivateAbilityByInputTag(MobaTags::Ability_Attack_Basic))
	{
		C->PlayAttack();
		NextAttack = Now + 1.25;
	}
}

void AMobaNeutralAIController::ChaseTarget()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!C || C->IsMoveCommandBlocked() || !CanSeePrey(*C))
		return;
	const FVector Offset = Target->GetActorLocation() - C->SpawnHome;
	const float Limit = C->LeashRadius * 1.4f;
	if (Offset.Size2D() > Limit)
	{
		const FVector Edge = C->SpawnHome + Offset.GetSafeNormal2D() * Limit;
		MoveToLocation(Edge, 15.f, false, true, true, false, nullptr, true);
	}
	else
		MoveToActor(Target.Get(), FMath::Max(10.f, AttackRange - 45.f), false, true, true, nullptr, true);
}

void AMobaNeutralAIController::PatrolOrIdle()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!C || State != EState::Patrol || C->IsMoveCommandBlocked() || GetWorld()->GetTimeSeconds() < ResumeAt)
		return;
	C->GetCharacterMovement()->MaxWalkSpeed = 205.f;
	const FVector Point = C->SpawnHome + FVector(.3, .94, 0) * (PatrolStep * C->LeashRadius * .93f);
	GetBlackboardComponent()->SetValueAsVector(MobaBB::Patrol, Point);
	if (FVector::Dist2D(C->GetActorLocation(), Point) < 55.)
	{
		PatrolStep *= -1;
		StopMovement();
	}
	else if (GetMoveStatus() == EPathFollowingStatus::Idle)
		MoveToLocation(Point, 30.f, false, true, true, false, nullptr, true);
}
