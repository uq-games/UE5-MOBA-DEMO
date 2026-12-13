#include "Hero/MobaMilady.h"
#include "Presentation/MobaCuePalette.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"
#include "Presentation/MobaActionFX.h"
#include "Net/UnrealNetwork.h"

void AMobaMiladyDroneActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaMiladyDroneActor, Scan);
}
void AMobaMiladyDroneActor::OnRep_Scan()
{
	AMobaActionFX::Beam(this, Scan.Point, FLinearColor(.57f, .24f, 5));
}

#include "AbilitySystem/MobaAttributeSet.h"
#include "Vision/MobaVision.h"

AMobaMiladyDroneActor::AMobaMiladyDroneActor()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(40);
	PrimaryActorTick.bCanEverTick = true;
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCanEverAffectNavigation(false);
	SetRootComponent(Model);
	ASC = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("DroneASC"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
}
UAbilitySystemComponent* AMobaMiladyDroneActor::GetAbilitySystemComponent() const
{
	return ASC;
}
void AMobaMiladyDroneActor::BeginPlay()
{
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	Model->SetWorldScale3D(FVector(1.45));
	SetActorTickEnabled(HasAuthority());
	UMobaCuePalette::DisplayActorCue(ASC, FlightEffect.GetDefaultObject(), true);
}
void AMobaMiladyDroneActor::Launch(float Range, bool bChild, float Power)
{
	Remaining = Range;
	bFragment = bChild;
	Speed = bChild ? 830 : 650;
	Damage = Power;
	GetWorldTimerManager().SetTimer(PulseTimer, this, &AMobaMiladyDroneActor::Pulse, .25f, true, bChild ? .08f : .2f);
	SetLifeSpan(Range / Speed + .1f);
}
void AMobaMiladyDroneActor::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!HasAuthority())
		return;
	auto* Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !Hero->GetAbilitySystemComponent() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		Destroy();
		return;
	}
	float Step = FMath::Min(Remaining, Speed * Delta);
	SetActorLocation(GetActorLocation() + GetActorForwardVector() * Step);
	Remaining -= Step;
	if (Remaining <= 0)
		Destroy();
}
void AMobaMiladyDroneActor::Pulse()
{
	auto* Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !HasAuthority())
		return;
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector Point = GetActorLocation() - FVector(0, 0, 130);
	GetWorld()->OverlapMultiByObjectType(Hits, Point, FQuat::Identity, Objects, FCollisionShape::MakeSphere(160));
	++PulseIndex;
	TSet<AActor*> Once;
	AActor* Best = nullptr;
	for (const auto& Hit : Hits)
	{
		auto* Enemy = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Hero, Enemy) || Once.Contains(Enemy) ||
		    !UMobaVisionSubsystem::CanSee(Hero, Enemy))
			continue;
		Once.Add(Enemy);
		if (!bFragment)
		{
			if (!Best || Enemy->IsA<AMobaHeroCharacter>() ||
			    (!Best->IsA<AMobaHeroCharacter>() && FVector::DistSquared(Point, Enemy->GetActorLocation()) <
			                                             FVector::DistSquared(Point, Best->GetActorLocation())))
				Best = Enemy;
			continue;
		}
		if (!Hero->DamageEnemy(Enemy, Damage) || !Contacts)
			continue;
		auto& Contact = Contacts->FindOrAdd(Enemy);
		if (Contact.Pulse != PulseIndex)
			Contact = {PulseIndex, 0};
		Contact.Mask |= FragmentBit;
		if (Contact.Mask == 3 && Slow && UMobaGameplayAbility::CanApplyCrowdControl(Enemy))
		{
			auto* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
			Target->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(MobaTags::State_Debuff_MiladySlow));
			Target->ApplyGameplayEffectToSelf(Slow.GetDefaultObject(), 1,
			                                  Hero->GetAbilitySystemComponent()->MakeEffectContext());
		}
	}
	++Scan.Serial;
	Scan.Point = Best ? Best->GetActorLocation() : Point - FVector(0, 0, 80);
	if (GetNetMode() != NM_DedicatedServer)
		OnRep_Scan();
	ForceNetUpdate();
	if (!Best)
		return;
	if (StrafeHitCount == 2)
	{
		float Power = 140 + .14f * Hero->GetAttributeSet()->GetAbilityPower();
		if (auto* Shot = AMobaProjectileBase::Launch(*Hero, Missile, GetActorLocation(), GetActorForwardVector(), Best,
		                                             Hero->DamageEffect, Power))
		{
			Shot->SetMagic();
			StrafeHitCount = 0;
		}
	}
	else if (Hero->DamageEnemy(Best, Damage))
		++StrafeHitCount;
}
void AMobaMiladyDroneActor::Split()
{
	if (!HasAuthority() || bFragment || Remaining < 10)
		return;
	auto SharedContacts = MakeShared<FContacts>();
	for (float Yaw : {-18.f, 18.f})
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.Instigator = GetInstigator();
		auto* Part = GetWorld()->SpawnActor<AMobaMiladyDroneActor>(GetClass(), GetActorLocation(),
		                                                           GetActorRotation() + FRotator(0, Yaw, 0), Params);
		if (!Part)
			continue;
		auto* Hero = CastChecked<AMobaMilady>(GetOwner());
		const int32 Rank = UMobaGameplayAbility::GetSkillRankForHeroLevel(
		    UMobaGameplayAbility::HeroLevel(Hero->GetAbilitySystemComponent()), false);
		Part->FragmentBit = Yaw < 0 ? 1 : 2;
		Part->Launch(Remaining, true, 80 + 12 * (Rank - 1) + .06f * Hero->GetAttributeSet()->GetAbilityPower());
		Part->Contacts = SharedContacts;
	}
	Destroy();
}
void AMobaMiladyDroneActor::EndPlay(const EEndPlayReason::Type Reason)
{
	UMobaCuePalette::DisplayActorCue(ASC, FlightEffect.GetDefaultObject(), false);
	GetWorldTimerManager().ClearTimer(PulseTimer);
	if (HasAuthority() && !bFragment)
		if (auto* Hero = Cast<AMobaMilady>(GetOwner()))
			Hero->DroneEnded(this);
	Super::EndPlay(Reason);
}
