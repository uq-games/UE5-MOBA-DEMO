#include "Presentation/MobaGCN_GroundImpact.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Structure/MobaStructureBase.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/MobaSkillImpact.h"
#include "Presentation/MobaActionFX.h"
#include "MobaGameplayTags.h"
#include "Camera/MobaCameraRig.h"

bool UMobaGCN_GroundImpact::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || !ImpactActorClass ||
	    !FMath::IsFinite(Parameters.RawMagnitude) || Parameters.RawMagnitude <= 0.0f)
	{
		return false;
	}

	const FVector Center = Parameters.Location;
	UE_LOG(LogTemp, Verbose, TEXT("Ground cue %s on %s at %s"), *Parameters.MatchedTagName.ToString(),
	       *World->GetName(), *Center.ToString());
	if (Parameters.MatchedTagName == MobaTags::GameplayCue_LiuEr_Slam && Parameters.NormalizedMagnitude > 0)
		AMobaActionFX::Clone(Target, Center, FMath::RoundToInt(Parameters.NormalizedMagnitude * 4) - 1);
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
	const bool Heavy = (Tag == MobaTags::GameplayCue_LiuEr_Slam && Parameters.NormalizedMagnitude == 0) ||
	                   (Tag == MobaTags::GameplayCue_LiuEr_Rush && Parameters.NormalizedMagnitude >= 1) ||
	                   Tag == MobaTags::GameplayCue_Hainuo_TurretRewind ||
	                   Tag == MobaTags::GameplayCue_Milady_UltDetonate;
	if (Heavy && LocalViewer && LocalViewer->IsLocalController())
		if (auto* Rig = Cast<AMobaCameraRig>(LocalViewer->GetViewTarget());
		    Rig && FVector::Dist2D(Center, Rig->GetActorLocation()) < 1050)
			Rig->ImpactKick();
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.Owner = Target;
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
