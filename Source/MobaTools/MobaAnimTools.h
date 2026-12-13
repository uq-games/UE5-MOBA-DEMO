#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MobaAnimTools.generated.h"

UCLASS()
class MOBATOOLS_API UMobaAnimTools : public UBlueprintFunctionLibrary
{
 GENERATED_BODY()
public:
 UFUNCTION(BlueprintCallable,Category="MobaEditor")
 static bool ConfigureLocomotion(class UAnimBlueprint* Blueprint,class UAnimSequence* Idle,class UAnimSequence* Jog);
 UFUNCTION(BlueprintCallable,Category="MobaEditor")
 static void ClickWidget(class UButton* Button);
};
