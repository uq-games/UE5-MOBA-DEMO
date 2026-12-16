#include "Structure/MobaTurretActor.h"
#include "Presentation/MobaBattleAudio.h"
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
#include "AbilitySystem/MobaAttributeSet.h"
#include "EngineUtils.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Character/MobaMinionCharacter.h"

AMobaDefensiveStructure::AMobaDefensiveStructure()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	TargetBeam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TargetBeam"));
	TargetBeam->SetupAttachment(RootComponent);
	TargetBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TargetBeam->SetVisibility(false);
}
void AMobaDefensiveStructure::BeginPlay()
{
	// Placed towers can still have a serialized Phase 9 ring. Reuse it on clients,
	// and remove it before component BeginPlay in single-process dedicated PIE.
	TargetBeam->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	TargetBeam->SetReceivesDecals(false);
	if (GetNetMode() == NM_DedicatedServer)
	{
		TargetBeam->DestroyComponent();
		TargetBeam = nullptr;
	}
	else
		TargetBeam->SetVectorParameterValueOnMaterials(TEXT("Tint"),
		    TeamTag == MobaTags::Team_Blue ? FVector(.04, .45, 4.) : FVector(4., .018, .035));
	const bool ShowRange = GetNetMode() != NM_DedicatedServer && RangeRingMaterial;
	RangeRingDecal = nullptr;
	for (auto* Decal : TInlineComponentArray<UDecalComponent*>(this))
		if (Decal->GetFName() == TEXT("RangeRingDecal"))
		{
			if (ShowRange)
				RangeRingDecal = Decal;
			else
				Decal->DestroyComponent();
		}
	Super::BeginPlay();
	if (ShowRange)
	{
		if (!RangeRingDecal)
		{
			RangeRingDecal = NewObject<UDecalComponent>(this, NAME_None, RF_Transient);
			RangeRingDecal->SetupAttachment(RootComponent);
		}
		RangeRingDecal->SetRelativeRotation(FRotator(-90, 0, 0));
		RangeRingDecal->SetFadeScreenSize(.0001f);
		RangeRingDecal->SetVisibility(false);
		RangeRingDecal->SetDecalMaterial(RangeRingMaterial);
		RangeRingDecal->DecalSize = FVector(320, AttackRange / .96f, AttackRange / .96f);
		if (!RangeRingDecal->IsRegistered())
			RangeRingDecal->RegisterComponent();
		Ring = RangeRingDecal->CreateDynamicMaterialInstance();
		GetWorldTimerManager().SetTimer(RangeCheck, this, &AMobaDefensiveStructure::UpdateWarning, .066f, true);
	}
	if (!HasAuthority())
		return;
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.AddUObject(this, &AMobaDefensiveStructure::OnDamage);
	GetWorldTimerManager().SetTimer(ScanTimer, this, &AMobaDefensiveStructure::Scan, 0.2f, true);
}
void AMobaDefensiveStructure::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(ScanTimer);
	if (auto* GM = GetWorld()->GetAuthGameMode<AMobaGameMode>())
		GM->OnUnitDamaged.RemoveAll(this);
	GetWorldTimerManager().ClearTimer(RangeCheck);
	Super::EndPlay(Reason);
}
void AMobaDefensiveStructure::StopAttacking()
{
	GetWorldTimerManager().ClearTimer(ScanTimer);
	SetTarget(nullptr);
}
void AMobaDefensiveStructure::SetTarget(AActor* NewTarget)
{
	if (CurrentTarget == NewTarget)
		return;
	CurrentTarget = NewTarget;
	OnRep_CurrentTarget();
	ForceNetUpdate();
}
void AMobaDefensiveStructure::OnRep_CurrentTarget()
{
	if (GetNetMode() == NM_DedicatedServer)
		return;
	SetActorTickEnabled(IsValid(CurrentTarget));
	TargetBeam->SetVisibility(IsValid(CurrentTarget));
	if (CurrentTarget)
		Tick(0.f);
	auto* PC = GetWorld()->GetFirstPlayerController();
	const bool bTargeted = PC && CurrentTarget && PC->GetPawn() == CurrentTarget;
	if (bTargeted)
		UMobaBattleAudio::Play(this, "TurretLockAlert", .85f);
	OnTurretTargetChanged(CurrentTarget, bTargeted);
}
void AMobaDefensiveStructure::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(CurrentTarget) || IsUnitDead() || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		TargetBeam->SetVisibility(false);
		SetActorTickEnabled(false);
		return;
	}
	const FVector Start = GetActorTransform().TransformPosition(MuzzleOffset);
	const FVector Delta = CurrentTarget->GetActorLocation() - Start;
	TargetBeam->SetWorldLocationAndRotation(Start + 0.5 * Delta, Delta.Rotation());
	TargetBeam->SetWorldScale3D(FVector(Delta.Size() / 100.f, 0.038, 0.038));
}
void AMobaDefensiveStructure::OnDamage(AActor& Victim, AActor* Attacker, float)
{
	const auto* Unit = Cast<IMobaCombatUnitInterface>(&Victim);
	if (IsUnitDead() || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended) || !Unit || !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Hero) ||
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
void AMobaDefensiveStructure::Scan()
{
	if (IsUnitDead() || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		StopAttacking();
		return;
	}
	if (!IMobaCombatUnitInterface::CanAttack(this, CurrentTarget) ||
	    !UMobaVisionSubsystem::CanSee(this, CurrentTarget) || EdgeDistance(*this, *CurrentTarget) > AttackRange)
		SetTarget(FindTarget(*this, AttackRange, true));
	const double Now = GetWorld()->GetTimeSeconds();
	if (!CurrentTarget || Now < NextShot || ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun))
		return;
	const FVector Origin = GetActorTransform().TransformPosition(MuzzleOffset);
	AMobaProjectileBase::Launch(*this, ProjectileClass, Origin,
	                            (CurrentTarget->GetActorLocation() - Origin).GetSafeNormal(), CurrentTarget,
	                            DamageEffectClass, BaseAttackDamage);
	NextShot = Now + FMath::Max(0.1f, AttackInterval);
}
void AMobaDefensiveStructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaDefensiveStructure, CurrentTarget);
}

void AMobaDefensiveStructure::UpdateWarning()
{
	auto* PC = GetWorld()->GetFirstPlayerController();
	APawn* Local = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	bool Visible = Local && !IsUnitDead() && Ring && !ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended);
	RangeRingDecal->SetVisibility(Visible);
	if (!Visible)
		return;
	const bool Hostile = IMobaTeamAgentInterface::AreHostile(this, Local);
	const bool Danger =
	    Hostile && EdgeDistance(*this, *Local) < AttackRange + 95 &&
	    (CurrentTarget == Local || !IsValid(CurrentTarget) || !CurrentTarget->IsA<AMobaMinionCharacter>());
	Ring->SetScalarParameterValue("Danger", Danger ? 1.f : 0.f);
	Ring->SetVectorParameterValue("PrimaryColor", Danger    ? FLinearColor(1, .012f, .018f)
	                                              : Hostile ? FLinearColor(.69f, .29f, .048f)
	                                                        : FLinearColor(.05f, .48f, .64f));
	Ring->SetVectorParameterValue("CoreColor", Danger ? FLinearColor(1, .11f, .06f) : FLinearColor(.9f, .8f, .48f));
}

AMobaTurretActor::AMobaTurretActor()
{
	UnitTypeTag = MobaTags::Unit_Structure_Tower;
}
void AMobaTurretActor::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
		return;
	SampleHealth();
	GetWorldTimerManager().SetTimer(Sampling, this, &AMobaTurretActor::SampleHealth, .5f, true);
}
void AMobaTurretActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Sampling);
	Super::EndPlay(Reason);
}
void AMobaTurretActor::SampleHealth()
{
	const double Now = GetWorld()->GetTimeSeconds();
	History.RemoveAll([Now](const auto& S) { return Now - S.Timestamp > 7.; });
	History.Add(FMobaTurretSnapshot{Now, Attributes->GetHealth(), IsUnitDead()});
}
bool AMobaTurretActor::RewindTower()
{
	if (!HasAuthority() || UnitTypeTag != MobaTags::Unit_Structure_Tower || History.IsEmpty())
		return false;
	const double Cutoff = GetWorld()->GetTimeSeconds() - 5.;
	const auto* Old = &History[0];
	for (const auto& Sample : History)
		if (Sample.Timestamp <= Cutoff)
			Old = &Sample;
	if (Old->bDestroyed || Old->Health <= Attributes->GetHealth() || !RestoreTower(Old->Health))
		return false;
	SetTarget(nullptr);
	if (!GetWorldTimerManager().IsTimerActive(ScanTimer))
		GetWorldTimerManager().SetTimer(ScanTimer, this, &AMobaTurretActor::Scan, .2f, true);
	for (TActorIterator<AMobaStructureBase> It(GetWorld()); It; ++It)
		if (It->GetMobaTeamTag_Implementation() == TeamTag)
			It->RefreshProtectionState();
	FGameplayCueParameters Rewind(ASC->MakeEffectContext());
	Rewind.Location = GetActorLocation();
	Rewind.RawMagnitude = 255.f;
	ASC->ExecuteGameplayCue(MobaTags::GameplayCue_Hainuo_TurretRewind, Rewind);
	return true;
}
