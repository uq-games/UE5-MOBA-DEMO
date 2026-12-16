#pragma once
#include "GameFramework/Actor.h"
#include "MobaGoldenStaffActor.generated.h"

// Spawned locally by the authoritative ground cue. Never participates in collision or replication.
UCLASS(Blueprintable)
class MOBADEMO_API AMobaGoldenStaffActor : public AActor
{
	GENERATED_BODY()
  public:
	AMobaGoldenStaffActor();
	bool bSupport = false;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
  private:
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UStaticMesh> Panel;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> Lacquer;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> Gold;
};
