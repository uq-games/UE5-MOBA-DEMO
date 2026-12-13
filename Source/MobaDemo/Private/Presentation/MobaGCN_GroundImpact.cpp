#include "Presentation/MobaGCN_GroundImpact.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/MobaSkillImpact.h"

bool UMobaGCN_GroundImpact::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || !ImpactActorClass
		|| !FMath::IsFinite(Parameters.RawMagnitude) || Parameters.RawMagnitude <= 0.0f)
	{
		return false;
	}

	const FVector Center = Parameters.Location;
	const FVector Up(0.0, 0.0, GroundTraceHalfHeight);
	FHitResult Ground;
	if (Center.ContainsNaN() || !World->LineTraceSingleByObjectType(Ground, Center + Up, Center - Up,
		FCollisionObjectQueryParams(GroundObjectType.GetValue())) || Ground.ImpactNormal.Z < MinSurfaceNormalZ)
	{
		return false;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	const APlayerController* LocalViewer = GameInstance ? GameInstance->GetFirstLocalPlayerController(World) : nullptr;
	const AActor* Instigator = Parameters.GetInstigator();
	const AActor* Source = IsValid(Instigator) && Instigator->Implements<UMobaTeamAgentInterface>() ? Instigator : Target;
	const bool bHostile = LocalViewer && IMobaTeamAgentInterface::AreHostile(LocalViewer->GetPawn(), Source);
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	if (AMobaSkillImpact* Impact = World->SpawnActor<AMobaSkillImpact>(ImpactActorClass,
		Ground.ImpactPoint + FVector(0.0, 0.0, GroundZOffset), FRotator::ZeroRotator, Spawn))
	{
		Impact->PlayImpact(Parameters.RawMagnitude, bHostile);
		return true;
	}
	return false;
}
