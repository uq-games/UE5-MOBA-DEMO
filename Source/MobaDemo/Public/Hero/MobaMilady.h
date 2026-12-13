#pragma once
#include "AI/MobaMinionAIController.h"
#include "Hero/MobaHeroSkill.h"
#include "Character/MobaSummonCharacter.h"
#include "GameplayEffect.h"
#include "MobaMilady.generated.h"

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
	UFUNCTION(BlueprintPure) AActor *FocusEnemy() const
	{
		return GetCombatAimTarget();
	}

  protected:
	virtual AActor *SelectPriorityTarget() const override;
};

UCLASS()
class MOBADEMO_API AMobaMiladyDroneActor : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	AMobaMiladyDroneActor();
	virtual UAbilitySystemComponent *GetAbilitySystemComponent() const override;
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
	// Sharing the first contact per target keeps falloff independent of timer order.
	using FContacts = TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<AMobaMiladyDroneActor>>;
	TSharedPtr<FContacts> Contacts;
	bool bFragment = false;
	float Remaining = 1040, Speed = 650, Damage = 0;
	FTimerHandle PulseTimer;
};

UCLASS()
class MOBADEMO_API AMobaMilady : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	AMobaMilady();
	virtual void HandleDeath(AActor *Killer) override;
	UFUNCTION(Server, Reliable) void Server_SplitDrone();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UMobaAbilityCharges> Charges;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> DamageEffect;
	void Deploy(FVector Point, int32 Count);
	void Fly(FVector Direction, float Power);
	void DroneEnded(AMobaMiladyDroneActor *Drone);
	void Mark(AActor *Enemy, float Damage);
	bool DamageEnemy(AActor *Target, float Amount);
	UPROPERTY(BlueprintReadOnly) float AccumulatedBonusDamage = 0;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaMiladyMechCharacter> Mech;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaMiladyDroneActor> DroneClass;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MagneticField;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Rally;

  private:
	bool Mine(AActor *Attacker) const;
	void Reward(AActor &Victim, AActor *Killer, FGameplayTag Type);
	void Track(AActor &Victim, AActor *Attacker, float Amount);
	void Detonate();
	void ClearMark();
	void MatchChanged();
	void Cleanup();
	TWeakObjectPtr<AMobaMiladyDroneActor> MainDrone;
	TWeakObjectPtr<AActor> Marked;
	FActiveGameplayEffectHandle MarkHandle;
	FTimerHandle MarkTimer;
	float BaseBurst = 0;
};

UCLASS()
class MOBADEMO_API UMobaGA_Milady : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *Info,
									const FGameplayTagContainer *SourceTags = nullptr,
									const FGameplayTagContainer *TargetTags = nullptr,
									FGameplayTagContainer *OptionalRelevantTags = nullptr) const override;

  protected:
	virtual bool UsesCursorData() const override;
	virtual bool ValidateCursor(AActor *Source) override;
	virtual UAnimMontage *PrepareAttack(AActor *Source) override;
	virtual void ResolveHit_Implementation(AActor *Source) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> StunEffect;
};
