#include "Presentation/MobaGCN_CombatHit.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "CascadeFunctionLibrary.h"
#include "Engine/World.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Components/WidgetComponent.h"
#include "MobaGameplayTags.h"
#include "Particles/ParticleSystem.h"
#include "Presentation/MobaDamageNumber.h"

bool AMobaGCN_CombatHit::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !IsValid(Target))
	{
		return Super::OnExecute_Implementation(Target, Parameters);
	}

	// Buildings remain present under fog. Suppress local hit feedback while their bar is obscured.
	if (const auto* Unit = Cast<IMobaCombatUnitInterface>(Target);
		Unit && Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
	{
		const auto* Bar = Target->FindComponentByClass<UWidgetComponent>();
		if (Bar && !Bar->IsVisible()) return false;
	}
	const auto* Ability = Cast<UMobaGameplayAbility>(Parameters.EffectContext.GetAbility());
	USoundBase* Sound = Ability && Ability->ImpactSound ? Ability->ImpactSound.Get() : HitSound.Get();
	if (Sound) UGameplayStatics::PlaySoundAtLocation(this, Sound, Target->GetActorLocation());
	bool bPlayedHit = false;
	if (DamageNumberClass && FMath::IsFinite(Parameters.RawMagnitude) && Parameters.RawMagnitude > 0.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.ObjectFlags |= RF_Transient;
		if (AMobaDamageNumber* Number = World->SpawnActor<AMobaDamageNumber>(DamageNumberClass,
			Target->GetActorLocation() + DamageNumberOffset, FRotator::ZeroRotator, Spawn))
		{
			Number->ShowDamage(Parameters.RawMagnitude);
			bPlayedHit = true;
		}
	}
	if (HitParticles)
	{
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, HitParticles, Target->GetActorLocation() + HitParticleOffset,
			Target->GetActorRotation(), HitParticleScale, true, EPSCPoolMethod::AutoRelease);
		bPlayedHit = true;
	}
	return Super::OnExecute_Implementation(Target, Parameters) || bPlayedHit;
}
