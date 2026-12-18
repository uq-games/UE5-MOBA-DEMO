#pragma once
#include "GameplayCueNotify_Actor.h"
#include "Presentation/MobaGrip.h"
#include "Presentation/MobaAfterimage.h"
#include "MobaGCN_Armament.generated.h"

class AMobaHeroCharacter;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// Continuous equipment is a local ASC cue. Only the character's tags and attributes replicate.
UCLASS()
class MOBADEMO_API AMobaGCN_Armament : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()
  public:
	AMobaGCN_Armament(const FObjectInitializer& Init);
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	virtual bool Recycle() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	static UStaticMeshComponent* FindPart(const AActor& Target, FName Part);

	UPROPERTY(EditDefaultsOnly) FMobaGrip Grip;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UStaticMesh> Shaft;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UStaticMesh> Gem;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UStaticMesh> Halo;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UStaticMesh> Edge;
	UPROPERTY(EditDefaultsOnly) float CrownHeight = 0;
	UPROPERTY(EditDefaultsOnly) FVector FrontSocketOffset = FVector::ZeroVector;
	UPROPERTY(EditDefaultsOnly) FVector RearSocketOffset = FVector::ZeroVector;

  private:
	UStaticMeshComponent* Add(UStaticMesh* Asset, USceneComponent* Parent, FName Socket, FName Kind,
	                          const FTransform& Local);
	void Retire();
	void UpdateStyle(float Delta);
	TWeakObjectPtr<AMobaHeroCharacter> Carrier;
	FMobaTrail Trail;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Finish;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Heat;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Orbit;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BladeLight;
	float Age = 0;
	int32 Level = INDEX_NONE;
};
