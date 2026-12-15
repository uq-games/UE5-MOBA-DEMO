#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "AnimNotify_SendGameplayEvent.generated.h"

UCLASS(meta = (DisplayName = "Send Moba Gameplay Event"))
class MOBADEMO_API UAnimNotify_SendGameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	void SetEventTag(FGameplayTag Tag) { EventTag = Tag; }
protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gameplay Event", meta = (Categories = "Event.Combat"))
	FGameplayTag EventTag;
};
