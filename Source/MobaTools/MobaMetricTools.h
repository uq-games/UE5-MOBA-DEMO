#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "MobaMetricTools.generated.h"

class AMobaNeutralCreepCharacter;
class UAbilitySystemComponent;
class UGameplayAbility;
class APlayerController;
class AMobaGameMode;
class ACharacter;
class UAnimInstance;
class UAnimMontage;

/** Development harness. One sampler per PIE world. No UObject polling from Python in measured ticks. */
UCLASS()
class UMobaMetricTools : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	static UMobaMetricTools* SampleWorld(UWorld* World);

	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	TArray<FString> FinishSample();

	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	TMap<FString, double> Population() const;

	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	static TMap<FString, double> Channels(APlayerController* Observer, UWorld* Client, const TArray<AActor*>& Targets);

	// Bound the lane and camp population in a PIE fixture without changing any class defaults.
	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	static bool HoldWaves(UWorld* Server, bool bPauseAI);

	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	static bool PositionCamp(AMobaNeutralCreepCharacter* Creep, FVector Point);

	// Count real montage starts even when two commands occur between Python observations.
	UFUNCTION(BlueprintCallable, Category="Moba|Metrics")
	static TMap<FString, int32> ActionStarts(ACharacter* Unit, bool bBegin);

	TArray<float> ReadDamage(AActor& Unit, bool bReset);

private:
	void StopActionProbe();
	UFUNCTION() void ActionStarted(UAnimMontage* Montage);
	TWeakObjectPtr<UAnimInstance> ObservedAnimation;
	TMap<FString, int32> Starts;

	void StopDamageProbe();
	void ObserveDamage(AActor& Victim, AActor* Attacker, float Loss);
	TWeakObjectPtr<AMobaGameMode> DamageSource;
	TMap<TWeakObjectPtr<AActor>, TArray<float>> DamageSamples;

	struct FRow
	{
		uint64 Frame = 0;
		double Time = 0, WorldMs = 0, IntervalMs = 0, SampleMs = 0;
		int32 Heroes = 0, Soldiers = 0, Mechs = 0, Neutrals = 0;
		int32 HeroAI = 0, LaneAI = 0, NeutralAI = 0;
		int32 OnScreen = 0, StaffLOD = -1;
		FName OwnerAbility, BotAbility;
	};

	void BeginTick(UWorld* World, ELevelTick Type, float Delta);
	void EndTick(UWorld* World, ELevelTick Type, float Delta);
	void Unhook();
	void Commit(UGameplayAbility* Ability, bool bBot);

	TArray<TWeakObjectPtr<UAbilitySystemComponent>> Listeners;
	FName OwnerAbility, BotAbility;

	TArray<FRow> Rows;
	FDelegateHandle BeginHandle, EndHandle;
	double Started = 0, Previous = 0;
};
