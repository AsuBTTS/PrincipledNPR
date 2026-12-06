#pragma once

#include "CoreMinimal.h"
#include "NPREyeBinding.h"
#include "NPRStyleProfile.h"
#include "NPREyeEditorOptions.generated.h"

UCLASS(Transient)
class UNPREyeEditorOptions : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="风格", meta=(DisplayName="Style Profile"))
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;

    UPROPERTY(EditAnywhere, Category="角色绑定", meta=(ShowOnlyInnerProperties))
    FNPREyeFrame Frame;

    UPROPERTY(EditAnywhere, Category="Eye", meta=(ShowOnlyInnerProperties))
    FNPREyeParameters Parameters;

    UPROPERTY()
    TSet<FName> ExplicitFields;
};
