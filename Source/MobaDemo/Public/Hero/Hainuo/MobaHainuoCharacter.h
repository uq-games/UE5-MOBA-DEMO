#pragma once
#include "Character/MobaHeroCharacter.h"
#include "MobaHainuoCharacter.generated.h"

UCLASS()
class MOBADEMO_API AMobaHainuo : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	virtual void RankBotActions(FMobaBotPlan& Plan) const override;
	virtual FGameplayTag GetRetreatAction(FVector& Point, float* Remaining = nullptr) const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void HandleDeath(AActor* Killer) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void ChangeForm(bool bClose, bool bDash = false, TSubclassOf<UGameplayEffect> Reduced = nullptr,
	                TSubclassOf<UGameplayEffect> Full = nullptr);
	void Record();
	bool Rewind();
	bool CanRecall() const;
	UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<class AMobaHainuoAnchor> Anchor;

  protected:
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Ranged;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Melee;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaHainuoAnchor> AnchorClass;

  private:
	void ClearAnchor();
	FActiveGameplayEffectHandle Form;
};
