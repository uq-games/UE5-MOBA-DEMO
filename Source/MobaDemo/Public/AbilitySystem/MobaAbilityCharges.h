#pragma once
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "MobaAbilityCharges.generated.h"

USTRUCT(BlueprintType)
struct FMobaAbilityChargeState
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) int32 Current = 3;
	UPROPERTY(BlueprintReadOnly) double NextCharge = 0;
};
UCLASS(ClassGroup = (Abilities), meta = (BlueprintSpawnableComponent))
class MOBADEMO_API UMobaAbilityCharges : public UActorComponent
{
	GENERATED_BODY()
  public:
	UMobaAbilityCharges();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
	UPROPERTY(EditDefaultsOnly) FGameplayTag Input;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) int32 Capacity = 3;
	UPROPERTY(Replicated, EditDefaultsOnly, BlueprintReadOnly)
	float Period = 16;
#if !UE_BUILD_SHIPPING
	float TestTimeScale = 1.f;
#endif
	UPROPERTY(Replicated, BlueprintReadOnly) FMobaAbilityChargeState State;
	bool Spend();
	void Stop();

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	void Recover();
	void Schedule();
	FTimerHandle Timer;
};
