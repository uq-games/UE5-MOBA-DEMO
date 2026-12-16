#pragma once
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "Combat/MobaProjectileBase.h"
#include "MobaMiladyDroneActor.generated.h"

// Successive pulses can hit exactly the same location.
USTRUCT()
struct FMobaScanPulse
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize Point = FVector::ZeroVector;
	UPROPERTY() uint8 Serial = 0;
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
	UPROPERTY(Replicated) FVector_NetQuantize FlightEnd = FVector::ZeroVector;
	UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> FadeMaterials;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> FlightMaterial;

  public:
	UPROPERTY(BlueprintReadOnly, Transient) float FadeAlpha = 1.f;

  private:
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
	bool bConvergencePlayed = false;
	float LateralSign = 0.f;
	float LateralOffset = 0.f;
	float FragmentRange = 0.f;
	FTimerHandle PulseTimer;
	double LastShotTime = -1.;
	FRotator RestRotation = FRotator::ZeroRotator;
};
