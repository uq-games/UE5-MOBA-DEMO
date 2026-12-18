#pragma once
#include "Character/MobaHeroCharacter.h"
#include "MobaMiladyCharacter.generated.h"

UCLASS()
class MOBADEMO_API AMobaMilady : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	virtual void RankBotActions(FMobaBotPlan& Plan) const override;
	AMobaMilady();
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UAnimMontage> SplitGesture;
	virtual void HandleDeath(AActor* Killer) override;
	UFUNCTION(Server, Reliable) void Server_SplitDrone();
	void SplitOnAuthority();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UMobaAbilityCharges> Charges;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> DamageEffect;
	void Deploy(FVector Point, int32 Count, TSubclassOf<UGameplayEffect> Activation = nullptr);
	void Fly(FVector Direction, float Power);
	void DroneEnded(class AMobaMiladyDroneActor* Drone);
	void Mark(AActor* Enemy, int32 UltRank, TSubclassOf<UGameplayEffect> Frenzy);
	bool DamageEnemy(AActor* Target, float Amount);
	UPROPERTY(BlueprintReadOnly)
	float AccumulatedTotalDamage = 0;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaMiladyMechCharacter> Mech;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaMiladyDroneActor> DroneClass;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MagneticField;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Rally;

  private:
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UAnimMontage> OverloadMotion;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> ArmLight;
	TWeakObjectPtr<class UAnimInstance> PulseSource;
	FTimerHandle ArmTimer;
	UFUNCTION() void BeginArmPulse(UAnimMontage* Montage);
	void UpdateArmPulse();
	bool Mine(AActor* Attacker) const;
	void Reward(AActor& Victim, AActor* Killer, FGameplayTag Type);
	void Track(AActor& Victim, AActor* Attacker, float Amount);
	void Detonate();
	void BurstAt(FVector Where);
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

namespace MobaMiladyDrop
{
bool Project(UWorld* World, FVector Point, FVector& Safe);
}
