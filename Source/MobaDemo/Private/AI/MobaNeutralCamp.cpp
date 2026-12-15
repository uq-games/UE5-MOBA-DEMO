#include "AI/MobaNeutralCamp.h"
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
void AMobaNeutralAIController::OnPossess(APawn* Unit)
{
	Super::OnPossess(Unit);
	if (!HasAuthority() || !Unit)
		return;
	const auto* Creep = Cast<AMobaNeutralCreepCharacter>(Unit);
	State = Creep && Creep->GetUnitTypeTag() == MobaTags::Unit_Neutral_Crab ? EState::Patrol : EState::Idle;
	PatrolNode = PatrolStep = 1;
	ResumeAt = 0;
	Home = Unit->GetActorLocation();
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaNeutralAIController::Damaged);
	GetWorldTimerManager().SetTimer(Timer, this, &AMobaNeutralAIController::Think, .2f, true);
}
void AMobaNeutralAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(Timer);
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
	if (!HasAuthority() || &Victim != GetPawn() || State == EState::Returning ||
	    !IMobaCombatUnitInterface::CanAttack(&Victim, Attacker))
		return;
	if (State == EState::Patrol)
	{
		Home = Victim.GetActorLocation();
		auto* Creep = CastChecked<AMobaNeutralCreepCharacter>(&Victim);
		if (auto* Stats = Creep->GetAttributeSet())
			Creep->GetCharacterMovement()->MaxWalkSpeed = Stats->GetMoveSpeed();
	}
	Target = Attacker;
	State = EState::Engaged;
	StopMovement();
}
void AMobaNeutralAIController::Think()
{
	auto* C = Cast<AMobaNeutralCreepCharacter>(GetPawn());
	if (!HasAuthority() || !C || C->IsMoveCommandBlocked() || State == EState::Idle)
	{
		if (State != EState::Idle)
			StopMovement();
		return;
	}
	auto* ASC = Cast<UMobaAbilitySystemComponent>(C->GetAbilitySystemComponent());
	if (!ASC)
		return;
	if (State == EState::Patrol)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now < ResumeAt) return;
		static const FVector Route[] = {{0,680,0},{170,230,0},{-170,-225,0},{30,-680,0}};
		const auto& Goal = Route[PatrolNode];
		C->GetCharacterMovement()->MaxWalkSpeed = 205.f;
		if (FVector::Dist2D(C->GetActorLocation(), Goal) < 55)
		{
			StopMovement();
			if (PatrolNode == 0 || PatrolNode == UE_ARRAY_COUNT(Route)-1) PatrolStep *= -1;
			PatrolNode += PatrolStep;
			ResumeAt = Now + FMath::FRandRange(1.2f, 2.f);
		}
		else if (GetMoveStatus() == EPathFollowingStatus::Idle)
			MoveToLocation(Goal, 30.f, false, true, true, false, nullptr, false);
		return;
	}
	const double Distance = FVector::Dist2D(C->GetActorLocation(), Home);
	AActor* Enemy = Target.Get();
	if (State == EState::Engaged && (!IMobaCombatUnitInterface::CanAttack(C, Enemy) || Distance > C->LeashRadius ||
	                                 FVector::Dist2D(Home, Enemy->GetActorLocation()) > C->LeashRadius * 2))
	{
		Target.Reset();
		State = EState::Returning;
		StopMovement();
		ASC->CancelAllAbilities();
	}
	if (State == EState::Returning)
	{
		auto* Stats = C->GetAttributeSet();
		const bool bHome = Distance < 65;
		const float Factor = bHome ? 1.f : .07f;
		if (Stats)
			UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(), Stats->GetMaxHealth() * Factor,
			                             Stats->GetMaxMana() * Factor);
		if (bHome)
		{
			State = C->GetUnitTypeTag() == MobaTags::Unit_Neutral_Crab ? EState::Patrol : EState::Idle;
			StopMovement();
		}
		else if (GetMoveStatus() == EPathFollowingStatus::Idle)
			MoveToLocation(Home, 35, false);
		return;
	}
	const auto* Ability = ASC->GetAbilityByInputTag(MobaTags::Ability_Attack_Basic);
	if (!Ability)
		return;
	const float Range = Ability->GetCastRange();
	if (IMobaCombatUnitInterface::EdgeDistance(*C, *Enemy) > Range)
	{
		if (GetMoveStatus() == EPathFollowingStatus::Idle)
			MoveToActor(Enemy, FMath::Max(10.f, Range - 45.f), false);
		return;
	}
	StopMovement();
	C->SetActorRotation(GetCombatAimDirection(*C).Rotation());
	if (GetWorld()->GetTimeSeconds() >= NextAttack && ASC->TryActivateAbilityByInputTag(MobaTags::Ability_Attack_Basic))
	{
		C->PlayAttack();
		NextAttack = GetWorld()->GetTimeSeconds() + 1.25;
	}
}

#include "Net/UnrealNetwork.h"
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
	C->LeashRadius = LeashRadius;
	Current = C;
	C->FinishSpawning(Transform);
	UE_LOG(LogTemp, Display, TEXT("Camp spawn %s projected %s"), *C->GetName(), *Ground.Location.ToString());
}
