#pragma once
#include "Character/MobaHeroCharacter.h"
#include "MobaLiuErCharacter.generated.h"

UCLASS()
class MOBADEMO_API AMobaLiuErCharacter : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	float GetEnergyRangeScale() const;
	void AddEnergy(float Delta);
	void ConsumeEnergy(float Amount);
};
