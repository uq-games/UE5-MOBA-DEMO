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

	void EvaluateHero();
	void EmergencyRetreat();
	void RecoverOrRecall();
	void CombatAndPush();

  protected:
	virtual void OnPossess(APawn* PawnToControl) override;
	virtual void OnUnPossess() override;

  private:
	struct FDefenseZone
	{
		FVector Center;
		float Radius;
		bool bUnsafe;
	};
	TArray<FDefenseZone, TInlineAllocator<2>> Defenses;
	bool InDanger(FVector Point) const;
	FVector SafeApproach(FVector Point) const;
	bool HasSafeAnchor() const;
	void ReleasePole();
	void SplitFlight();
	void Walk(FVector Goal);
	bool Use(FGameplayTag Input);
	bool CastCombatSkill(class AMobaHeroCharacter& Self, class UMobaAbilitySystemComponent& ASC,
	                     AActor& TargetActor, float Reach);
	TWeakObjectPtr<AActor> Aim;
	TArray<TWeakObjectPtr<AActor>, TInlineAllocator<12>> SeenEnemies;
	FVector Home = FVector::ZeroVector;
	FVector Destination = FVector::ZeroVector;
	FTimerHandle Release, Split;
	double NextStepTime = 0.;
	bool bHasMechs = false;
};
