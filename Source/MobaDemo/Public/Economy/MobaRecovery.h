#pragma once
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "MobaRecovery.generated.h"

class AMobaPlayerState;
class UBoxComponent;

UCLASS()
class MOBADEMO_API UMobaRecoveryEffect : public UGameplayEffect
{
	GENERATED_BODY()
  public:
	UMobaRecoveryEffect();
	static bool Restore(UAbilitySystemComponent *ASC, TSubclassOf<UGameplayEffect> Effect, float Health, float Mana);
};

UCLASS()
class MOBADEMO_API AMobaFountainRegenVolume : public AActor
{
	GENERATED_BODY()
  public:
	AMobaFountainRegenVolume();
	bool ContainsAlly(const AMobaPlayerState &PS) const;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Bounds;
	UPROPERTY(EditAnywhere) FGameplayTag TeamTag;
	UPROPERTY(EditAnywhere) float RegenPerSecond = .15f;
	UPROPERTY(EditAnywhere) TSubclassOf<UGameplayEffect> HealEffectClass;

  private:
	void Pulse();
	FTimerHandle Timer;
};

UCLASS()
class MOBADEMO_API AMobaHealPackActor : public AActor
{
	GENERATED_BODY()
  public:
	AMobaHealPackActor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
	UPROPERTY(ReplicatedUsing = OnRep_Availability, BlueprintReadOnly) bool bIsAvailable = true;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditAnywhere) TArray<TObjectPtr<AActor>> Visuals;
	UPROPERTY(EditAnywhere) TSubclassOf<UGameplayEffect> HealEffectClass;
	UPROPERTY(EditAnywhere) float RespawnDelay = 45.f;
	UPROPERTY(EditAnywhere) float Health = 200.f;
	UPROPERTY(EditAnywhere) float Mana = 100.f;
	UFUNCTION(BlueprintImplementableEvent) void OnAvailabilityChanged(bool bAvailable);

  private:
	UFUNCTION() void OnRep_Availability();
	UPROPERTY() TObjectPtr<class USphereComponent> Pickup;
	void Scan();
	void ResetPack();
	FTimerHandle Timer;
};
