#include "Structure/MobaNexusActor.h"
#include "Vision/MobaVision.h"
#include "Components/CapsuleComponent.h"
#include "MobaGameplayTags.h"

AMobaNexusActor::AMobaNexusActor()
{
	Vision->VisionRadius=1200.f;
	UnitTypeTag = MobaTags::Unit_Structure_Nexus;
	Collision->InitCapsuleSize(125.f, 195.f);
}
