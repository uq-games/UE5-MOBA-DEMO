#pragma once

#include "GameFramework/Actor.h"
#include "MobaSlashArc.generated.h"

class UAnimMontage;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
struct FGameplayTag;

// Local strokes have no network identity. Animation and replicated impact cues provide
// their clocks. A beam is a single continuous, crossed surface from origin to contact.
UCLASS(Transient, NotBlueprintable)
class MOBADEMO_API AMobaSlashArc : public AActor
{
	GENERATED_BODY()
  public:
	AMobaSlashArc();
	virtual void Tick(float DeltaTime) override;

	enum class ELight : uint8 { Cinder, Sun, Glacier, Amethyst, Tempest };
	static void Contact(AActor& Source, const UAnimMontage* Clip);
	static void Ground(AActor& Source, const FGameplayTag& Tag, FVector Foot, FRotator Aim, float Radius);
	static void Illuminate(AActor& Source, FVector Point, FVector Direction, ELight Light, float Scale);
	static void Hit(AActor& Target, const AActor* InstigatorActor, bool bHeavy);
	static void DroneBeam(AActor& Source, FVector Contact, float Strength);
	static AMobaSlashArc* Pulse(AActor& Shot);
	static void Discharge(AActor& Source, FVector Point, float Reach, ELight Light, float Duration);

  private:
	static AMobaSlashArc* Draw(AActor& Source, FName Name, FName Shape, FName Shade, ELight Light,
	                           FVector Center, FRotator Frame, FVector Size, float Lifetime,
	                           float Opacity = 1.f, float Mode = 0.f);
	static void Slash(AActor& Source, FName Name);
	static bool CanRender(const AActor& Source);
	void Align(FVector Start, FVector End);
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Surface;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Ink;
	enum class EMotion : uint8 { Fixed, Eject, Scanner, Projectile };
	EMotion Motion = EMotion::Fixed;
	FVector BeamOrigin = FVector::ZeroVector;
	FVector BeamAnchor = FVector::ZeroVector;
	FVector InitialScale = FVector::OneVector;
	float Duration = 0.f;
};
