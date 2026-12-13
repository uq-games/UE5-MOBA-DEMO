#pragma once

#include "GameFramework/Actor.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaLaneSpawner.generated.h"

class AMobaMinionCharacter;
USTRUCT(BlueprintType)
struct FMobaMinionSpawnEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Wave")
	TSubclassOf<AMobaMinionCharacter> MinionClass;
	UPROPERTY(EditAnywhere, Category = "Wave", meta = (ClampMin = "1"))
	int32 Count = 1;
};
UCLASS(BlueprintType)
class MOBADEMO_API UMobaLaneWaveData : public UDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditAnywhere, Category = "Wave")
	TArray<FMobaMinionSpawnEntry> WaveEntries;
};
UCLASS()
class MOBADEMO_API AMobaLaneSpawner : public AActor
{
	GENERATED_BODY()
  public:
	AMobaLaneSpawner();
	void StartSpawning();
	void StopSpawning();
 FGameplayTag Team() const {return TeamTag;}
 const TArray<TObjectPtr<AActor>>& Route() const {return WaypointActors;}

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditAnywhere, Category = "Lane")
	FGameplayTag TeamTag;
	UPROPERTY(EditAnywhere, Category = "Lane")
	TObjectPtr<UMobaLaneWaveData> WaveData;
	UPROPERTY(EditAnywhere, Category = "Lane")
	TArray<TObjectPtr<AActor>> WaypointActors;
	UPROPERTY(EditAnywhere, Category = "Lane")
	float InitialSpawnDelay = 3.f;
	UPROPERTY(EditAnywhere, Category = "Lane")
	float WaveInterval = 30.f;
	UPROPERTY(EditAnywhere, Category = "Lane")
	float IntraWaveSpawnInterval = 0.6f;

  private:
	void BeginWave();
	void SpawnNext();
	TArray<TSubclassOf<AMobaMinionCharacter>> Queue;
	int32 SpawnIndex = 0;
	FTimerHandle WaveTimer, UnitTimer;
};
