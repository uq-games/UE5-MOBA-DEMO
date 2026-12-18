#include "Presentation/MobaGCN_CombatHit.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaSlashArc.h"
#include "Combat/MobaProjectileBase.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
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
	const auto* SourceClass = Cast<UClass>(Parameters.EffectContext.GetSourceObject());
	const auto* Shot = SourceClass ? Cast<AMobaProjectileBase>(SourceClass->GetDefaultObject()) : nullptr;
	const auto* Victim = Cast<IMobaCombatUnitInterface>(Target);
	const auto* Attacker = Cast<IMobaCombatUnitInterface>(Parameters.GetEffectCauser());
	const auto Type = Attacker ? Attacker->GetUnitTypeTag() : FGameplayTag();
	// A melee basic can settle physical and magic damage in two packets on the same frame.
	const bool bExtraPacket = Magic && Ability && Ability->StartupInputTag == MobaTags::Ability_Attack_Basic &&
	                          Ability->AlternateSoundTag == MobaTags::State_Form_Melee;
	if (!bExtraPacket)
	{
		const bool bEmpowered = Parameters.AggregatedSourceTags.HasTagExact(MobaTags::Data_Damage_Empowered);
		AMobaSlashArc::Hit(*Target, Parameters.GetEffectCauser(), Critical || bEmpowered);
	}
	if (bExtraPacket)
	{
		// The physical packet owns the sound. Both numbers still render below.
	}
	else if (Victim && Victim->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
		UMobaBattleAudio::Play(Target, Type.MatchesTag(MobaTags::Unit_Hero) ? "StructureHit" : "SwarmStone");
	else if (Type == MobaTags::Unit_Neutral_Crab)
		UMobaBattleAudio::Play(Target, "Crab", .45f);
	else if (Shot && !Shot->ImpactSound.IsNull())
		UMobaBattleAudio::Emit(Target, Shot->ImpactSound, Target->GetActorLocation());
	else if (Ability && !Ability->ImpactSound.IsNull())
	{
		const auto& Clip = Critical && !Ability->CritSound.IsNull() ? Ability->CritSound : Ability->ImpactSound;
		UMobaBattleAudio::Emit(Target, Clip, Target->GetActorLocation());
	}
	else if (Type.MatchesTag(MobaTags::Unit_Summon))
		UMobaBattleAudio::Play(Target, "MechHit");
	else if (SourceClass && SourceClass->IsChildOf(AMobaHeroCharacter::StaticClass()))
	{
		const auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		const bool Marked = ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Mark_MiladyUlt);
		UMobaBattleAudio::Play(Target, Marked ? "MagneticHit" : "LaserHit", .65f);
	}
	else if (!Type.MatchesTag(MobaTags::Unit_Hero))
		UMobaBattleAudio::Emit(Target, HitSound, Target->GetActorLocation());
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
