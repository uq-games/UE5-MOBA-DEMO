#include "Presentation/MobaGCN_Neutral.h"
#include "Particles/ParticleSystemComponent.h"

AMobaGCN_Neutral::AMobaGCN_Neutral(const FObjectInitializer& Init) : Super(Init)
{
	bAutoDestroyOnRemove = true;
	Aura = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("Aura"));
	Aura->SetAutoActivate(false);
	SetRootComponent(Aura);
}
bool AMobaGCN_Neutral::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	if (!IsValid(Target) || GetNetMode() == NM_DedicatedServer)
		return false;
	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Aura->Activate(true);
	return true;
}
bool AMobaGCN_Neutral::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	Aura->Deactivate();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	return true;
}
