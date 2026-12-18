#include "AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.h"
#include "Combat/MobaProjectileBase.h"

void UMobaGA_RangedProjectileAttack::ResolveHit_Implementation(AActor* Source)
{
	LaunchBasicProjectile(Source, ProjectileClass, AttackRange, MuzzleOffset);
}
