#pragma once

#include "GameplayCueNotify_Actor.h"
#include "MobaCombatCueSprite.generated.h"

class UTexture2D;
class UWidgetComponent;
class UParticleSystem;

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API AMobaCombatCueSprite : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()

public:
	AMobaCombatCueSprite();
	virtual bool Recycle() override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;

	UPROPERTY(EditDefaultsOnly, Category = "Sprite")
	TObjectPtr<UTexture2D> Sprite;

	UPROPERTY(EditDefaultsOnly, Category = "Sprite")
	TObjectPtr<UParticleSystem> HitParticles;

	UPROPERTY(EditDefaultsOnly, Category = "Sprite", meta = (ClampMin = "1.0"))
	FVector2D SpriteSize = FVector2D(48.0, 48.0);

	UPROPERTY(EditDefaultsOnly, Category = "Sprite")
	float Height = 120.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Sprite", meta = (ClampMin = "0.05"))
	float BurstDuration = 0.32f;

private:
	bool ShowSprite(AActor* Target, bool bBurst);
	void ClearSprite();

	UPROPERTY(VisibleAnywhere, Category = "Sprite")
	TObjectPtr<UWidgetComponent> SpriteComponent;

};
