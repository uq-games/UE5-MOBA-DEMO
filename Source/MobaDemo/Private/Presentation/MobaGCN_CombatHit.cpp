#include "Presentation/MobaGCN_CombatHit.h"
#include "Kismet/GameplayStatics.h"
#include "Character/MobaHeroCharacter.h"
#include "Presentation/MobaGCN_Sigil.h"
#include "Presentation/MobaStatusTimeline.h"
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
		if (Bar && !Bar->IsVisible())
			return false;
	}
	if(!UMobaStatusTimeline::Visible(Target)) return false;
	if(auto* Unit=Cast<AMobaCharacterBase>(Target))
		Unit->FlashHit(FlashMaterial);
	TArray<AActor*> Attached;
	Target->GetAttachedActors(Attached);
	for(auto* Layer : Attached)
		if(auto* Cue=Cast<AMobaGCN_Sigil>(Layer); Cue && Cue->ActiveStyle==MobaTags::GameplayCue_Milady_UltMark)
			Cue->AddCharge(Parameters.RawMagnitude);
	const auto* Ability = Cast<UMobaGameplayAbility>(Parameters.EffectContext.GetAbility());
	const bool Critical = Parameters.AggregatedSourceTags.HasTagExact(MobaTags::Data_Damage_Crit);
	if (Critical)
		if(auto* Hero=Cast<AMobaHeroCharacter>(Parameters.GetEffectCauser()))
			Hero->PlayLocalHitStop(.045f);
	const bool Magic = Parameters.AggregatedSourceTags.HasTagExact(MobaTags::Data_Damage_Magic);
	auto* Sound = Ability ? (Critical ? Ability->CritSound : Ability->ImpactSound).LoadSynchronous() : nullptr;
	if (!Sound)
		Sound = HitSound.LoadSynchronous();
	if (Sound)
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Target->GetActorLocation(), Critical ? .7f : .28f);
	bool bPlayedHit = false;
	if (DamageNumberClass && FMath::IsFinite(Parameters.RawMagnitude) && Parameters.RawMagnitude > 0.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.ObjectFlags |= RF_Transient;
		if (AMobaDamageNumber* Number = World->SpawnActor<AMobaDamageNumber>(
		        DamageNumberClass, Target->GetActorLocation() + DamageNumberOffset, FRotator::ZeroRotator, Spawn))
		{
			Number->ShowDamage(Parameters.RawMagnitude,
			                   Critical ? EMobaNumberStyle::Critical : Magic ? EMobaNumberStyle::Magic : EMobaNumberStyle::Damage);
			bPlayedHit = true;
		}
	}
	if (HitParticles)
	{
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(
		    this, HitParticles, Target->GetActorLocation() + HitParticleOffset, Target->GetActorRotation(),
		    HitParticleScale, true, EPSCPoolMethod::AutoRelease);
		bPlayedHit = true;
	}
	return Super::OnExecute_Implementation(Target, Parameters) || bPlayedHit;
}
