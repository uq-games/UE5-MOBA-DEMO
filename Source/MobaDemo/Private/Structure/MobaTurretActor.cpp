#include "Structure/MobaTurretActor.h"
#include "Vision/MobaVision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Combat/MobaProjectileBase.h"
#include "Framework/MobaGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AMobaTurretActor::AMobaTurretActor()
{
	UnitTypeTag = MobaTags::Unit_Structure_Tower;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	TargetBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TargetBeam"));
	TargetBeam->SetupAttachment(RootComponent);
	TargetBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TargetBeam->SetVisibility(false);
}
void AMobaTurretActor::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaTurretActor::OnDamage);
	GetWorldTimerManager().SetTimer(ScanTimer, this, &AMobaTurretActor::Scan, 0.2f, true);
}
void AMobaTurretActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(ScanTimer);
	if (auto *GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	Super::EndPlay(Reason);
}
void AMobaTurretActor::StopAttacking()
{
	GetWorldTimerManager().ClearTimer(ScanTimer);
	SetTarget(nullptr);
}
void AMobaTurretActor::SetTarget(AActor *NewTarget)
{
	if (CurrentTarget == NewTarget)
		return;
	CurrentTarget = NewTarget;
	OnRep_CurrentTarget();
	ForceNetUpdate();
}
void AMobaTurretActor::OnRep_CurrentTarget()
{
	if (GetNetMode() == NM_DedicatedServer)
		return;
	SetActorTickEnabled(IsValid(CurrentTarget));
	TargetBeam->SetVisibility(IsValid(CurrentTarget));
	if (CurrentTarget)
		Tick(0.f);
	auto *PC = GetWorld()->GetFirstPlayerController();
	OnTurretTargetChanged(CurrentTarget, PC && PC->GetPawn() == CurrentTarget && CurrentTarget != nullptr);
}
void AMobaTurretActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(CurrentTarget) || IsUnitDead())
	{
		TargetBeam->SetVisibility(false);
		SetActorTickEnabled(false);
		return;
	}
	const FVector Start = GetActorTransform().TransformPosition(MuzzleOffset);
	const FVector Delta = CurrentTarget->GetActorLocation() - Start;
	TargetBeam->SetWorldLocationAndRotation(Start + 0.5 * Delta, Delta.Rotation());
	TargetBeam->SetWorldScale3D(FVector(Delta.Size() / 100.f, 0.025, 0.025));
}
void AMobaTurretActor::OnDamage(AActor &Victim, AActor *Attacker, float)
{
	const auto *Unit = Cast<IMobaCombatUnitInterface>(&Victim);
	if (IsUnitDead() || !Unit || !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) ||
		IMobaTeamAgentInterface::Execute_GetMobaTeamTag(&Victim) != TeamTag ||
		!IMobaCombatUnitInterface::CanAttack(this, Attacker))
		return;
	if (CastChecked<IMobaCombatUnitInterface>(Attacker)->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) &&
		EdgeDistance(*this, *Attacker) <= AttackRange)
	{
		// A dash can bring the attacker under the tower between two vision samples.
		if (!UMobaVisionSubsystem::CanSee(this, Attacker))
			GetWorld()->GetSubsystem<UMobaVisionSubsystem>()->Update();
		if (UMobaVisionSubsystem::CanSee(this, Attacker))
			SetTarget(Attacker);
	}
}
void AMobaTurretActor::Scan()
{
	if (IsUnitDead() || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		StopAttacking();
		return;
	}
	if (!IMobaCombatUnitInterface::CanAttack(this, CurrentTarget) || !UMobaVisionSubsystem::CanSee(this,CurrentTarget) || EdgeDistance(*this, *CurrentTarget) > AttackRange)
		SetTarget(FindTarget(*this, AttackRange, true));
	const double Now = GetWorld()->GetTimeSeconds();
	if (!CurrentTarget || Now < NextShot)
		return;
	const FVector Origin = GetActorTransform().TransformPosition(MuzzleOffset);
	AMobaProjectileBase::Launch(*this, ProjectileClass, Origin, (CurrentTarget->GetActorLocation() - Origin).GetSafeNormal(),
								CurrentTarget, DamageEffectClass, BaseAttackDamage);
	NextShot = Now + FMath::Max(0.1f, AttackInterval);
}
void AMobaTurretActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaTurretActor, CurrentTarget);
}
