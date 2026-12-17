#include "AI/MobaNeutralCamp.h"
#include "AI/MobaNeutralNodes.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Net/UnrealNetwork.h"
#include "Vision/MobaVision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "Economy/MobaRecovery.h"
#include "MobaGameplayTags.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"

UMobaNeutralBuff::UMobaNeutralBuff()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(45.f));
	GameplayCues.Emplace(MobaTags::GameplayCue_Buff_Neutral, 1.f, 1.f);
}
AMobaGCN_Neutral::AMobaGCN_Neutral(const FObjectInitializer& Init) : Super(Init)
{
	bAutoDestroyOnRemove = true;
	Aura = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("Aura"));
	Aura->SetAutoActivate(false);
	SetRootComponent(Aura);
}
bool AMobaGCN_Neutral::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	if (!IsValid(Target) || GetNetMode() == NM_DedicatedServer)
		return false;
	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Aura->Activate(true);
	return true;
}
bool AMobaGCN_Neutral::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	Aura->Deactivate();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	return true;
}
AMobaNeutralCreepCharacter::AMobaNeutralCreepCharacter()
{
	Vision->VisionRadius = 0.f;
	TeamTag = MobaTags::Team_Neutral;
	UnitTypeTag = MobaTags::Unit_Neutral_Crab;
	AIControllerClass = AMobaNeutralAIController::StaticClass();
}
void AMobaNeutralCreepCharacter::Anchor(FVector Location)
{
	if (HasAuthority() && !bAnchored)
	{
		SpawnHome = Location;
		bAnchored = true;
	}
}
void AMobaNeutralCreepCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaNeutralCreepCharacter, Patience);
	DOREPLIFETIME(AMobaNeutralCreepCharacter, bShowPatience);
	DOREPLIFETIME(AMobaNeutralCreepCharacter, bReturningHome);
}
void AMobaNeutralCreepCharacter::OnRep_Patience()
{
	OnPatienceChanged.Broadcast();
}
void AMobaNeutralCreepCharacter::SetPatience(float Value, bool bVisible, bool bReturning)
{
	if (!HasAuthority())
		return;
	Value = FMath::Clamp(Value, 0.f, 1.f);
	if (Patience == Value && bVisible == bShowPatience && bReturning == bReturningHome)
		return;
	Patience = Value;
	bShowPatience = bVisible;
	bReturningHome = bReturning;
	ForceNetUpdate();
	if (GetNetMode() != NM_DedicatedServer)
		OnRep_Patience();
}
void AMobaNeutralAIController::OnPossess(APawn* Unit)
{
	Super::OnPossess(Unit);
	auto* C = Cast<AMobaNeutralCreepCharacter>(Unit);
	if (!HasAuthority() || !C)
		return;
	C->Anchor(C->GetActorLocation());
	State = C->bReturningHome ? EState::Returning :
	        C->GetUnitTypeTag() == MobaTags::Unit_Neutral_Crab ? EState::Patrol : EState::Idle;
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
	if (!IMobaCombatUnitInterface::CanAttack(&Creep, Enemy) || !UMobaVisionSubsystem::CanSee(&Creep, Enemy))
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
			FGameplayTagContainer Control;
			const FGameplayTag Effects[] = {MobaTags::State_CrowdControl_Stun, MobaTags::State_CrowdControl_Airborne,
			                 MobaTags::State_CrowdControl_Root, MobaTags::State_Debuff_Slow,
			                 MobaTags::State_Debuff_HainuoSlow, MobaTags::State_Debuff_MiladySlow,
			                 MobaTags::State_Debuff_MiladyUltSlow};
			for (const auto& Tag : Effects)
				Control.AddTag(Tag);
			ASC->RemoveActiveEffectsWithGrantedTags(Control);
		}
		else
			C->SetPatience(Value, true, false);
	}
	const auto* Ability = ASC->GetAbilityByInputTag(MobaTags::Ability_Attack_Basic);
	AttackRange = Ability ? Ability->GetCastRange() : 0.f;
	const bool InRange = Visible && Target.IsValid() &&
	                     IMobaCombatUnitInterface::EdgeDistance(*C, *Target) <= AttackRange;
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

void AMobaNeutralCampSpawner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaNeutralCampSpawner, NextSpawnTime);
}
AMobaNeutralCampSpawner::AMobaNeutralCampSpawner()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
void AMobaNeutralCampSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || GetNetMode() == NM_Client)
		return;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.AddUObject(this, &AMobaNeutralCampSpawner::Killed);
	// The match director starts the countdown once hero selection ends.
}
void AMobaNeutralCampSpawner::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnCombatReward.RemoveAll(this);
	Super::EndPlay(Reason);
}
void AMobaNeutralCampSpawner::Killed(AActor& Victim, AActor* Killer, FGameplayTag Type)
{
	if (&Victim == Current.Get())
	{
		Current.Reset();
		Schedule(RespawnDelay);
	}
}
void AMobaNeutralCampSpawner::Schedule(float Delay)
{
	if (!HasAuthority() || GetNetMode() == NM_Client)
		return;
	NextSpawnTime = GetWorld()->GetTimeSeconds() + Delay;
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(Timer, this, &AMobaNeutralCampSpawner::Spawn, FMath::Max(Delay, .1f), false);
}
void AMobaNeutralCampSpawner::Spawn()
{
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	if (!HasAuthority() || !CreepClass || Current.IsValid() || !GS ||
	    GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
		return;
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Ground;
	if (!Nav || !Nav->ProjectPointToNavigation(GetActorLocation(), Ground, FVector(150, 150, 250)))
	{
		UE_LOG(LogTemp, Warning, TEXT("Neutral camp off navmesh %s"), *GetName());
		Schedule(3);
		return;
	}
	const FTransform Transform(GetActorRotation(), Ground.Location + FVector(0, 0, 76));
	auto* C = GetWorld()->SpawnActorDeferred<AMobaNeutralCreepCharacter>(
	    CreepClass, Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!C)
	{
		Schedule(2);
		return;
	}
	C->Anchor(Transform.GetLocation());
	C->LeashRadius = FMath::Max(100.f, LeashRadius);
	Current = C;
	C->FinishSpawning(Transform);
	UE_LOG(LogTemp, Display, TEXT("Camp spawn %s projected %s"), *C->GetName(), *Ground.Location.ToString());
}
