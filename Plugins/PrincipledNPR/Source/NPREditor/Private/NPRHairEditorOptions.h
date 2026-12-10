#pragma once

#include "NPRHairParameters.h"
#include "NPRStyleProfile.h"
#include "NPRHairEditorOptions.generated.h"

UCLASS()
class UNPRHairEditorOptions : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Hair Model")
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;

    UPROPERTY(EditAnywhere, Category="Hair Principled Parameters", meta=(ShowOnlyInnerProperties))
    FNPRHairParameters Parameters;
};
