#include "Presentation/MobaGCN_CombatHit.h"
#include "CascadeFunctionLibrary.h"
#include "Engine/World.h"
#include "Particles/ParticleSystem.h"
#include "Presentation/MobaDamageNumber.h"

bool AMobaGCN_CombatHit::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !IsValid(Target))
	{
		return Super::OnExecute_Implementation(Target, Parameters);
	}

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
