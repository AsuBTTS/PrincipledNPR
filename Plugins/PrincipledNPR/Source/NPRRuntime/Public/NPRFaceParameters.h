#pragma once

#include "CoreMinimal.h"
#include "NPRFaceParameters.generated.h"

class UTexture2D;
class UNPRFaceDistanceAtlas;

UENUM(BlueprintType)
enum class ENPRFaceNormalProxy : uint8
{
    Original,
    Sphere,
    Ellipsoid,
    Custom
};

UENUM(BlueprintType)
enum class ENPRFaceSingleContract : uint8
{
    AngleThreshold,
    UVDistance
};

UENUM(BlueprintType)
enum class ENPRFaceSkinMode : uint8
{
    WrapDiffuse,
    Burley,
    Native
};

UENUM(BlueprintType)
enum class ENPRFacePreset : uint8
{
    Texture,
    Normal,
    SDF,
    MultiSDF,
    Hybrid,
    SkinLit
};

/** Shared artistic values for Face. Model calibration and selected light belong to the slot binding. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRFaceParameters
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="启用纹理"))
    bool bEnableTexture = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="纹理权重", ClampMin="0", ClampMax="1", EditCondition="bEnableTexture", EditConditionHides))
    float TextureWeight = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="启用法线修正"))
    bool bEnableNormal = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="法线修正权重", ClampMin="0", ClampMax="1", EditCondition="bEnableNormal", EditConditionHides))
    float NormalWeight = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="启用单方向阴影"))
    bool bEnableSingle = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="单方向阴影权重", ClampMin="0", ClampMax="1", EditCondition="bEnableSingle", EditConditionHides))
    float SingleWeight = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Multi-SDF", meta=(DisplayName="启用多方向阴影"))
    bool bEnableMulti = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Multi-SDF", meta=(DisplayName="多方向阴影权重", ClampMin="0", ClampMax="1", EditCondition="bEnableMulti", EditConditionHides))
    float MultiWeight = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="启用皮肤散射"))
    bool bEnableSkin = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="皮肤散射权重", ClampMin="0", ClampMax="1", EditCondition="bEnableSkin", EditConditionHides))
    float SkinWeight = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="底色贴图", EditCondition="bEnableTexture", EditConditionHides))
    TObjectPtr<UTexture2D> BaseMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="手绘阴影", EditCondition="bEnableTexture", EditConditionHides))
    TObjectPtr<UTexture2D> PaintMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="局部染色遮罩", EditCondition="bEnableTexture", EditConditionHides))
    TObjectPtr<UTexture2D> TintMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="环境遮蔽遮罩", EditCondition="bEnableTexture", EditConditionHides))
    TObjectPtr<UTexture2D> AOMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="局部结构遮罩", EditCondition="bEnableTexture", EditConditionHides))
    TObjectPtr<UTexture2D> StructureMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="纹理 UV 通道", ClampMin="0", ClampMax="7", EditCondition="bEnableTexture", EditConditionHides))
    int32 TextureUVChannel = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="纹理 UV 缩放", EditCondition="bEnableTexture", EditConditionHides))
    FVector2D TextureUVScale = FVector2D(1.0, 1.0);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="纹理 UV 偏移", EditCondition="bEnableTexture", EditConditionHides))
    FVector2D TextureUVOffset = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理输入", meta=(DisplayName="手绘阴影强度", ClampMin="0", ClampMax="1", EditCondition="bEnableTexture", EditConditionHides))
    float PaintStrength = 0.55f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="法线代理", EditCondition="bEnableNormal", EditConditionHides))
    ENPRFaceNormalProxy NormalProxy = ENPRFaceNormalProxy::Original;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="代理中心", EditCondition="bEnableNormal", EditConditionHides, Units="cm"))
    FVector ProxyCenter = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="椭球半径", EditCondition="bEnableNormal && NormalProxy == ENPRFaceNormalProxy::Ellipsoid", EditConditionHides, Units="cm"))
    FVector ProxyRadii = FVector(8.0, 7.0, 10.0);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="自定义法线图", EditCondition="bEnableNormal && NormalProxy == ENPRFaceNormalProxy::Custom", EditConditionHides))
    TObjectPtr<UTexture2D> CustomNormal = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="漫反射重定向", ClampMin="0", ClampMax="1", EditCondition="bEnableNormal", EditConditionHides))
    float DiffuseRedirect = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="法线修正", meta=(DisplayName="镜面重定向", ClampMin="0", ClampMax="1", EditCondition="bEnableNormal", EditConditionHides))
    float SpecularRedirect = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="图像合同", EditCondition="bEnableSingle", EditConditionHides))
    ENPRFaceSingleContract SingleContract = ENPRFaceSingleContract::AngleThreshold;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="左侧阈值图", EditCondition="bEnableSingle && SingleContract == ENPRFaceSingleContract::AngleThreshold", EditConditionHides))
    TObjectPtr<UTexture2D> SingleLeft = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="右侧阈值图", EditCondition="bEnableSingle && SingleContract == ENPRFaceSingleContract::AngleThreshold", EditConditionHides))
    TObjectPtr<UTexture2D> SingleRight = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="水平距离图集", EditCondition="bEnableSingle && SingleContract == ENPRFaceSingleContract::UVDistance", EditConditionHides))
    TObjectPtr<UNPRFaceDistanceAtlas> SingleDistance = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="镜像 U", EditCondition="bEnableSingle", EditConditionHides))
    bool bMirrorSingle = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="正面接缝半宽", ClampMin="0", ClampMax="180", EditCondition="bEnableSingle", EditConditionHides))
    float SeamDegrees = 6.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="开始回退角", ClampMin="0", ClampMax="180", EditCondition="bEnableSingle", EditConditionHides))
    float AngleFadeStart = 150.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Single-SDF", meta=(DisplayName="完全回退角", ClampMin="0", ClampMax="180", EditCondition="bEnableSingle", EditConditionHides))
    float AngleFadeEnd = 180.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Multi-SDF", meta=(DisplayName="多方向距离图集", EditCondition="bEnableMulti", EditConditionHides))
    TObjectPtr<UNPRFaceDistanceAtlas> MultiAtlas = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Multi-SDF", meta=(DisplayName="表情权重", ClampMin="0", ClampMax="1", EditCondition="bEnableMulti", EditConditionHides))
    float PoseBlend = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Multi-SDF", meta=(DisplayName="极点回退比例", ClampMin="0", ClampMax="1", EditCondition="bEnableMulti", EditConditionHides))
    float PoleFallback = 0.65f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="散射模式", EditCondition="bEnableSkin", EditConditionHides))
    ENPRFaceSkinMode SkinMode = ENPRFaceSkinMode::WrapDiffuse;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="散射颜色", EditCondition="bEnableSkin", EditConditionHides))
    FLinearColor ScatterColor = FLinearColor(1.f, 0.78f, 0.64f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="扩散距离", ClampMin="0", ClampMax="100", EditCondition="bEnableSkin", EditConditionHides, Units="mm"))
    float ScatterDistanceMm = 1.2f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="厚度", ClampMin="0", ClampMax="100", EditCondition="bEnableSkin", EditConditionHides, Units="mm"))
    float ThicknessMm = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="厚度图", EditCondition="bEnableSkin", EditConditionHides))
    TObjectPtr<UTexture2D> ThicknessMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="皮肤响应", meta=(DisplayName="散射遮罩", EditCondition="bEnableSkin", EditConditionHides))
    TObjectPtr<UTexture2D> SkinMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="底色"))
    FLinearColor BaseColor = FLinearColor(0.48f, 0.24f, 0.22f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="亮面染色"))
    FLinearColor LitTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="暗面染色"))
    FLinearColor ShadowTint = FLinearColor(0.58f, 0.45f, 0.44f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="腮红颜色"))
    FLinearColor Blush = FLinearColor(0.65f, 0.28f, 0.30f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="镜面染色"))
    FLinearColor SpecularTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="自发光颜色"))
    FLinearColor EmissiveColor = FLinearColor::Black;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="腮红权重", ClampMin="0", ClampMax="1"))
    float BlushWeight = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="阴影偏移", ClampMin="-1", ClampMax="1"))
    float ShadowBias = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="阴影柔和度", ClampMin="0", ClampMax="1"))
    float ShadowSoftness = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="阴影强度", ClampMin="0", ClampMax="1"))
    float ShadowStrength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="粗糙度", ClampMin="0.04", ClampMax="1"))
    float Roughness = 0.48f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="镜面反射级", ClampMin="0", ClampMax="0.08"))
    float Specular = 0.035f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="光泽", ClampMin="0", ClampMax="1"))
    float Gloss = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="环境遮蔽强度", ClampMin="0", ClampMax="1"))
    float AO = 0.48f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="接收外部阴影", ClampMin="0", ClampMax="1"))
    float ReceiveShadow = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="脸部自阴影", ClampMin="0", ClampMax="1"))
    float FaceShadow = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="局部结构保护", ClampMin="0", ClampMax="1"))
    float LocalDetail = 0.63f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face Principled", meta=(DisplayName="阴影渐变图"))
    TObjectPtr<UTexture2D> Ramp = nullptr;

    bool Validate(FString& OutError) const;
    void ApplyPreset(ENPRFacePreset Preset);
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRFaceOverride
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    FNPRFaceParameters Values;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Face")
    TSet<FName> Fields;

    bool Resolve(const FNPRFaceParameters& Inherited, FNPRFaceParameters& OutParameters,
        FString& OutError) const;
};
