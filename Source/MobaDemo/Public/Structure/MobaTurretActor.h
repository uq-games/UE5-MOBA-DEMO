#pragma once

#include "Structure/MobaStructureBase.h"
#include "MobaTurretActor.generated.h"

class AMobaProjectileBase;
UCLASS(Abstract)
class MOBADEMO_API AMobaDefensiveStructure : public AMobaStructureBase
{
	GENERATED_BODY()
  public:
	AMobaDefensiveStructure();
	float GetAttackRange() const { return AttackRange; }
	UFUNCTION(BlueprintPure, Category = "Attack") AActor* GetLockedTarget() const
	{
		return CurrentTarget;
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void Tick(float DeltaSeconds) override;
	void StopAttacking();
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UDecalComponent> RangeRingDecal;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> RangeRingMaterial;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Ring;
	FTimerHandle RangeCheck;
	void UpdateWarning();

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float AttackRange = 850.f;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float AttackInterval = 1.2f;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float BaseAttackDamage = 180.f;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	FVector MuzzleOffset = FVector(0, 0, 350);
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<AMobaProjectileBase> ProjectileClass;
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	TSubclassOf<UGameplayEffect> DamageEffectClass;
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> TargetBeam;
	UFUNCTION(BlueprintImplementableEvent)
	void OnTurretTargetChanged(AActor* NewTarget, bool bIsTargetingLocalPlayer);

	void SetTarget(AActor* NewTarget);
	void Scan();
	FTimerHandle ScanTimer;
  private:
	UPROPERTY(ReplicatedUsing = OnRep_CurrentTarget)
	TObjectPtr<AActor> CurrentTarget;
	UFUNCTION()
	void OnRep_CurrentTarget();
	void OnDamage(AActor& Victim, AActor* Attacker, float Damage);
	double NextShot = 0;
};

UCLASS()
class MOBADEMO_API AMobaTurretActor : public AMobaDefensiveStructure
{
	GENERATED_BODY()
  public:
	AMobaTurretActor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	bool RewindTower();

  private:
	struct FMobaTurretSnapshot
	{
		double Timestamp;
		float Health;
		bool bDestroyed;
	};
	TArray<FMobaTurretSnapshot> History;
	FTimerHandle Sampling;
	void SampleHealth();
};
