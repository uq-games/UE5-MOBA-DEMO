#include "Presentation/MobaGCN_GroundImpact.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaVolumeFX.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Structure/MobaStructureBase.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/MobaSkillImpact.h"
#include "Presentation/MobaActionFX.h"
#include "Character/MobaHeroCharacter.h"
#include "Hero/LiuEr/MobaGoldenStaffActor.h"
#include "MobaGameplayTags.h"
#include "Camera/MobaCameraRig.h"

bool UMobaGCN_GroundImpact::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
		return false;
	if (Parameters.MatchedTagName == MobaTags::GameplayCue_Hainuo_Shards)
		return UMobaStatusTimeline::Visible(Target) &&
		       AMobaVolumeFX::Create(Target, "Shards", Target->GetActorLocation(), FRotator::ZeroRotator, .52f);
	if (!ImpactActorClass ||
	    !FMath::IsFinite(Parameters.RawMagnitude) || Parameters.RawMagnitude <= 0.0f)
	{
		return false;
	}

	const FVector Center = Parameters.Location;
	UE_LOG(LogTemp, Verbose, TEXT("Ground cue %s on %s at %s"), *Parameters.MatchedTagName.ToString(),
	       *World->GetName(), *Center.ToString());
	if (Parameters.MatchedTagName == MobaTags::GameplayCue_Hainuo_Sweep && Parameters.RawMagnitude > 280)
		AMobaActionFX::Blade(Target);
	const FVector Up(0.0, 0.0, GroundTraceHalfHeight);
	FHitResult Ground;
	if (Center.ContainsNaN() ||
	    !World->LineTraceSingleByObjectType(Ground, Center + Up, Center - Up,
	                                        FCollisionObjectQueryParams(GroundObjectType.GetValue())) ||
	    Ground.ImpactNormal.Z < MinSurfaceNormalZ)
	{
		UE_LOG(LogTemp, Verbose, TEXT("No ground for %s"), *Parameters.MatchedTagName.ToString());
		return false;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	const APlayerController* LocalViewer = GameInstance ? GameInstance->GetFirstLocalPlayerController(World) : nullptr;
	const AActor* Instigator = Parameters.GetInstigator();
	const AActor* Source =
	    IsValid(Instigator) && Instigator->Implements<UMobaTeamAgentInterface>() ? Instigator : Target;
	const bool bHostile = LocalViewer && IMobaTeamAgentInterface::AreHostile(LocalViewer->GetPawn(), Source);
	// Structures remain network relevant under fog. Don't disclose a hidden tower rewind.
	if (bHostile && Target->IsA<AMobaStructureBase>())
	{
		const auto* Bar = Target->FindComponentByClass<UWidgetComponent>();
		if (Bar && !Bar->IsVisible())
			return false;
	}
	const auto Tag = Parameters.MatchedTagName;
	const bool Ultimate = Tag == MobaTags::GameplayCue_LiuEr_Slam && Parameters.RawMagnitude >= 420;
	if (Ultimate)
		UMobaBattleAudio::At(Target, "Pillar", Center);
	else if (Tag == MobaTags::GameplayCue_LiuEr_Finisher)
		UMobaBattleAudio::At(Target, "Finisher", Center);
	else if (Tag == MobaTags::GameplayCue_LiuEr_Cleave)
		UMobaBattleAudio::At(Target, "Ridge", Center, .72f);
	else if (Tag == MobaTags::GameplayCue_LiuEr_Slam)
		UMobaBattleAudio::At(Target, "Landing", Center);
	else if (Tag == MobaTags::GameplayCue_Milady_UltDetonate)
		UMobaBattleAudio::At(Target, "Implode", Center);
	else if (Tag == MobaTags::GameplayCue_Milady_MechExplode)
		UMobaBattleAudio::At(Target, "MechBurst", Center, .48f);
	else if (Tag == MobaTags::GameplayCue_Hainuo_Shock)
		UMobaBattleAudio::At(Target, "Rewind", Center);
	const bool Heavy = Ultimate || Tag == MobaTags::GameplayCue_LiuEr_Finisher ||
	                   Tag == MobaTags::GameplayCue_Hainuo_TurretRewind || Tag == MobaTags::GameplayCue_Milady_UltDetonate;
	const bool Light = Tag == MobaTags::GameplayCue_Hainuo_Sweep || Tag == MobaTags::GameplayCue_LiuEr_Cleave ||
	                   Tag == MobaTags::GameplayCue_LiuEr_Slam;
	if (Heavy || Light)
	{
		if (auto* Hero = Cast<AMobaHeroCharacter>(Target))
			Hero->PlayLocalHitStop(Ultimate ? .07f : Heavy ? .055f : .045f);
		if (LocalViewer && LocalViewer->IsLocalController())
			if (auto* Rig = Cast<AMobaCameraRig>(LocalViewer->GetViewTarget());
			    Rig && FVector::Dist2D(Center,Rig->GetActorLocation())<1050)
				Rig->ImpactKick(Heavy);
	}
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.Owner = Target;
	if (Ultimate && StaffClass)
	{
		// The planted grip is 76 cm forward in mesh space (1.33 scale). Align the
		// near rim to that palm, leaving the upheaval and its radius on the caster.
		const FVector Plant = Ground.ImpactPoint + Parameters.Normal.GetSafeNormal2D() * 146.;
		FHitResult Floor;
		const bool bOnFloor = World->LineTraceSingleByObjectType(
		    Floor, Plant + Up, Plant - Up, FCollisionObjectQueryParams(GroundObjectType.GetValue())) &&
		    Floor.ImpactNormal.Z >= MinSurfaceNormalZ && FMath::Abs(Floor.ImpactPoint.Z - Plant.Z) < 32.;
		World->SpawnActor<AMobaGoldenStaffActor>(StaffClass, bOnFloor ? Floor.ImpactPoint : Ground.ImpactPoint,
		                                        FRotator::ZeroRotator, Spawn);
	}
	const auto Rotation = FRotator(0, Parameters.Normal.Rotation().Yaw, 0);
	const FVector Foot = Ground.ImpactPoint;
	if (Tag == MobaTags::GameplayCue_LiuEr_Slam || Tag == MobaTags::GameplayCue_LiuEr_Cleave)
		return AMobaVolumeFX::Create(Target, Ultimate ? "Upheaval" : "Ridge", Foot, Rotation,
		                              Ultimate ? 1.8f : .82f, Parameters.RawMagnitude) != nullptr;
	if (Tag == MobaTags::GameplayCue_Hainuo_PortalIn || Tag == MobaTags::GameplayCue_Hainuo_PortalOut)
		return AMobaVolumeFX::Create(Target, "Stardust", Foot, Rotation, .52f) != nullptr;
	if (Tag == MobaTags::GameplayCue_Milady_UltDetonate)
		return AMobaVolumeFX::Create(Target, "Implode", Foot, Rotation, .55f, Parameters.RawMagnitude) != nullptr;
	if (Tag == MobaTags::GameplayCue_Milady_Drop)
		return AMobaVolumeFX::Create(Target, "Drop", Foot, Rotation, .64f) != nullptr;
	if (Tag == MobaTags::GameplayCue_LiuEr_Finisher)
		AMobaActionFX::Blade(Target, true);
	if (AMobaSkillImpact* Impact =
	        World->SpawnActor<AMobaSkillImpact>(ImpactActorClass, Ground.ImpactPoint + FVector(0.0, 0.0, GroundZOffset),
	                                            FRotator(0, Parameters.Normal.Rotation().Yaw, 0), Spawn))
	{
		Impact->PlayImpact(Parameters.RawMagnitude, bHostile, Parameters.MatchedTagName,
		                   Parameters.NormalizedMagnitude >= 1.f);
		return true;
	}
	return false;
}
