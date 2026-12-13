#pragma once
#include "AI/MobaMinionAIController.h"
#include "Hero/MobaHeroSkill.h"
#include "Character/MobaSummonCharacter.h"
#include "GameplayEffect.h"
#include "Combat/MobaProjectileBase.h"
#include "MobaMilady.generated.h"

// Successive pulses can hit exactly the same location.
USTRUCT()
struct FMobaScanPulse
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize Point = FVector::ZeroVector;
	UPROPERTY() uint8 Serial = 0;
};

UCLASS()
class MOBADEMO_API UMobaMechStats : public UGameplayEffect
{
	GENERATED_BODY()
  public:
	UMobaMechStats();
};
UCLASS()
class MOBADEMO_API AMobaMiladyMechCharacter : public AMobaSummonCharacter
{
	GENERATED_BODY()
  public:
	AMobaMiladyMechCharacter();
	virtual void OnEvictedByCap() override
	{
		TriggerMechSelfDestruct();
	}
	virtual void OnMatchCleanup() override
	{
		bMatchEndingCleanup = true;
	}
	virtual void LifeSpanExpired() override;
	virtual void HandleDeath(AActor* Killer) override;

  private:
	void TriggerMechSelfDestruct();
	bool bKilledByEnemy = false, bMatchEndingCleanup = false, bExploded = false;

  protected:
	virtual void BeginPlay() override;
};

UCLASS()
class MOBADEMO_API AMobaSummonAIController : public AMobaMinionAIController
{
	GENERATED_BODY()
  public:
	AMobaSummonAIController();
	void FocusNow()
	{
		Think();
	}
	UFUNCTION(BlueprintPure) AActor* FocusEnemy() const
	{
		return GetCombatAimTarget();
	}

  protected:
	virtual AActor* SelectPriorityTarget() const override;
};

UCLASS()
class MOBADEMO_API AMobaMiladyDroneActor : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	AMobaMiladyDroneActor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(ReplicatedUsing = OnRep_Scan) FMobaScanPulse Scan;
	UFUNCTION() void OnRep_Scan();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float Delta) override;
	void Split();
	void Launch(float Range, bool bChild, float Power);
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Model;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAbilitySystemComponent> ASC;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Slow;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> FlightEffect;

  private:
	void Pulse();
	struct FContact
	{
		double LastTime = -10.0;
		uint8 Mask = 0;
	};
	using FContacts = TMap<TWeakObjectPtr<AActor>, FContact>;
	int32 StrafeHitCount = 0;
	uint8 FragmentBit = 0;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<AMobaProjectileBase> Missile;
	TSharedPtr<FContacts> Contacts;
	bool bFragment = false;
	float Remaining = 1040, Speed = 650, Damage = 0;
	FVector FlightForward = FVector::ForwardVector;
	FVector FlightRight = FVector::RightVector;
	float LateralSign = 0.f;
	float LateralOffset = 0.f;
	float LateralTarget = 92.f;
	float LateralSpeed = 520.f;
	FTimerHandle PulseTimer;
	double LastShotTime = -1.;
	FRotator RestRotation = FRotator::ZeroRotator;
};

UCLASS()
class MOBADEMO_API AMobaMilady : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	AMobaMilady();
	virtual void HandleDeath(AActor* Killer) override;
	UFUNCTION(Server, Reliable) void Server_SplitDrone();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UMobaAbilityCharges> Charges;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> DamageEffect;
	void Deploy(FVector Point, int32 Count, TSubclassOf<UGameplayEffect> Activation = nullptr);
	void Fly(FVector Direction, float Power);
	void DroneEnded(AMobaMiladyDroneActor* Drone);
	void Mark(AActor* Enemy, int32 UltRank, TSubclassOf<UGameplayEffect> Frenzy);
	bool DamageEnemy(AActor* Target, float Amount);
	UPROPERTY(BlueprintReadOnly)
	float AccumulatedTotalDamage = 0;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaMiladyMechCharacter> Mech;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaMiladyDroneActor> DroneClass;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MagneticField;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Rally;

  private:
	bool Mine(AActor* Attacker) const;
	void Reward(AActor& Victim, AActor* Killer, FGameplayTag Type);
	void Track(AActor& Victim, AActor* Attacker, float Amount);
	void Detonate();
	void ClearMark();
	void MatchChanged();
	void Cleanup();
	TWeakObjectPtr<AMobaMiladyDroneActor> MainDrone;
	bool bPendingSplit = false;
	FTimerHandle PendingSplitTimer;
	TWeakObjectPtr<AActor> Marked;
	FActiveGameplayEffectHandle MarkHandle;
	FTimerHandle MarkTimer;
	float TickDamage = 0, BurstRatio = 0;
	int32 TicksLeft = 0;
	void FieldTick();
};

UCLASS()
class MOBADEMO_API UMobaGA_Milady : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

  protected:
	virtual bool UsesCursorData() const override;
	virtual bool ValidateCursor(AActor* Source) override;
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> ActivationEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<class AMobaSignalDevice> Signal;
};

UCLASS()
class MOBADEMO_API AMobaSignalDevice : public AMobaProjectileBase
{
	GENERATED_BODY()
  protected:
	virtual bool IsSignal() const override
	{
		return true;
	}
	virtual void OnServerHit(AActor& Target, float Damage) override;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Slow;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> StunEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Frenzy;
};
