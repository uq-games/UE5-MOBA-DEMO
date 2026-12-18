#include "AI/MobaNeutralCamp.h"
#include "AI/MobaNeutralAIController.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaGameState.h"
#include "MobaGameplayTags.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Vision/MobaVision.h"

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
