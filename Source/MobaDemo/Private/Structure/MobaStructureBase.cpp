#include "Structure/MobaStructureBase.h"
#include "Combat/MobaCollision.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Vision/MobaVision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Combat/MobaUnitDeathListener.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "UI/MobaHealthBarWidget.h"
#include "CascadeFunctionLibrary.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

AMobaStructureBase::AMobaStructureBase()
{
	bReplicates = true;
	StatusTimeline = CreateDefaultSubobject<UMobaStatusTimeline>(TEXT("StatusTimeline"));
	Vision = CreateDefaultSubobject<UMobaVisionComponent>(TEXT("Vision"));
	Vision->VisionRadius = 1050.f;
	bAlwaysRelevant = true;
	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitCapsuleSize(95.f, 175.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	for (const auto Channel : {ECC_Pawn, ECC_MobaCreep, ECC_WorldStatic, ECC_WorldDynamic})
		Collision->SetCollisionResponseToChannel(Channel, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetCanEverAffectNavigation(false);
	StructureMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StructureMesh"));
	StructureMesh->SetupAttachment(Collision);
	StructureMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HealthBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBar"));
	HealthBar->SetupAttachment(Collision);
	HealthBar->SetRelativeLocation(FVector(0, 0, 480));
	HealthBar->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBar->SetDrawAtDesiredSize(true);
	HealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ASC = CreateDefaultSubobject<UMobaAbilitySystemComponent>(TEXT("AbilitySystem"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	Attributes = CreateDefaultSubobject<UMobaAttributeSet>(TEXT("Attributes"));
}
void AMobaStructureBase::BeginPlay()
{
	// Blueprint collision profiles can override the native defaults during loading.
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	for (const auto Channel : {ECC_Pawn, ECC_MobaCreep, ECC_WorldStatic, ECC_WorldDynamic})
		Collision->SetCollisionResponseToChannel(Channel, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	StructureMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	// Single-process PIE is not a dedicated executable. Remove the screen component
	// before Super dispatches its BeginPlay and implicitly instantiates the widget.
	if (GetNetMode() == NM_DedicatedServer && HealthBar)
	{
		HealthBar->DestroyComponent();
		HealthBar = nullptr;
	}
	Super::BeginPlay();
	for (auto* Part : TInlineComponentArray<UPrimitiveComponent*>(this))
		Part->SetReceivesDecals(false);
	ASC->InitAbilityActorInfo(this, this);
	StatusTimeline->Bind(ASC);
	if (HasAuthority())
	{
		if (DefaultAttributesEffect)
			ASC->ApplyGameplayEffectToSelf(DefaultAttributesEffect.GetDefaultObject(), 1.f, ASC->MakeEffectContext());
		RefreshProtectionState();
	}
	OnRep_TeamTag();
	if (GetNetMode() != NM_DedicatedServer)
	{
		HealthBar->InitWidget();
		if (auto* Widget = Cast<UMobaHealthBarWidget>(HealthBar->GetUserWidgetObject()))
			Widget->BindToAbilitySystem(ASC, Attributes);
	}
}
void AMobaStructureBase::OnRep_TeamTag()
{
	if (GetNetMode() != NM_DedicatedServer)
		OnTeamTagUpdated(TeamTag);
}
UAbilitySystemComponent* AMobaStructureBase::GetAbilitySystemComponent() const
{
	return ASC;
}
float AMobaStructureBase::GetCombatRadius() const
{
	return Collision->GetScaledCapsuleRadius();
}
bool AMobaStructureBase::IsTargetableForCombat() const
{
	return !bDestroyed && !ASC->HasMatchingGameplayTag(MobaTags::State_Structure_Protected) &&
	       !ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended);
}
void AMobaStructureBase::RefreshProtectionState()
{
	if (!HasAuthority())
		return;
	const bool bLocked = PrerequisiteStructures.ContainsByPredicate(
	    [](const AMobaStructureBase* S) { return IsValid(S) && !S->IsUnitDead(); });
	if (bLocked && !ASC->HasMatchingGameplayTag(MobaTags::State_Structure_Protected))
	{
		if (ProtectedEffectClass)
			Protection =
			    ASC->ApplyGameplayEffectToSelf(ProtectedEffectClass.GetDefaultObject(), 1.f, ASC->MakeEffectContext());
		if (!ASC->HasMatchingGameplayTag(MobaTags::State_Structure_Protected))
		{
			bLooseProtection = true;
			ASC->AddLooseGameplayTag(MobaTags::State_Structure_Protected, 1, EGameplayTagReplicationState::TagOnly);
		}
	}
	else if (!bLocked)
	{
		if (Protection.IsValid())
		{
			ASC->RemoveActiveGameplayEffect(Protection);
			Protection.Invalidate();
		}
		if (bLooseProtection)
		{
			ASC->RemoveLooseGameplayTag(MobaTags::State_Structure_Protected, 1, EGameplayTagReplicationState::TagOnly);
			bLooseProtection = false;
		}
	}
}
void AMobaStructureBase::HandleUnitDeath(AActor* Killer)
{
	if (!HasAuthority() || !IsTargetableForCombat())
		return;
	bDestroyed = true;
	ASC->AddLooseGameplayTag(MobaTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	ASC->CancelAllAbilities();
	ASC->ExecuteGameplayCue(MobaTags::GameplayCue_Structure_Destroyed);
	OnRep_Destroyed();
	ForceNetUpdate();
	if (auto* Listener = Cast<IMobaUnitDeathListener>(GetWorld()->GetAuthGameMode()))
		Listener->HandleUnitDied(*this, Killer);
}
bool AMobaStructureBase::RestoreTower(float Health)
{
	if (!HasAuthority() || UnitTypeTag != MobaTags::Unit_Structure_Tower || Health <= 0 ||
	    ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
		return false;
	Attributes->SetHealth(FMath::Min(Attributes->GetMaxHealth(), FMath::Max(Health, Attributes->GetHealth())));
	if (bDestroyed)
	{
		bDestroyed = false;
		ASC->RemoveLooseGameplayTag(MobaTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
		OnRep_Destroyed();
	}
	ForceNetUpdate();
	return true;
}
void AMobaStructureBase::OnRep_Destroyed()
{
	Collision->SetCollisionEnabled(bDestroyed ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	for (AActor* Visual : MapVisuals)
	{
		if (!IsValid(Visual))
			continue;
		Visual->SetActorEnableCollision(!bDestroyed);
		Visual->SetActorHiddenInGame(bDestroyed);
	}
	if (GetNetMode() == NM_DedicatedServer)
		return;
	HealthBar->SetVisibility(!bDestroyed);
	StructureMesh->SetVisibility(!bDestroyed);
	if (!bDestroyed)
		return;
	UMobaBattleAudio::Emit(this, DestructionSound, GetActorLocation());
	if (DestructionBurst)
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(GetWorld(), DestructionBurst, GetActorTransform());
	OnStructureDestroyed();
}
void AMobaStructureBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaStructureBase, TeamTag);
	DOREPLIFETIME(AMobaStructureBase, bDestroyed);
}
