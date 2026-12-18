#pragma once

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MobaProjectileBase.generated.h"

class UGameplayEffect;
class UParticleSystem;
class UParticleSystemComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EMobaProjectileMode : uint8
{
	HomingTarget,
	LinearDirection
};

UCLASS(Blueprintable)
class MOBADEMO_API AMobaProjectileBase : public AActor
{
	GENERATED_BODY()
  public:
	AMobaProjectileBase();
	UPROPERTY(EditDefaultsOnly, Category="Audio") TSoftObjectPtr<class USoundBase> ImpactSound;
	UPROPERTY(EditDefaultsOnly, Category="Audio") TSoftObjectPtr<class USoundBase> LaunchSound;
	static AMobaProjectileBase *Launch(AActor &Source, TSubclassOf<AMobaProjectileBase> Class, const FVector &Origin,
									   const FVector &Direction, AActor *Target, TSubclassOf<UGameplayEffect> DamageEffect,
									   float Damage);
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &Out) const override;

  protected:
	virtual float ImpactDamage(AActor &Target, float Raw)
	{
		return Raw;
	}
	virtual bool IsSignal() const
	{
		return false;
	}

  public:
	void SetMagic()
	{
		bMagic = true;
	}

  protected:
	UPROPERTY(EditDefaultsOnly, Category="Flight") bool bPiercing = false;
	UPROPERTY(EditDefaultsOnly, Category="Flight") bool bLevelFlight = false;
	TSet<TWeakObjectPtr<AActor>> PiercedActors;
	bool bMagic = false;
	virtual void OnServerHit(AActor &Target, float Damage)
	{
	}
 virtual void BeginPlay() override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flight")
	EMobaProjectileMode Mode = EMobaProjectileMode::HomingTarget;
	UPROPERTY(EditDefaultsOnly, Category = "Flight", meta = (ClampMin = "1"))
	float Speed = 1600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Flight", meta = (ClampMin = "1"))
	float MaxRange = 2400.f;
	UPROPERTY(EditDefaultsOnly, Category = "Flight", meta = (ClampMin = "1"))
	float HitRadius = 14.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(EditDefaultsOnly, Category="Visual") FName FlightStroke;
	UPROPERTY(Transient) TObjectPtr<class AMobaSlashArc> PulseRay;
	UPROPERTY(Transient) TObjectPtr<class AMobaVolumeFX> Ribbon;
	UPROPERTY(EditDefaultsOnly, Category="Visual") TObjectPtr<UParticleSystem> TrailTemplate;
	UPROPERTY(EditDefaultsOnly, Category="Visual") TObjectPtr<UParticleSystem> SecondaryTrail;
	UPROPERTY(EditDefaultsOnly, Category="Visual") float TrailScale = 1;
	UPROPERTY(Transient) TArray<TObjectPtr<UParticleSystemComponent>> FlightFX;
	UPROPERTY(EditDefaultsOnly, Category = "Visual")
	TObjectPtr<UParticleSystem> ImpactParticles;
	UPROPERTY(EditDefaultsOnly, Category = "Visual")
	FGameplayTag ImpactCueTag;
	UFUNCTION(BlueprintImplementableEvent)
	void OnProjectileLaunched();
	UFUNCTION(BlueprintImplementableEvent)
	void OnProjectileImpacted(FVector Location);

  private:
	UPROPERTY()
	TSubclassOf<UGameplayEffect> Effect;
	TWeakObjectPtr<AActor> Destination;
	float Amount = 0.f;
	float Travel = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Impact)
	bool bImpacted = false;
	UFUNCTION()
	void OnRep_Impact();
	void Impact(AActor &Target);
};
