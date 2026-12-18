#pragma once

#include "Character/MobaMinionCharacter.h"
#include "MobaNeutralCamp.generated.h"

class UGameplayEffect;

UCLASS()
class MOBADEMO_API AMobaNeutralCreepCharacter : public AMobaMinionCharacter
{
	GENERATED_BODY()
  public:
	AMobaNeutralCreepCharacter();
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> KillBuffEffectClass;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> ManaRegenEffectClass;
	float LeashRadius = 520.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly) FVector SpawnHome = FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing=OnRep_Patience, BlueprintReadOnly) float Patience = 1.f;
	UPROPERTY(ReplicatedUsing=OnRep_Patience, BlueprintReadOnly) bool bShowPatience = false;
	UPROPERTY(ReplicatedUsing=OnRep_Patience, BlueprintReadOnly) bool bReturningHome = false;
	FSimpleMulticastDelegate OnPatienceChanged;
	void Anchor(FVector Location);
	void SetPatience(float Value, bool bVisible, bool bReturning);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsTargetableForCombat() const override { return !bReturningHome && Super::IsTargetableForCombat(); }
private:
	bool bAnchored = false;
	UFUNCTION() void OnRep_Patience();
};

UCLASS()
class MOBADEMO_API AMobaNeutralCampSpawner : public AActor
{
	GENERATED_BODY()
  public:
	AMobaNeutralCampSpawner();
	void Schedule(float Delay);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) double NextSpawnTime = 0;
	UPROPERTY(EditAnywhere) TSubclassOf<AMobaNeutralCreepCharacter> CreepClass;
	UPROPERTY(EditAnywhere) float InitialSpawnDelay = 15;
	UPROPERTY(EditAnywhere) float RespawnDelay = 45;
	UPROPERTY(EditAnywhere) float LeashRadius = 520.f;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	void Spawn();
	void Killed(AActor& Victim, AActor* Killer, FGameplayTag Type);
	TWeakObjectPtr<AMobaNeutralCreepCharacter> Current;
	FTimerHandle Timer;
};
