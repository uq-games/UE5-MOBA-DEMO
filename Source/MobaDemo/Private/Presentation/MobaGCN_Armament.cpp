#include "Presentation/MobaGCN_Armament.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaStatusTimeline.h"

AMobaGCN_Armament::AMobaGCN_Armament(const FObjectInitializer& Init) : Super(Init)
{
	bAutoDestroyOnRemove = true;
	bAutoAttachToOwner = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}

UStaticMeshComponent* AMobaGCN_Armament::FindPart(const AActor& Target, FName Part)
{
	const auto* Pawn = Cast<ACharacter>(&Target);
	if (!Pawn || !Pawn->GetMesh())
		return nullptr;
	for (USceneComponent* Component : Pawn->GetMesh()->GetAttachChildren())
	{
		if (auto* Piece = Cast<UStaticMeshComponent>(Component); IsValid(Piece) && Piece->ComponentHasTag("HandGrip"))
		{
			if (Piece->ComponentHasTag(Part))
				return Piece;
			for (USceneComponent* Child : Piece->GetAttachChildren())
				if (auto* Detail = Cast<UStaticMeshComponent>(Child); IsValid(Detail) && Detail->ComponentHasTag(Part))
					return Detail;
		}
	}
	return nullptr;
}

UStaticMeshComponent* AMobaGCN_Armament::Add(UStaticMesh* Asset, USceneComponent* Parent, FName Socket,
                                            FName Kind, const FTransform& Local)
{
	if (!Asset || !IsValid(Parent) || (!Socket.IsNone() && !Parent->DoesSocketExist(Socket)))
		return nullptr;
	auto* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(false);
	Part->SetReceivesDecals(false);
	Part->SetStaticMesh(Asset);
	Part->ComponentTags.Add(Kind);
	Part->SetupAttachment(Parent, Socket);
	Part->SetRelativeTransform(Local);
	Part->RegisterComponent();
	Parts.Add(Part);
	return Part;
}

bool AMobaGCN_Armament::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Target);
	if (!IsValid(Hero) || GetNetMode() == NM_DedicatedServer || !Hero->GetMesh())
		return false;
	if (Carrier.Get() == Hero && !Parts.IsEmpty())
		return true;
	Retire();
	Carrier = Hero;
	auto* Mesh = Hero->GetMesh();
	if (Shaft)
	{
		auto* Body = Add(Shaft, Mesh, "hand_r", "HandGrip", Grip.LocalFrame());
		if (!Body)
			return false;
		Finish = Body->CreateDynamicMaterialInstance(0);
		const FTransform Mount(FVector(0, 0, CrownHeight));
		Crystal = Add(Gem, Body, NAME_None, "FocusCrystal", Mount);
		Orbit = Add(Halo, Body, NAME_None, "StarDial", Mount);
		BladeLight = Add(Edge, Body, NAME_None, "FateEdge", FTransform::Identity);
	}
	else if (Edge)
	{
		auto* Front = Add(Edge, Mesh, "weapon_D_r", "EmberFront", FTransform(FrontSocketOffset));
		auto* Rear = Add(Edge, Mesh, "weapon_r", "EmberRear", FTransform(FRotator(0, 180, 0), RearSocketOffset));
		if (!Front || !Rear)
		{
			Retire();
			return false;
		}
		Heat = Front->CreateDynamicMaterialInstance(0);
		if (Heat)
			Rear->SetMaterial(0, Heat);
	}
	SetActorTickEnabled(true);
	UpdateStyle(0);
	return !Parts.IsEmpty();
}

void AMobaGCN_Armament::UpdateStyle(float Delta)
{
	auto* Hero = Carrier.Get();
	const auto* Mesh = Hero ? Hero->GetMesh() : nullptr;
	const auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
	const bool bShow = Mesh && ASC && !Hero->IsDead() && Mesh->IsVisible() && UMobaStatusTimeline::Visible(Hero);
	if (IsHidden() == bShow)
		SetActorHiddenInGame(!bShow);
	if (!bShow)
	{
		Trail = {};
		return;
	}
	if (Delta > 0)
		Trail.Sample(*Hero);

	Age += Delta;
	if (Heat)
	{
		const auto* Stats = Hero->GetAttributeSet();
		const float Power = Stats ? Stats->GetEnergy() : 0;
		const bool bReady = ASC->HasMatchingGameplayTag(MobaTags::State_Buff_LiuErEnhancedAttack);
		const int32 NewLevel = bReady ? 3 : Power >= 60 ? 2 : Power >= 30 ? 1 : 0;
		if (Level != NewLevel)
		{
			Level = NewLevel;
			Heat->SetScalarParameterValue("Power", Level);
			const float Width = Level == 3 ? 1.81f : Level == 2 ? 1.27f : .82f;
			const float Length = Level == 3 ? 1.64f : Level == 2 ? 1.19f : .78f;
			for (auto& Part : Parts)
			{
				Part->SetRelativeScale3D(FVector(Width, Length, Width));
				Part->SetVisibility(Level > 0);
			}
		}
		return;
	}

	const bool bMelee = BladeLight && ASC->HasMatchingGameplayTag(MobaTags::State_Form_Melee);
	if (Level != int32(bMelee))
	{
		Level = int32(bMelee);
		if (Finish)
			Finish->SetScalarParameterValue("Charge", Level);
		if (BladeLight)
			BladeLight->SetVisibility(bMelee);
		if (Crystal)
			Crystal->SetVisibility(!bMelee);
		if (Orbit)
			Orbit->SetVisibility(!bMelee);
	}
	if (Crystal && !bMelee)
		Crystal->SetRelativeLocationAndRotation(FVector(0, 0, CrownHeight + 1.35f * FMath::Sin(3.8f * Age)),
		                                        FRotator(0, Age * 58.f, 0));
	if (Orbit && !bMelee)
		Orbit->SetRelativeRotation(FRotator(18, -Age * 54.f, 22));
}

void AMobaGCN_Armament::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateStyle(DeltaSeconds);
}

void AMobaGCN_Armament::Retire()
{
	SetActorTickEnabled(false);
	for (auto& Part : Parts)
		if (IsValid(Part))
			Part->DestroyComponent();
	Parts.Reset();
	Crystal = Orbit = BladeLight = nullptr;
	Finish = Heat = nullptr;
	Carrier.Reset();
	Trail = {};
	Level = INDEX_NONE;
	Age = 0;
}

bool AMobaGCN_Armament::Recycle()
{
	Retire();
	return Super::Recycle();
}

void AMobaGCN_Armament::EndPlay(const EEndPlayReason::Type Reason)
{
	Retire();
	Super::EndPlay(Reason);
}

bool AMobaGCN_Armament::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	Retire();
	return true;
}
