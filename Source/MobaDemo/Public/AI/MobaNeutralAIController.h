#pragma once

#include "AIController.h"
#include "Combat/MobaCombatAimInterface.h"
#include "MobaNeutralAIController.generated.h"

class AMobaNeutralCreepCharacter;

UCLASS()
class MOBADEMO_API AMobaNeutralAIController : public AAIController, public IMobaCombatAimInterface
{
	GENERATED_BODY()
  public:
	void EvaluateCamp();
	void NeutralReturnHome();
	void NeutralAttack();
	void ChaseTarget();
	void PatrolOrIdle();
	virtual FVector GetCombatAimDirection(const APawn& Avatar) const override;
	virtual AActor* GetCombatAimTarget() const override
	{
		return Target.Get();
	}

  protected:
	virtual void OnPossess(APawn* Unit) override;
	virtual void OnUnPossess() override;

  private:
	void Damaged(AActor& Victim, AActor* Attacker, float Damage);
	bool CanSeePrey(const AMobaNeutralCreepCharacter& Creep) const;
	enum class EState : uint8
	{
		Idle,
		Patrol,
		Engaged,
		Returning
	};
	EState State = EState::Idle;
	int32 PatrolStep = -1;
	double ResumeAt = 0;
	double LastUpdate = 0;
	double LastHeal = 0;
	float AttackRange = 0;
	TWeakObjectPtr<AActor> Target;
	double NextAttack = 0;
};
