#include "Structure/MobaNexusActor.h"
#include "Vision/MobaVision.h"
#include "Components/CapsuleComponent.h"
#include "MobaGameplayTags.h"

AMobaNexusActor::AMobaNexusActor()
{
	Vision->VisionRadius = 1200.f;
	AttackRange = 820.f;
	AttackInterval = .95f;
	BaseAttackDamage = 155.f;
	MuzzleOffset = FVector(0, 0, 315);
	UnitTypeTag = MobaTags::Unit_Structure_Nexus;
	Collision->InitCapsuleSize(125.f, 195.f);
}
