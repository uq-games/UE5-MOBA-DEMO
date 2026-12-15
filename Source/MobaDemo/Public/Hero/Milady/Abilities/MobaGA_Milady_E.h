#pragma once
#include "Hero/Milady/Abilities/MobaGA_MiladyBase.h"
#include "MobaGA_Milady_E.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Milady_E : public UMobaGA_MiladyBase
{
	GENERATED_BODY()
  public:
	virtual bool UsesCursorData() const override { return true; }
	virtual bool ValidateCursor(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
};
