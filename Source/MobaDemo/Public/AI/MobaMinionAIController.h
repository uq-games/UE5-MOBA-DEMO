#pragma once

#include "AIController.h"
#include "Combat/MobaCombatAimInterface.h"
#include "GameplayTagContainer.h"
#include "MobaMinionAIController.generated.h"

UCLASS()
class MOBADEMO_API AMobaMinionAIController : public AAIController, public IMobaCombatAimInterface
{
	GENERATED_BODY()
  public:
	AMobaMinionAIController();
	virtual FVector GetCombatAimDirection(const APawn &Avatar) const override;
	virtual AActor *GetCombatAimTarget() const override
	{
		return Target.Get();
	}

  protected:
	virtual void OnPossess(APawn *NewPawn) override;
	virtual void OnUnPossess() override;
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float ThinkInterval = 0.25f;
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float AggroRadius = 700.f;
	UPROPERTY(EditDefaultsOnly, Category = "AI", meta=(ClampMin="1"))
	float WaypointAcceptanceRadius = 340.f;
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float LeashDistance = 1100.f;
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	float AttackInterval = 1.35f;
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	FGameplayTag AttackInputTag;

 virtual AActor* SelectPriorityTarget() const {return nullptr;}
 void Think();
  private:
	void OnDamage(AActor &Victim, AActor *Attacker, float Amount);
	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<AActor> Aggressor;
	TWeakObjectPtr<AActor> MoveGoal;
	FVector EngagementOrigin = FVector::ZeroVector;
	double NextAttack = 0;
	double AssistUntil = 0;
	int32 WaypointIndex = 0;
	FTimerHandle DecisionTimer;
};
