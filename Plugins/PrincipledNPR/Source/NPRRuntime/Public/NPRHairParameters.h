#pragma once

#include "CoreMinimal.h"
#include "NPRHairParameters.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UNPRStyleProfile;
class UTexture2D;

UENUM(BlueprintType)
enum class ENPRHairModel : uint8
{
    Texture UMETA(DisplayName="Texture · 贴图"),
    KajiyaKay UMETA(DisplayName="Kajiya–Kay · 方向高光"),
    Marschner UMETA(DisplayName="Marschner · 纤维散射近似"),
    YanFur UMETA(DisplayName="Yan Fur · 双圆柱散射近似")
};

UENUM(BlueprintType)
enum class ENPRHairDirection : uint8
{
    MeshTangent,
    MeshBitangent,
    DirectionMap
};

UENUM(BlueprintType)
enum class ENPRHairBlend : uint8
{
    Add,
    Replace,
    Screen
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairTextureLayer
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="高光贴图（RGB 与 Alpha）"))
    TObjectPtr<UTexture2D> Texture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="染色"))
    FLinearColor Color = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="混合权重", ClampMin="0", ClampMax="1"))
    float Strength = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="UV 缩放", ClampMin="0.25", ClampMax="4"))
    FVector2D Scale = FVector2D(1, 1);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="UV 偏移", ClampMin="-1", ClampMax="1"))
    FVector2D Offset = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="旋转（度）", ClampMin="-180", ClampMax="180"))
    float Rotation = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Highlight", meta=(DisplayName="混合方式"))
    ENPRHairBlend Blend = ENPRHairBlend::Add;
};

UENUM(BlueprintType)
enum class ENPRHairBandProfile : uint8
{
    SmoothBand,
    Cosine
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairSpecularLayer
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="启用此层"))
    bool bEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="切线偏移", Units="deg", ClampMin="-60", ClampMax="60"))
    float Shift = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="半高宽度", Units="deg", ClampMin="0.5", ClampMax="60"))
    float Width = 7.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="高光形状"))
    ENPRHairBandProfile Profile = ENPRHairBandProfile::SmoothBand;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="柔和度", ClampMin="0", ClampMax="1", EditCondition="Profile == ENPRHairBandProfile::SmoothBand", EditConditionHides))
    float Softness = .24f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="高光色", HideAlphaChannel))
    FLinearColor Color = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="高光强度", ClampMin="0", ClampMax="8", UIMax="1"))
    float Gain = .24f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="遮罩（R）"))
    TObjectPtr<UTexture2D> Mask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="角域 Ramp"))
    TObjectPtr<UTexture2D> Ramp = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="方向扰动贴图（R）"))
    TObjectPtr<UTexture2D> NoiseMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layer", meta=(DisplayName="方向扰动幅度", Units="deg", ClampMin="0", ClampMax="30", EditCondition="NoiseMap != nullptr"))
    float NoiseAngle = 0.f;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairKajiyaKay
{
    GENERATED_BODY()

    static constexpr int32 MaxLayers = 4;
    FNPRHairKajiyaKay();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lighting", meta=(DisplayName="主光方向权重", ClampMin="0", ClampMax="1"))
    float LightInfluence = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lighting", meta=(DisplayName="视角沿发轴偏移", Units="deg", ClampMin="-45", ClampMax="45"))
    float ViewOffset = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layers", meta=(DisplayName="方向高光层（最多四层）"))
    TArray<FNPRHairSpecularLayer> Layers;
};

/** Three single-fiber paths. Distances are measured in fiber radii. */
UENUM(BlueprintType)
enum class ENPRHairAbsorptionMode : uint8
{
    SurfaceColor UMETA(DisplayName="由表面色反推"),
    Coefficient UMETA(DisplayName="手动 RGB 吸收")
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairMarschner
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="纵向散射宽度", Units="deg", ClampMin="1", ClampMax="35"))
    float LongitudinalWidth = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="方位散射宽度", Units="deg", ClampMin="3", ClampMax="75"))
    float AzimuthalWidth = 25.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="毛鳞片倾角", Units="deg", ClampMin="-8", ClampMax="8"))
    float CuticleTilt = 2.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="折射率", ClampMin="1.1", ClampMax="2"))
    float IOR = 1.55f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorption", meta=(DisplayName="吸收来源"))
    ENPRHairAbsorptionMode AbsorptionMode = ENPRHairAbsorptionMode::SurfaceColor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Absorption", meta=(DisplayName="RGB 吸收系数", EditCondition="AbsorptionMode == ENPRHairAbsorptionMode::Coefficient", EditConditionHides))
    FVector Absorption = FVector(.18, .48, 1.05);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobes", meta=(DisplayName="R · 表面反射", ClampMin="0", ClampMax="2"))
    float Reflection = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobes", meta=(DisplayName="TT · 透射", ClampMin="0", ClampMax="2"))
    float Transmission = .75f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lobes", meta=(DisplayName="TRT · 内反射后透射", ClampMin="0", ClampMax="2"))
    float InternalReflection = .65f;
};

/** Fur-specific cortex and medulla settings. Cortex is independent of the Marschner model's values. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairYanFur
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cortex", meta=(DisplayName="外层纤维参数"))
    FNPRHairMarschner Cortex;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="髓质半径比", ClampMin="0", ClampMax="0.95"))
    float RadiusRatio = .45f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="髓质 RGB 吸收"))
    FVector Absorption = FVector(.12, .25, .45);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="髓质散射系数", ClampMin="0", ClampMax="8"))
    float Scattering = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="髓质各向异性", ClampMin="-0.6", ClampMax="0.8"))
    float Anisotropy = .25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="TTs · 髓质透射散射", ClampMin="0", ClampMax="2"))
    float ScatteredTransmission = .75f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Medulla", meta=(DisplayName="TRTs · 髓质内反射散射", ClampMin="0", ClampMax="2"))
    float ScatteredInternalReflection = .65f;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairBacklight
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="背光强度", ClampMin="0", ClampMax="4", UIMax="1"))
    float Strength = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="背光柔和度", ClampMin="0", ClampMax="1"))
    float Softness = .5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="透射强度", ClampMin="0", ClampMax="4", UIMax="1"))
    float Transmission = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="背光与透射颜色", HideAlphaChannel))
    FLinearColor Tint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="相对厚度", ClampMin="0", ClampMax="8", UIMax="2"))
    float Thickness = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="每单位厚度的 RGB 吸收", ClampMin="0", ClampMax="8"))
    FVector Absorption = FVector(.45, 1.2, 2.2);
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairBangs
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="刘海作用权重", ClampMin="0", ClampMax="1"))
    float Coverage = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="刘海残留覆盖率", ClampMin="0", ClampMax="1"))
    float Opacity = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="刘海区域贴图（UV0、R）"))
    TObjectPtr<UTexture2D> Mask = nullptr;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairFaceShadow
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="显示独立发影"))
    bool bVisible = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="发影乘色", HideAlphaChannel))
    FLinearColor Color = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="发影强度", ClampMin="0", ClampMax="1"))
    float Strength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="发影遮罩柔和度", ClampMin="0", ClampMax="1"))
    float Softness = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="发影接收区贴图（UV0、R）"))
    TObjectPtr<UTexture2D> Mask = nullptr;
};

USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairParameters
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair Model", meta=(DisplayName="启用 Hair"))
    bool bEnabled = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair Model", meta=(DisplayName="此槽是独立半透明面部发影"))
    bool bFaceShadowOverlay = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair Model", meta=(DisplayName="头发计算模型", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    ENPRHairModel Model = ENPRHairModel::Texture;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="基础颜色贴图", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    TObjectPtr<UTexture2D> BaseTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="整体染色", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    FLinearColor Tint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="发根染色", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    FLinearColor RootTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="发梢染色", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    FLinearColor TipTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="根梢渐变起点", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float GradientStart = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="根梢渐变终点", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float GradientEnd = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="黑色素浓度", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float Melanin = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="偏红色素占比", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float MelaninRedness = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Color", meta=(DisplayName="逐束色差幅度（顶点色 R）", ClampMin="0", ClampMax="1", UIMax="0.25", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float ColorVariation = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="沿 U 读取根梢坐标", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    bool bRootAlongU = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="反转根梢坐标", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    bool bReverseRoot = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="发丝方向来源", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    ENPRHairDirection Direction = ENPRHairDirection::MeshTangent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="方向图（RG）", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    TObjectPtr<UTexture2D> DirectionMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="反转方向图 G", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    bool bMirrorFlow = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="方向图 UV 通道", ClampMin="0", ClampMax="3", EditCondition="!bFaceShadowOverlay && Direction == ENPRHairDirection::DirectionMap", EditConditionHides))
    int32 DirectionUV = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="发轴旋转", Units="deg", ClampMin="-180", ClampMax="180", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float DirectionRotation = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Direction", meta=(DisplayName="发轴修正权重", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float DirectionStrength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="发束遮蔽贴图（R）", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    TObjectPtr<UTexture2D> Occlusion = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="发束遮蔽强度", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    float OcclusionStrength = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="共用高光遮罩（R）", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    TObjectPtr<UTexture2D> HighlightMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="视角 Ramp", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Texture", EditConditionHides))
    TObjectPtr<UTexture2D> HighlightRamp = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="视角影响", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Texture", EditConditionHides))
    float ViewInfluence = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="高光受光比例", ClampMin="0", ClampMax="1", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Texture", EditConditionHides))
    float LightInfluence = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="第一层贴图高光", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Texture", EditConditionHides))
    FNPRHairTextureLayer FirstHighlight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(DisplayName="第二层贴图高光", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Texture", EditConditionHides))
    FNPRHairTextureLayer SecondHighlight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Specular Layers", meta=(DisplayName="Kajiya–Kay", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::KajiyaKay", EditConditionHides))
    FNPRHairKajiyaKay KajiyaKay;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="Marschner", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::Marschner", EditConditionHides))
    FNPRHairMarschner Marschner;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scattering", meta=(DisplayName="Yan Fur", EditCondition="!bFaceShadowOverlay && Model == ENPRHairModel::YanFur", EditConditionHides))
    FNPRHairYanFur YanFur;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transmission", meta=(DisplayName="背光与透射", EditCondition="!bFaceShadowOverlay && (Model == ENPRHairModel::Texture || Model == ENPRHairModel::KajiyaKay)", EditConditionHides))
    FNPRHairBacklight Backlight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="刘海透显（需要 Masked 材质）", EditCondition="!bFaceShadowOverlay", EditConditionHides))
    FNPRHairBangs Bangs;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Coverage", meta=(DisplayName="独立面部发影（需要半透明遮罩槽）", EditCondition="bFaceShadowOverlay", EditConditionHides))
    FNPRHairFaceShadow FaceShadow;

    bool UsesDirectionalLight() const { return !bFaceShadowOverlay && (Model != ENPRHairModel::Texture || Backlight.Strength > 0.f || Backlight.Transmission > 0.f); }
    bool UsesFiberScattering() const { return Model == ENPRHairModel::Marschner || Model == ENPRHairModel::YanFur; }

    bool Validate(FString& Error) const;
    bool SupportsSetup(const UMaterialInterface* Material) const;
    bool Apply(UMaterialInstanceDynamic& Material, FString& Error) const;
    static bool Supports(const UMaterialInterface* Material);
    static bool SupportsModel(const UMaterialInterface* Material, ENPRHairModel Model);
};

/** The slot uses saved local values for fields explicitly overridden in a shared profile. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRHairSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    TObjectPtr<UMeshComponent> Mesh = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    int32 Slot = INDEX_NONE;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    TObjectPtr<UMaterialInterface> Source = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    TObjectPtr<UMaterialInterface> Derived = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    FNPRHairParameters Parameters;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hair")
    TSet<FName> OverrideFields;

    bool Resolve(FNPRHairParameters& Resolved, FString& Error) const;
};

namespace NPRHairMaterial
{
    NPRRUNTIME_API FName Parameter(const TCHAR* Field);
    NPRRUNTIME_API FName LayerParameter(int32 Layer, const TCHAR* Field);
    NPRRUNTIME_API const TCHAR* ModelMarker(ENPRHairModel Model);
    NPRRUNTIME_API FName SpecularParameter(int32 Layer, const TCHAR* Field);
    NPRRUNTIME_API UTexture2D* DefaultTexture(bool bWhite);
}
