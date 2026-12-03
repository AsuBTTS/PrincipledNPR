#pragma once

#include "CoreMinimal.h"
#include "NPRMatCapParameters.h"
#include "NPRStyleProfile.h"
#include "NPRMatCapEditorOptions.generated.h"

UCLASS(Transient)
class UNPRMatCapEditorOptions : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="风格", meta=(DisplayName="Style Profile"))
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;

    UPROPERTY(EditAnywhere, Category="风格", meta=(DisplayName="材质类别"))
    ENPRMaterialKind MaterialKind = ENPRMaterialKind::Generic;

    UPROPERTY(EditAnywhere, Category="MatCap", meta=(ShowOnlyInnerProperties))
    FNPRMatCapParameters Parameters;
};
