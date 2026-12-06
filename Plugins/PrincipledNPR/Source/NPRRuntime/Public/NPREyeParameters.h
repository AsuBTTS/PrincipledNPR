#pragma once

#include "CoreMinimal.h"
#include "NPREyeParameters.generated.h"

class UMeshComponent;
class UTexture2D;

/** Acquisition method for the inner iris layer. Geometry uses an imported physical inner surface. */
UENUM(BlueprintType)
enum class ENPREyeDepthMode : uint8
{
    Inherit,
    Flat,
    Parallax,
    Refracted,
    ParallaxOcclusion,
    Geometry
};

UENUM(BlueprintType)
enum class ENPREyeHighlightMode : uint8
{
    Fixed,
    ViewAligned,
    Lit
};

UENUM(BlueprintType)
enum class ENPREyePupilMode : uint8
{
    Baked,
    Ellipse,
    Texture
};

UENUM(BlueprintType)
enum class ENPREyeMaskChannel : uint8
{
    Red,
    Green,
    Blue,
    Alpha
};

UENUM(BlueprintType)
enum class ENPREyeDebugView : uint8
{
    Beauty,
    Coverage,
    IrisDepth,
    Offset
};

/** Per-eye mesh/UV data. Eye axes are in bone space, or in component space with no bone. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPREyeFrame
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="眼球骨骼"))
    FName Bone = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="眼球中心", Units="cm"))
    FVector Center = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="朝外方向"))
    FVector Forward = FVector::ForwardVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="朝上方向"))
    FVector Up = FVector::UpVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="虹膜半径", Units="cm", ClampMin="0.01", ClampMax="1000"))
    float Radius = 0.55f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理布局", meta=(DisplayName="UV 通道", ClampMin="0", ClampMax="7"))
    int32 UVChannel = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理布局", meta=(DisplayName="眼部 UV 中心"))
    FVector2D RegionCenter = FVector2D(0.5, 0.5);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理布局", meta=(DisplayName="眼部 UV 半宽与半高"))
    FVector2D RegionExtent = FVector2D(0.5, 0.5);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="纹理布局", meta=(DisplayName="镜像眼部 U"))
    bool bMirrorU = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼部空间", meta=(DisplayName="模型已有真实分层"))
    bool bPhysicalLayers = false;

    bool Validate(const UMeshComponent* Mesh, FString& Error) const;
};

/** Style data. Distances in the inner layer are expressed as ratios of the authored iris radius. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPREyeParameters
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="基本", meta=(DisplayName="启用 Eye"))
    bool bEnabled = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="基本", meta=(DisplayName="深度模式"))
    ENPREyeDepthMode DepthMode = ENPREyeDepthMode::Inherit;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="基本", meta=(DisplayName="眼部遮罩"))
    TObjectPtr<UTexture2D> EyeMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="基本", meta=(DisplayName="遮罩通道", EditCondition="EyeMask != nullptr"))
    ENPREyeMaskChannel MaskChannel = ENPREyeMaskChannel::Red;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="虹膜内陷", ClampMin="0", ClampMax="1", UIMax="0.6"))
    float IrisDepth = 0.30f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="虹膜凹面", ClampMin="0", ClampMax="0.5"))
    float IrisConcavity = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="角膜曲率", ClampMin="0", ClampMax="1", UIMax="0.5"))
    float CorneaCurvature = 0.20f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="角膜折射率", ClampMin="1", ClampMax="1.6"))
    float CorneaIOR = 1.376f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="最大视差 UV", ClampMin="0", ClampMax="0.5"))
    float MaxOffset = 0.22f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="掠射角衰减宽度（视线余弦）", ClampMin="0.01", ClampMax="1"))
    float GrazingFade = 0.24f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="虹膜高度图（线性深度）"))
    TObjectPtr<UTexture2D> DepthMap = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="高度图通道", EditCondition="DepthMode == ENPREyeDepthMode::ParallaxOcclusion"))
    ENPREyeMaskChannel DepthMapChannel = ENPREyeMaskChannel::Red;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="POM 最少步数", ClampMin="4", ClampMax="48"))
    int32 POMMinSteps = 8;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="深度与光学", meta=(DisplayName="POM 最多步数", ClampMin="4", ClampMax="48"))
    int32 POMMaxSteps = 24;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜贴图"))
    TObjectPtr<UTexture2D> IrisTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜遮罩"))
    TObjectPtr<UTexture2D> IrisMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜贴图中心"))
    FVector2D IrisCenter = FVector2D(0.5, 0.5);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜贴图半宽与半高"))
    FVector2D IrisExtent = FVector2D(0.5, 0.5);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜大小", ClampMin="0.25", ClampMax="2"))
    float IrisScale = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜染色", HideAlphaChannel))
    FLinearColor IrisTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜亮度", ClampMin="0", ClampMax="4"))
    float IrisBrightness = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜对比", ClampMin="0", ClampMax="4"))
    float IrisContrast = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="渐变颜色", HideAlphaChannel))
    FLinearColor GradientColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="渐变强度", ClampMin="0", ClampMax="1"))
    float GradientStrength = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜外缘颜色", HideAlphaChannel))
    FLinearColor LimbusColor = FLinearColor::Black;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜外缘宽度", ClampMin="0", ClampMax="0.5"))
    float LimbusWidth = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="虹膜", meta=(DisplayName="虹膜外缘柔和度", ClampMin="0", ClampMax="0.5"))
    float LimbusSoftness = 0.03f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔种类"))
    ENPREyePupilMode PupilMode = ENPREyePupilMode::Baked;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔遮罩", EditCondition="PupilMode == ENPREyePupilMode::Texture"))
    TObjectPtr<UTexture2D> PupilMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔半径", ClampMin="0", ClampMax="1"))
    float PupilRadius = 0.32f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔宽高比", ClampMin="0.15", ClampMax="6"))
    float PupilAspect = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔颜色", HideAlphaChannel))
    FLinearColor PupilColor = FLinearColor::Black;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="瞳孔", meta=(DisplayName="瞳孔边缘柔和度", ClampMin="0", ClampMax="0.2"))
    float PupilSoftness = 0.025f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="角膜", meta=(DisplayName="角膜粗糙度", ClampMin="0", ClampMax="1"))
    float CorneaRoughness = 0.12f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="角膜", meta=(DisplayName="角膜镜面", ClampMin="0", ClampMax="1"))
    float CorneaSpecular = 0.32f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="角膜", meta=(DisplayName="角膜独立法线"))
    TObjectPtr<UTexture2D> CorneaNormal = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="启用艺术高光"))
    bool bHighlightEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光模式"))
    ENPREyeHighlightMode HighlightMode = ENPREyeHighlightMode::Fixed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光贴图"))
    TObjectPtr<UTexture2D> HighlightTexture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光遮罩"))
    TObjectPtr<UTexture2D> HighlightMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光颜色", HideAlphaChannel))
    FLinearColor HighlightColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光强度", ClampMin="0", ClampMax="8"))
    float HighlightStrength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光位置（眼部 UV）"))
    FVector2D HighlightPosition = FVector2D(0.35, 0.30);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光半宽与半高（眼部 UV）"))
    FVector2D HighlightSize = FVector2D(0.08, 0.06);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光旋转", Units="deg", ClampMin="-180", ClampMax="180"))
    float HighlightRotation = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光边缘柔和度", ClampMin="0", ClampMax="1"))
    float HighlightSoftness = 0.25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="高光深度差", ClampMin="-0.5", ClampMax="0.5"))
    float HighlightDepthOffset = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="艺术高光", meta=(DisplayName="第二光斑强度", ClampMin="0", ClampMax="8"))
    float AdditionalHighlight = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼白", meta=(DisplayName="眼白颜色", HideAlphaChannel))
    FLinearColor ScleraTint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼白", meta=(DisplayName="眼白明暗", ClampMin="0", ClampMax="1"))
    float ScleraShade = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼睑阴影", meta=(DisplayName="眼睑阴影遮罩"))
    TObjectPtr<UTexture2D> LidMask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼睑阴影", meta=(DisplayName="眼睑阴影颜色", HideAlphaChannel))
    FLinearColor LidColor = FLinearColor(0.25f, 0.17f, 0.15f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼睑阴影", meta=(DisplayName="眼睑阴影强度", ClampMin="0", ClampMax="1"))
    float LidStrength = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼睑阴影", meta=(DisplayName="眼睑阴影柔和度", ClampMin="0", ClampMax="1"))
    float LidSoftness = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="眼睑阴影", meta=(DisplayName="眼睑阴影位置", ClampMin="-1", ClampMax="1"))
    float LidOffset = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="光照", meta=(DisplayName="原表面光照影响", ClampMin="0", ClampMax="1"))
    float LightingInfluence = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="光照", meta=(DisplayName="虹膜附加发光", HideAlphaChannel))
    FLinearColor EmissionColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="光照", meta=(DisplayName="虹膜附加发光强度", ClampMin="0", ClampMax="8"))
    float EmissionStrength = 0.f;

    bool IsActive() const { return bEnabled && DepthMode != ENPREyeDepthMode::Inherit; }
    bool Validate(FString& Error) const;
};

/** The field names select values from typed storage. Removing a field restores inheritance. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPREyeOverride
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    FNPREyeParameters Values;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Eye")
    TSet<FName> Fields;

    bool Resolve(const FNPREyeParameters& Inherited, FNPREyeParameters& OutParameters, FString& Error) const;
};
