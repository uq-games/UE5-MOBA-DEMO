#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaCuePalette.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaCueStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> Ground;
	UPROPERTY(EditAnywhere) FLinearColor DarkRimColor = FLinearColor(.02f, .07f, .16f);
	UPROPERTY(EditAnywhere) FLinearColor PrimaryColor = FLinearColor(.06f, .62f, .94f);
	UPROPERTY(EditAnywhere) FLinearColor CoreColor = FLinearColor(1, .82f, .38f);
	UPROPERTY(EditAnywhere) TObjectPtr<class UParticleSystem> LoopParticle;
	UPROPERTY(EditAnywhere) TObjectPtr<UParticleSystem> BurstParticle;
	UPROPERTY(EditAnywhere) TArray<TObjectPtr<UParticleSystem>> Layers;
	UPROPERTY(EditAnywhere) TObjectPtr<UParticleSystem> ExitParticle;
	UPROPERTY(EditAnywhere) float ParticleScale = 1;
	UPROPERTY(EditAnywhere) FVector ParticleOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere) float RepeatInterval = 0;
	UPROPERTY(EditAnywhere) float Seconds = 0;
	UPROPERTY(EditAnywhere) TObjectPtr<UStaticMesh> AccentMesh;
	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> AccentMeshMaterial;

	void Apply(class UMaterialInstanceDynamic& Material, bool bHostile, float Start) const;
};

// The game state class supplies a shared palette. Each client owns its own instances and clock.
UCLASS(BlueprintType)
class MOBADEMO_API UMobaCuePalette : public UDataAsset
{
	GENERATED_BODY()

  public:
	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> OverheadMaterial;
	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> GuideMaterial;
	class UMaterialBillboardComponent* AddGlyph(AActor& Owner, FName Label, int32 Kind, FVector2D HalfSize) const;
	// Montage name to stroke style. No additional gameplay events or cast RPCs.
	UPROPERTY(EditAnywhere) TMap<FName, FName> MotionCues;
	// Montage local time in seconds, X = start and Y = duration of travel.
	UPROPERTY(EditAnywhere) TMap<FName, FVector2D> TravelWindows;

	UPROPERTY(EditAnywhere) TMap<FName, TObjectPtr<UStaticMesh>> VolumeMeshes;
	UPROPERTY(EditAnywhere) TMap<FName, TObjectPtr<UMaterialInterface>> VolumeMaterials;
	UPROPERTY(EditAnywhere) TMap<FGameplayTag, FMobaCueStyle> Styles;

	static void DisplayActorCue(class UAbilitySystemComponent* ASC, const class UGameplayEffect* Cosmetic,
	                            bool bActive);
#if WITH_EDITOR
	void PrepareHitDecals() const;
#endif
	static const UMobaCuePalette* ForWorld(const UWorld* World);
	static class UParticleSystemComponent* Emit(AActor& Owner, UParticleSystem* Particle, FVector Offset, float Scale,
	                                            USceneComponent* Parent = nullptr, FName Socket = NAME_None);
	static void BurstAt(const AActor& Source, UParticleSystem* Particle, FVector Location, FRotator Rotation, FVector Scale);
	static UStaticMeshComponent* AddAccent(AActor& Owner, const FMobaCueStyle& Style, float Radius, float Z);
};
