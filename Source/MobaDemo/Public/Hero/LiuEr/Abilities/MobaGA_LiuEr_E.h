#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_E.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_E : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual bool BeginSequence(AActor* Source) override;
	FVector Heading = FVector::ForwardVector;
	void FinishRush(class AMobaLiuErCharacter& Hero, FVector Start);
	virtual void Advance() override;
	virtual bool TryHandleCursorRedirect(const FVector& Point) override;
};
