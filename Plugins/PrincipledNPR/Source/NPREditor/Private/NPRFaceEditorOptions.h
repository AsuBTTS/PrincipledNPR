#pragma once

#include "CoreMinimal.h"
#include "NPRFaceBinding.h"
#include "NPRFaceDistanceAtlas.h"
#include "UObject/Object.h"
#include "NPRFaceEditorOptions.generated.h"

UCLASS(Transient)
class UNPRFaceEditorOptions : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Face 风格")
    TObjectPtr<UNPRStyleProfile> Profile;

    UPROPERTY(EditAnywhere, Category="头部与主灯")
    FName HeadSocketOrBone;

    UPROPERTY(EditAnywhere, Category="头部与主灯")
    FTransform HeadFrame = FTransform::Identity;

    UPROPERTY(EditAnywhere, Category="头部与主灯")
    TObjectPtr<ADirectionalLight> KeyLight;

    UPROPERTY(EditAnywhere, Category="头部与主灯")
    FVector FallbackLight = FVector::ForwardVector;

    UPROPERTY(EditAnywhere, Category="Shadow Field")
    FName PoseA;

    UPROPERTY(EditAnywhere, Category="Shadow Field")
    FName PoseB;

    UPROPERTY(EditAnywhere, Category="调试")
    ENPRFaceDebugView DebugView = ENPRFaceDebugView::Beauty;

    UPROPERTY(EditAnywhere, Category="Face Principled Parameters", meta=(ShowOnlyInnerProperties))
    FNPRFaceParameters Parameters;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙")
    FNPRFaceDistanceGrid BakeGrid;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙")
    FIntPoint BakeResolution = FIntPoint(192, 192);

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙", meta=(DisplayName="第二姿态角色（可选）",
        ToolTip="选择关卡中的另一个角色。它必须使用同一个骨骼网格与材质槽，并已摆好第二姿态。"))
    TObjectPtr<AActor> SecondBakeActor;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙")
    bool bUseFrontmostUV = false;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙", meta=(ClampMin="0", ClampMax="0.1", DisplayName="拐角圆顺半径（UV）"))
    float CornerRoundingUV = 0.040f;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙")
    TArray<TObjectPtr<UTexture2D>> PaintedMasks;

    UPROPERTY(EditAnywhere, Category="Multi-SDF 烘焙")
    TObjectPtr<UTexture2D> PaintedReceiver;

    UPROPERTY()
    TSet<FName> LocalFields;
};
