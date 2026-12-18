#include "Hero/MobaHeroAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MobaGameplayTags.h"

void UMobaHeroAnimInstance::UpdateActionCloth(bool bInAction)
{
	// A fast change of shoulder direction during the strike can pull a simulated
	// vertex across the whole back. Keep the pole cue's blend weight independent.
	auto* Mesh = GetSkelMeshComponent();
	if (bInAction && Mesh && !Mesh->bDisableClothSimulation)
	{
		Mesh->bDisableClothSimulation = true;
		bPausedForAction = true;
	}
	else if (!bInAction && bPausedForAction)
	{
		if (Mesh)
		{
			Mesh->bDisableClothSimulation = false;
			Mesh->ForceClothNextUpdateTeleportAndReset();
		}
		bPausedForAction = false;
	}
}

void UMobaHeroAnimInstance::NativeUninitializeAnimation()
{
	UpdateActionCloth(false);
	Super::NativeUninitializeAnimation();
}

void UMobaHeroAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const auto* Hero = Cast<AMobaHeroCharacter>(TryGetPawnOwner());
	if (!Hero)
		return;
	const auto* ASC = Hero->GetAbilitySystemComponent();
	auto Has = [ASC](FGameplayTag Tag)
	{
		return ASC && ASC->HasMatchingGameplayTag(Tag);
	};
	const bool bWasDisabled = bDead || bAirborne || bStunned;
	bDead = Hero->IsDead() || Has(MobaTags::State_Dead);
	bAirborne = !bDead && (Has(MobaTags::State_CrowdControl_Airborne) || Hero->GetCharacterMovement()->IsFalling());
	bStunned = !bDead && !bAirborne && Has(MobaTags::State_CrowdControl_Stun);
	bRangedForm = Has(MobaTags::State_Form_Ranged);
	StunTime = bStunned ? StunTime + DeltaSeconds : 0.f;
	bStunEntry = bStunned && StunTime < .17f;
	bStunLoop = bStunned && !bStunEntry;
	const bool bGrounded = !bDead && !bAirborne && !bStunned;
	const bool bWasMoving = bMoving;
	Speed = FMath::FInterpTo(Speed, Hero->GetVelocity().Size2D(), DeltaSeconds, 19.f);
	bMoving = bGrounded && Speed > (bWasMoving ? 15.f : 38.f);
	GroundTime = (bWasMoving != bMoving || bWasDisabled) ? 0.f : GroundTime + DeltaSeconds;
	bStarting = bMoving && GroundTime < .16f;
	bStopping = bGrounded && !bMoving && !bWasDisabled && (bWasMoving || bStopping) && GroundTime < .19f;
	bIdlePose = bGrounded && !bMoving && !bStopping;
	bRunPose = bMoving && !bStarting;
	if (Hero->GetNetMode() == NM_DedicatedServer)
		return;

	UpdateActionCloth(Hero->UseSkinnedCapeForActions() && IsAnyMontagePlaying());

	// Simulated proxies can receive a teleport without running the server's travel code.
	const FVector Here = Hero->GetActorLocation();
	const bool bDashing = Hero->GetCharacterMovement()->IsFlying();
	if (bTracked && (bDashing != bWasDashing || FVector::DistSquared(PreviousLocation, Here) > FMath::Square(135.f)))
		GetSkelMeshComponent()->ForceClothNextUpdateTeleportAndReset();
	bTracked = true;
	bWasDashing = bDashing;
	PreviousLocation = Here;
	Phase = FMath::Fmod(Phase + DeltaSeconds * (2.5f + FMath::Min(5.f, Speed * .009f)), 2.f * PI);
	Extension = FMath::FInterpTo(Extension, bGrounded && IsAnyMontagePlaying() ? 1.f : 0.f, DeltaSeconds, 12.f);
	const float Sway = bDead ? 0.f : FMath::Sin(Phase);
	ArmMotion = FRotator(3.f * Sway - 12.f * Extension, 2.f * Sway, 4.f * Extension);
	TailMotion = FRotator(3.f * Sway, 7.f * Sway, 0);
	ShoulderMotion = FRotator(1.5f * Sway, 0, 3.f * Extension);
}
