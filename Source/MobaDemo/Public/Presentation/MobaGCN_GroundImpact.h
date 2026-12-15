#pragma once

#include "GameplayCueNotify_Static.h"
#include "MobaGCN_GroundImpact.generated.h"

class AMobaSkillImpact;

UCLASS(Blueprintable)
class MOBADEMO_API UMobaGCN_GroundImpact : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact")
	TSubclassOf<AMobaSkillImpact> ImpactActorClass;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaGoldenStaffActor> StaffClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact")
	float GroundTraceHalfHeight = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact")
	float GroundZOffset = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinSurfaceNormalZ = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact")
	TEnumAsByte<ECollisionChannel> GroundObjectType = ECC_WorldStatic;
};
