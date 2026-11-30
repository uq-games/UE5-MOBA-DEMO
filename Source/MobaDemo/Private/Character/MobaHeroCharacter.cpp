#include "Character/MobaHeroCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Camera/CameraComponent.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"

AMobaHeroCharacter::AMobaHeroCharacter()
{
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
		MoveComp->bConstrainToPlane = true;
		MoveComp->bSnapToPlaneAtStart = true;
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 1350.0f;
	CameraBoom->SetRelativeRotation(FRotator(-55.0f, -90.0f, 0.0f));
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;

	TopDownCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));
	TopDownCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCamera->bUsePawnControlRotation = false;
}

void AMobaHeroCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	AMobaPlayerState* PS = GetPlayerState<AMobaPlayerState>();
	if (!IsValid(PS))
	{
		return;
	}

	UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(PS->GetAbilitySystemComponent());
	UMobaAttributeSet* AS = PS->GetAttributeSet();

	if (IsValid(AS))
	{
		AttributeSet = AS;
	}

	if (IsValid(ASC))
	{
		AbilitySystemComponent = ASC;
		AbilitySystemComponent->InitAbilityActorInfo(PS, this);
	}

	BindAttributeCallbacks();
	InitializeDefaultAttributes();
}

void AMobaHeroCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	AMobaPlayerState* PS = GetPlayerState<AMobaPlayerState>();
	if (!IsValid(PS))
	{
		return;
	}

	UMobaAbilitySystemComponent* ASC = Cast<UMobaAbilitySystemComponent>(PS->GetAbilitySystemComponent());
	UMobaAttributeSet* AS = PS->GetAttributeSet();

	if (IsValid(AS))
	{
		AttributeSet = AS;
	}

	if (IsValid(ASC))
	{
		AbilitySystemComponent = ASC;
		AbilitySystemComponent->InitAbilityActorInfo(PS, this);
	}

	BindAttributeCallbacks();
}

void AMobaHeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// TODO(USER): 解绑挂在 PlayerState ASC 上的属性变化委托
	// [执行环境] Server 与 Client（HeroCharacter 销毁或离开关卡时触发）
	// [为什么要解绑] ASC 挂载在 AMobaPlayerState 上，生命周期长于死亡销毁的 HeroCharacter；显式解绑可保持委托列表干净，避免生命周期残留问题。
	// [实现步骤]
	// 1. 校验 AbilitySystemComponent.IsValid() && MoveSpeedChangedDelegateHandle.IsValid()。
	// 2. 调用 AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute()).Remove(MoveSpeedChangedDelegateHandle)。
	// 3. 调用 MoveSpeedChangedDelegateHandle.Reset() 重置句柄。

	Super::EndPlay(EndPlayReason);
}

void AMobaHeroCharacter::AdjustCameraZoom(float AxisValue)
{
	if (!IsValid(CameraBoom) || FMath::IsNearlyZero(AxisValue))
	{
		return;
	}

	const float NewArmLength = CameraBoom->TargetArmLength - (AxisValue * CameraZoomStep);
	CameraBoom->TargetArmLength = FMath::Clamp(NewArmLength, MinCameraZoomLength, MaxCameraZoomLength);
}

void AMobaHeroCharacter::InitializeDefaultAttributes()
{
	// TODO(USER): 服务端应用初始属性 Instant GameplayEffect
	// [执行环境] 仅 Dedicated Server（必须检查 HasAuthority()）
	// [实现步骤]
	// 1. 校验 HasAuthority()、!bAttributesInitialized、AbilitySystemComponent.IsValid() 以及 IsValid(DefaultAttributesEffect)，任意不满足直接 return。
	// 2. 通过 AbilitySystemComponent->MakeEffectContext() 创建 FGameplayEffectContextHandle，并调用 ContextHandle.AddSourceObject(this)。
	// 3. 通过 AbilitySystemComponent->MakeOutgoingSpec(DefaultAttributesEffect, 1.0f, ContextHandle) 生成 FGameplayEffectSpecHandle。
	// 4. 校验 SpecHandle.IsValid() 后，调用 AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get())。
	// 5. 将 bAttributesInitialized 置为 true，防止英雄复活重新 Possess 时重复覆盖属性。
}

void AMobaHeroCharacter::BindAttributeCallbacks()
{
	// TODO(USER): 双端绑定 MoveSpeed 属性变化回调并同步初始 MaxWalkSpeed
	// [执行环境] Server（PossessedBy）与 Client（OnRep_PlayerState）均需执行
	// [为什么必须双端同步] UCharacterMovementComponent 依赖双端一致的 MaxWalkSpeed 进行移动预测；若只改服务端不改客户端，客户端移动会持续触发位置回拉（ClientAdjustPosition）。
	// [实现步骤]
	// 1. 校验 AbilitySystemComponent.IsValid()、AttributeSet.IsValid() 且 !MoveSpeedChangedDelegateHandle.IsValid()（防止重复绑定）。
	// 2. 绑定移速属性变化委托，并将返回的 FDelegateHandle 存入 MoveSpeedChangedDelegateHandle：
	//    使用 AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute()).AddUObject(...) 绑定到 OnMoveSpeedChanged。
	// 3. 同步初始移速：若 AttributeSet->GetMoveSpeed() > 0.0f 且 GetCharacterMovement() 有效，立刻将 MaxWalkSpeed 设为 AttributeSet->GetMoveSpeed()（防止网络同步值早于绑定到达）。
}

void AMobaHeroCharacter::OnMoveSpeedChanged(const FOnAttributeChangeData& Data)
{
	// TODO(USER): 响应 GAS MoveSpeed 变更，同步更新 CharacterMovement->MaxWalkSpeed
	// [执行环境] Server 与 Client（由 ASC 属性变化委托触发）
	// [实现步骤]
	// 1. 获取 UCharacterMovementComponent* MoveComp = GetCharacterMovement() 并校验 IsValid(MoveComp)。
	// 2. 将 MoveComp->MaxWalkSpeed 设置为 FMath::Max(Data.NewValue, 0.0f)。
}
