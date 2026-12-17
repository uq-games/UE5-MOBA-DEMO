#pragma once
#include "AIController.h"
#include "Character/MobaMinionCharacter.h"
#include "Combat/MobaCombatAimInterface.h"
#include "GameplayCueNotify_Actor.h"
#include "GameplayEffect.h"
#include "MobaNeutralCamp.generated.h"

UCLASS()
class MOBADEMO_API UMobaNeutralBuff : public UGameplayEffect
{
	GENERATED_BODY()
  public:
	UMobaNeutralBuff();
};

UCLASS()
class MOBADEMO_API AMobaGCN_Neutral : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()
  public:
	AMobaGCN_Neutral(const FObjectInitializer& Init);
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UParticleSystemComponent> Aura;
};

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
class MOBADEMO_API AMobaNeutralAIController : public AAIController, public IMobaCombatAimInterface
{
	GENERATED_BODY()
  public:
	void EvaluateCamp();
	void NeutralReturnHome();
	void NeutralAttack();
	void ChaseTarget();
	void PatrolOrIdle();
	virtual FVector GetCombatAimDirection(const APawn& Avatar) const override;
	virtual AActor* GetCombatAimTarget() const override
	{
		return Target.Get();
	}

  protected:
	virtual void OnPossess(APawn* Unit) override;
	virtual void OnUnPossess() override;

  private:
	void Damaged(AActor& Victim, AActor* Attacker, float Damage);
	bool CanSeePrey(const AMobaNeutralCreepCharacter& Creep) const;
	enum class EState : uint8
	{
		Idle,
		Patrol,
		Engaged,
		Returning
	};
	EState State = EState::Idle;
	int32 PatrolStep = -1;
	double ResumeAt = 0;
	double LastUpdate = 0;
	double LastHeal = 0;
	float AttackRange = 0;
	TWeakObjectPtr<AActor> Target;
	double NextAttack = 0;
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
