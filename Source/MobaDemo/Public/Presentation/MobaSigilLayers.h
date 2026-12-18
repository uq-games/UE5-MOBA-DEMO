#pragma once

#include "CoreMinimal.h"
#include "MobaSigilLayers.generated.h"

class AActor;
class AMobaSkillIndicator;
class AMobaVolumeFX;
class UAudioComponent;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMobaCuePalette;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;

// Embedded in the cue actor. No extra actor/component is needed for the layer's lifetime.
USTRUCT()
struct FMobaAnchorGuide
{
	GENERATED_BODY()

	void Update(AActor& Cue, AActor& Marker, const UMobaCuePalette& Palette, bool bVisible,
	            TSubclassOf<AMobaSkillIndicator> GuideClass);
	void Reset();

private:
	void Unbind();
	void Align();
	TWeakObjectPtr<USceneComponent> BoundRoot;
	TWeakObjectPtr<AActor> Beacon;
	FDelegateHandle TransformHandle;
	UPROPERTY(Transient) TObjectPtr<UMaterialBillboardComponent> Glyph;
	UPROPERTY(Transient) TObjectPtr<AMobaSkillIndicator> Indicator;
};

USTRUCT()
struct FMobaMagneticBeacon
{
	GENERATED_BODY()

	void Spawn(AActor& Cue, USkeletalMesh* Mesh, UMaterialInterface* Glow, double Started);
	void AddCharge(float Damage);
	void Update(const AActor& Cue, const AActor& Target, UAudioComponent* Voice, AMobaVolumeFX* Volume,
	            float Age, bool bVisible);
	void Reset();

private:
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Beacon;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
	float ChargeDamage = 0.f;
	float Phase = 0.f;
	double LastVisualTime = 0.;
};
