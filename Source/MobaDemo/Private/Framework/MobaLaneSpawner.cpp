#include "Framework/MobaLaneSpawner.h"
#include "Character/MobaMinionCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

AMobaLaneSpawner::AMobaLaneSpawner()
{
	bReplicates = true;
	bNetLoadOnClient = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SpawnOrigin")));
}
void AMobaLaneSpawner::BeginPlay()
{
	Super::BeginPlay();
}
void AMobaLaneSpawner::StartSpawning()
{
	if (HasAuthority() && WaveData && TeamTag.IsValid())
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AMobaLaneSpawner::BeginWave, FMath::Max(1.f, WaveInterval), true,
										FMath::Max(0.01f, InitialSpawnDelay));
}
void AMobaLaneSpawner::BeginWave()
{
	if (!HasAuthority() || !WaveData || !TeamTag.IsValid() || GetWorldTimerManager().IsTimerActive(UnitTimer))
		return;
	Queue.Reset();
	SpawnIndex = 0;
	for (const auto &Entry : WaveData->WaveEntries)
		if (Entry.MinionClass)
			for (int32 Index = 0; Index < Entry.Count; ++Index)
				Queue.Add(Entry.MinionClass);
	if (Queue.IsEmpty())
		return;
	GetWorldTimerManager().SetTimer(UnitTimer, this, &AMobaLaneSpawner::SpawnNext, FMath::Max(0.05f, IntraWaveSpawnInterval),
									true);
	SpawnNext();
}
void AMobaLaneSpawner::SpawnNext()
{
	if (!HasAuthority() || !Queue.IsValidIndex(SpawnIndex))
		return;
	FTransform Spawn = GetActorTransform();
	Spawn.SetScale3D(FVector::OneVector);
	auto *Unit = GetWorld()->SpawnActorDeferred<AMobaMinionCharacter>(
		Queue[SpawnIndex++], Spawn, this, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Unit)
	{
		Unit->InitializeLane(TeamTag, WaypointActors);
		Unit->FinishSpawning(Spawn);
	}
	if (SpawnIndex >= Queue.Num())
		GetWorldTimerManager().ClearTimer(UnitTimer);
}
void AMobaLaneSpawner::StopSpawning()
{
	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(UnitTimer);
	Queue.Reset();
}
void AMobaLaneSpawner::EndPlay(const EEndPlayReason::Type Reason)
{
	StopSpawning();
	Super::EndPlay(Reason);
}
