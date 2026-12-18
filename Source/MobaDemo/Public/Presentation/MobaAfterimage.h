#pragma once

#include "GameFramework/Actor.h"
#include "MobaAfterimage.generated.h"

class AMobaHeroCharacter;
class UPoseableMeshComponent;

// This cursor belongs to the local equipment cue. Only samples of a visible
// travel montage are eligible, including on a simulated proxy.
struct FMobaTrail
{
	void Sample(AMobaHeroCharacter& Hero);
	FName Motion;
	FVector Previous = FVector::ZeroVector;
	float Clock = 0;
	int32 Count = 0;
};

UCLASS(Transient, NotBlueprintable)
class MOBADEMO_API AMobaAfterimage : public AActor
{
	GENERATED_BODY()
  public:
	AMobaAfterimage();
	static void Leave(AMobaHeroCharacter& Hero, FVector At);
	virtual void Tick(float DeltaSeconds) override;

  private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPoseableMeshComponent> Silhouette;
};
