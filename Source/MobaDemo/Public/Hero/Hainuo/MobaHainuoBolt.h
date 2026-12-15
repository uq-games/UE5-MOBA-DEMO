#pragma once
#include "Combat/MobaProjectileBase.h"
#include "MobaHainuoBolt.generated.h"

UCLASS()
class MOBADEMO_API AMobaHainuoBolt : public AMobaProjectileBase
{
	GENERATED_BODY()
  protected:
	virtual float ImpactDamage(AActor& Target, float Raw) override;

  public:
	AMobaHainuoBolt();
	struct FVolley
	{
		TMap<TWeakObjectPtr<AActor>, int32> Hits;
		int32 Credits = 0;
	};
	TSharedPtr<FVolley> Volley;
	float BonusMagic = 0;
	void SetVolley(TSharedPtr<FVolley> Context)
	{
		Volley = Context;
		SetMagic();
	}
	virtual void OnServerHit(AActor& Target, float Damage) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MarkEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<AMobaProjectileBase> Echo;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> EchoDamage;
	static void MarkFate(AActor* Source, AActor* Target, TSubclassOf<UGameplayEffect> Effect);
};
