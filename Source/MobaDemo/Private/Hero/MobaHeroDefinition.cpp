#include "Hero/MobaHeroDefinition.h"
#include "GameFramework/Pawn.h"

void UMobaHeroAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const auto *Pawn = TryGetPawnOwner();
	bMoving = Pawn && Pawn->GetVelocity().SizeSquared2D() > 100.f;
}
