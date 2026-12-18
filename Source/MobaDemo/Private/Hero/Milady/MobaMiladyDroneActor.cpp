#include "Hero/Milady/MobaMiladyDroneActor.h"
#include "Combat/MobaCollision.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaVolumeFX.h"
#include "EngineUtils.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Animation/AnimMontage.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Presentation/MobaCuePalette.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"
#include "Presentation/MobaSlashArc.h"
#include "Net/UnrealNetwork.h"
#include "Materials/MaterialInstanceDynamic.h"

void AMobaMiladyDroneActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaMiladyDroneActor, Scan);
	DOREPLIFETIME_CONDITION(AMobaMiladyDroneActor, FlightEnd, COND_InitialOnly);
}
void AMobaMiladyDroneActor::OnRep_Scan()
{
	if (FadeAlpha < .05f)
		return;
	LastShotTime = GetWorld()->GetTimeSeconds();
	AMobaSlashArc::DroneBeam(*this, Scan.Point, FadeAlpha);
}

#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Vision/MobaVision.h"

AMobaMiladyDroneActor::AMobaMiladyDroneActor()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(40);
	PrimaryActorTick.bCanEverTick = true;
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetReceivesDecals(false);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCanEverAffectNavigation(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FlightRoot")));
	Model->SetupAttachment(RootComponent);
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
	const bool bHeadless = GetNetMode() == NM_DedicatedServer;
	if (bHeadless)
	{
		Model->DestroyComponent();
		Model = nullptr;
	}
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	if (bHeadless)
		return;
	// Only the second new wing has a sibling that has already begun play.
	for (TActorIterator<AMobaMiladyDroneActor> It(GetWorld()); It; ++It)
		if (*It != this && It->HasActorBegunPlay() && It->GetOwner() == GetOwner() &&
		    It->FlightEnd.Equals(FlightEnd, 3) && It->GetGameTimeSinceCreation() < .1f)
		{
			UMobaBattleAudio::Play(this, "Split", .65f);
			AMobaSlashArc::Discharge(*this, GetActorLocation(), 128, AMobaSlashArc::ELight::Tempest, .32f);
			AMobaSlashArc::Illuminate(*this, GetActorLocation(), GetActorForwardVector(),
			                          AMobaSlashArc::ELight::Sun, 1.03f);
			break;
		}
	if (FlightMaterial)
		for (int32 I = 0; I < Model->GetNumMaterials(); ++I)
			if (auto* MID = Model->CreateDynamicMaterialInstance(I, FlightMaterial))
				FadeMaterials.Add(MID);
	Model->SetWorldScale3D(FVector(1.45));
	RestRotation = Model->GetRelativeRotation();
	UMobaCuePalette::DisplayActorCue(ASC, FlightEffect.GetDefaultObject(), true);
}
void AMobaMiladyDroneActor::Launch(float Range, bool bChild, float Power)
{
	FlightForward = GetActorForwardVector().GetSafeNormal2D();
	if (FlightForward.IsNearlyZero())
		FlightForward = FVector::ForwardVector;
	FlightRight = FVector::CrossProduct(FVector::UpVector, FlightForward).GetSafeNormal2D();
	Remaining = Range;
	bFragment = bChild;
	Speed = 650;
	FragmentRange = Range;
	FlightEnd = GetActorLocation() + FlightForward * Range;
	Damage = Power;
	GetWorldTimerManager().SetTimer(PulseTimer, this, &AMobaMiladyDroneActor::Pulse, .25f, true, bChild ? .08f : .2f);
	SetLifeSpan(Range / Speed + .1f);
}
void AMobaMiladyDroneActor::Tick(float Delta)
{
	Super::Tick(Delta);
	if (GetNetMode() != NM_DedicatedServer)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		const float Left = FVector::Dist2D(GetActorLocation(), FlightEnd);
		FadeAlpha = FMath::SmoothStep(0.f, 170.f, Left);
		// The two fragments share an owner and endpoint. Emit one pulse on convergence.
		if (!bConvergencePlayed && Left < 138 && Left > 8)
			for (TActorIterator<AMobaMiladyDroneActor> It(GetWorld()); It; ++It)
				if (*It != this && It->GetOwner() == GetOwner() && It->FlightEnd.Equals(FlightEnd, 3) &&
				    FVector::Dist2D(GetActorLocation(), It->GetActorLocation()) < 52)
				{
					bConvergencePlayed = It->bConvergencePlayed = true;
					UMobaBattleAudio::Play(this, "Merge", .5f);
					AMobaSlashArc::Discharge(*this, GetActorLocation(), 145, AMobaSlashArc::ELight::Amethyst, .26f);
					AMobaVolumeFX::Create(this, "Merge", (GetActorLocation()+It->GetActorLocation())*.5,
					                      GetActorRotation(), .3f);
					break;
				}
		for (auto& MID : FadeMaterials)
			MID->SetScalarParameterValue(TEXT("FadeAlpha"), FadeAlpha);
		const double Shot = FMath::Clamp((Now - LastShotTime) / .18, 0., 1.);
		Model->SetRelativeLocationAndRotation(FVector(0, 0, 6 * FMath::Sin(Now * 11)),
		                                      RestRotation + FRotator(-8 * FMath::Sin(PI * Shot), 0, 0));
	}
	if (!HasAuthority())
		return;
	auto* Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !Hero->GetAbilitySystemComponent() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		Destroy();
		return;
	}
	const float Step = FMath::Min(Remaining, Speed * Delta);
	FVector MoveDelta = FlightForward * Step;
	if (bFragment)
	{
		const float Left = Remaining - Step;
		const float Travelled = FragmentRange - Left;
		const float Width =
		    95.f * FMath::SmoothStep(0.f, FMath::Min(117.f, FragmentRange * .45f), Travelled) *
		    FMath::SmoothStep(FMath::Min(145.f, FragmentRange * .1f), FMath::Min(333.f, FragmentRange * .55f), Left);
		MoveDelta += FlightRight * (LateralSign * (Width - LateralOffset));
		LateralOffset = Width;
	}
	SetActorLocation(GetActorLocation() + MoveDelta);
	if (!MoveDelta.IsNearlyZero())
		SetActorRotation(MoveDelta.GetSafeNormal2D().Rotation());
	Remaining -= Step;
	if (Remaining <= 0.f)
	{
		GetWorldTimerManager().ClearTimer(PulseTimer);
		ForceNetUpdate();
		SetActorTickEnabled(false);
		SetLifeSpan(.065f);
	}
}
void AMobaMiladyDroneActor::Pulse()
{
	auto* Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !HasAuthority())
		return;
	TArray<FOverlapResult> Hits;
	const auto Objects = MobaCollision::CombatUnitObjects();
	const FVector Point = GetActorLocation() - FVector(0, 0, 130);
	GetWorld()->OverlapMultiByObjectType(Hits, Point, FQuat::Identity, Objects, FCollisionShape::MakeSphere(160));
	TArray<AActor*> Targets;
	AActor* Best = nullptr;
	for (const auto& Hit : Hits)
	{
		auto* Enemy = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Hero, Enemy) || Targets.Contains(Enemy) ||
		    !UMobaVisionSubsystem::CanSee(Hero, Enemy))
			continue;
		Targets.Add(Enemy);
		if (!Best || Enemy->IsA<AMobaHeroCharacter>() ||
		    (!Best->IsA<AMobaHeroCharacter>() && FVector::DistSquared(Point, Enemy->GetActorLocation()) <
		                                             FVector::DistSquared(Point, Best->GetActorLocation())))
			Best = Enemy;
	}
	++Scan.Serial;
	Scan.Point = Best ? Best->GetActorLocation() : Point - FVector(0, 0, 80);
	if (GetNetMode() != NM_DedicatedServer)
		OnRep_Scan();
	ForceNetUpdate();
	if (bFragment)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		for (AActor* Enemy : Targets)
		{
			if (!Hero->DamageEnemy(Enemy, Damage) || !Contacts)
				continue;
			auto& Contact = Contacts->FindOrAdd(Enemy);
			if (Now - Contact.LastTime > 0.15)
				Contact = {Now, 0};
			Contact.LastTime = Now;
			Contact.Mask |= FragmentBit;
			if (Contact.Mask == 3 && Slow && UMobaGameplayAbility::CanApplyCrowdControl(Enemy))
			{
				auto* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
				Target->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(MobaTags::State_Debuff_MiladySlow));
				Target->ApplyGameplayEffectToSelf(Slow.GetDefaultObject(), 1,
				                                  Hero->GetAbilitySystemComponent()->MakeEffectContext());
			}
		}
		return;
	}
	if (!Best)
		return;
	if (StrafeHitCount == 2)
	{
		float Power = 140 + .14f * Hero->GetAttributeSet()->GetAbilityPower();
		if (auto* Shot = AMobaProjectileBase::Launch(*Hero, Missile, GetActorLocation(), FlightForward, Best,
		                                             Hero->DamageEffect, Power))
		{
			Shot->SetMagic();
			StrafeHitCount = 0;
		}
	}
	else
	{
		bool bDamagedAny = false;
		for (AActor* Enemy : Targets)
		{
			if (Hero->DamageEnemy(Enemy, Damage))
				bDamagedAny = true;
		}
		if (bDamagedAny)
			++StrafeHitCount;
	}
}
void AMobaMiladyDroneActor::Split()
{
	if (!HasAuthority() || bFragment || Remaining < 10)
		return;
	if (auto* OwnerHero = Cast<AMobaMilady>(GetOwner()); OwnerHero && OwnerHero->SplitGesture)
		OwnerHero->Stage(OwnerHero->SplitGesture);
	auto SharedContacts = MakeShared<FContacts>();
	const FVector BaseForward =
	    FlightForward.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : FlightForward;
	const FVector BaseRight = FVector::CrossProduct(FVector::UpVector, BaseForward).GetSafeNormal2D();
	for (float Sign : {-1.f, 1.f})
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.Instigator = GetInstigator();
		const FRotator InitialRot = (BaseForward + BaseRight * (Sign * 0.55f)).Rotation();
		auto* Part = GetWorld()->SpawnActor<AMobaMiladyDroneActor>(GetClass(), GetActorLocation(), InitialRot, Params);
		if (!Part)
			continue;
		auto* Hero = CastChecked<AMobaMilady>(GetOwner());
		const int32 Rank = UMobaGameplayAbility::GetSkillRankForHeroLevel(
		    UMobaGameplayAbility::HeroLevel(Hero->GetAbilitySystemComponent()), false);
		Part->FragmentBit = Sign < 0.f ? 1 : 2;
		Part->Launch(Remaining, true, 80 + 12 * (Rank - 1) + .06f * Hero->GetAttributeSet()->GetAbilityPower());
		Part->FlightForward = BaseForward;
		Part->FlightRight = BaseRight;
		Part->LateralSign = Sign;
		Part->LateralOffset = 0.f;
		Part->FlightEnd = FlightEnd;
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
