#pragma once
#include "Character/MobaHeroCharacter.h"
#include "MobaLiuErCharacter.generated.h"

UCLASS()
class MOBADEMO_API AMobaLiuErCharacter : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	virtual bool UseSkinnedCapeForActions() const override { return true; }
	static constexpr float LeapReach = 520.f;
	AActor* LeapTarget() const;
	float GetEnergyRangeScale() const;
	void AddEnergy(float Delta);
	void ConsumeEnergy(float Amount);
};
