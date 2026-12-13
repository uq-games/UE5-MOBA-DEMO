#pragma once
#include "AIController.h"
#include "Combat/MobaCombatAimInterface.h"
#include "GameplayTagContainer.h"
#include "MobaHeroAIController.generated.h"

UCLASS()
class MOBADEMO_API AMobaHeroAIController : public AAIController, public IMobaCombatAimInterface
{
	GENERATED_BODY()
  public:
	AMobaHeroAIController();
	virtual FVector GetCombatAimDirection(const APawn& Avatar) const override;
	virtual AActor* GetCombatAimTarget() const override;
	virtual bool CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const override;
	UFUNCTION(BlueprintPure) AActor* VisibleTarget() const
	{
		return GetCombatAimTarget();
	}

  protected:
	virtual void OnPossess(APawn* PawnToControl) override;
	virtual void OnUnPossess() override;

  private:
	void Decide();
	void ReleasePole();
	void Walk(FVector Goal);
	bool Use(FGameplayTag Input);
	TWeakObjectPtr<AActor> Aim;
	FVector Home = FVector::ZeroVector;
	FVector Destination = FVector::ZeroVector;
	FTimerHandle Pulse, Release;
	double SplitAt = 0;
};
