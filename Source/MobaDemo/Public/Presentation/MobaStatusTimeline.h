#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "MobaStatusTimeline.generated.h"

class UAbilitySystemComponent;
class UWidgetComponent;
struct FGameplayEffectSpec;
struct FActiveGameplayEffectHandle;
struct FActiveGameplayEffect;

USTRUCT()
struct FMobaStatusClock
{
	GENERATED_BODY()
	UPROPERTY() FGameplayTag Tag;
	UPROPERTY() float End = 0;
	UPROPERTY() float Span = 0;
	float Remaining(float Now) const
	{
		return FMath::Clamp(End - Now, 0.f, Span);
	}
	float Fraction(float Now) const
	{
		return Span > 0 ? Remaining(Now) / Span : 1.f;
	}
};

// The avatar's relevance channel carries only public status clocks. Simulated proxies
// and Minimal ASCs do not receive the actual active gameplay effect specifications.
UCLASS()
class MOBADEMO_API UMobaStatusTimeline : public UActorComponent
{
	GENERATED_BODY()
  public:
	UMobaStatusTimeline();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	void Bind(UAbilitySystemComponent* ASC);
	void Unbind();
	void SetSummonLifetime(float Seconds);
	void SetFlightTime(float Seconds);
	const FMobaStatusClock* Clock(FGameplayTag Tag) const;
	float Now() const;
	float LifeRemaining() const
	{
		return Lifetime.Remaining(Now());
	}
	float LifeFraction() const
	{
		return Lifetime.Fraction(Now());
	}
	DECLARE_MULTICAST_DELEGATE(FChanged);
	FChanged Changed;
	FChanged VisibilityChanged;
	// Resolve the actual overhead component even if a Blueprint also has a second world-space widget.
	static UWidgetComponent* FindHealthBar(const AActor& Actor);
	static bool Visible(const AActor* Actor);
	// OutBar may be null for a visible actor with no plate. Only use the returned component synchronously.
	static bool Visible(const AActor* Actor, const UWidgetComponent*& OutBar);
	static bool Inspectable(FGameplayTag Tag);
	void HighlightEcho();
	bool IsEchoHighlighted() const;
	void UpdateGlyphs();

  private:
	UPROPERTY(ReplicatedUsing = OnRep_Clocks) TArray<FMobaStatusClock> Clocks;
	UPROPERTY(ReplicatedUsing = OnRep_Clocks) FMobaStatusClock Lifetime;
	UFUNCTION() void OnRep_Clocks();
	void Schedule();
	void Collect();
	void TagChanged(FGameplayTag Tag, int32 Count);
	void Added(UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle);
	void Removed(const FActiveGameplayEffect&);
	UPROPERTY(Transient) TMap<FGameplayTag, TObjectPtr<class UMaterialBillboardComponent>> Glyphs;
	float EchoUntil = -1;
	FTimerHandle GlyphTimer;
	FTimerHandle Pending;
	TWeakObjectPtr<UAbilitySystemComponent> Bound;
	float FlightTime = 0;
};
