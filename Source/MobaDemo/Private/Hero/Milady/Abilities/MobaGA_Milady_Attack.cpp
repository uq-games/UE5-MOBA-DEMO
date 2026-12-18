#include "Hero/Milady/Abilities/MobaGA_Milady_Attack.h"
#include "Combat/MobaProjectileBase.h"

void UMobaGA_Milady_Attack::ResolveHit_Implementation(AActor* Source)
{
	LaunchBasicProjectile(Source, ProjectileClass, AttackRange, MuzzleOffset);
}
