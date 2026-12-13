#include "Structure/MobaNexusActor.h"
#include "Components/CapsuleComponent.h"
#include "MobaGameplayTags.h"

AMobaNexusActor::AMobaNexusActor()
{
	UnitTypeTag = MobaTags::Unit_Structure_Nexus;
	Collision->InitCapsuleSize(220.f, 300.f);
}
