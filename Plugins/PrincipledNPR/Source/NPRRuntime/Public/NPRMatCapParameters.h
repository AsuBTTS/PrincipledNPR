#pragma once

#include "CoreMinimal.h"
#include "NPRSemanticTypes.h"
#include "NPRMatCapParameters.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UTexture2D;
class UNPRStyleProfile;

namespace NPRMatCapContract
{
    inline constexpr TCHAR WeightId[] = TEXT("MatCapWeight");
    inline constexpr TCHAR Texture[] = TEXT("NPR_MatCapTexture");
    inline constexpr TCHAR Weight[] = TEXT("NPR_MatCapWeight");
    inline constexpr TCHAR Tint[] = TEXT("NPR_MatCapTint");
    inline constexpr TCHAR Mask[] = TEXT("NPR_MatCapMask");
    inline constexpr TCHAR NormalInfluence[] = TEXT("NPR_MatCapNormalInfluence");
    inline constexpr TCHAR Perspective[] = TEXT("NPR_MatCapPerspective");
    inline constexpr TCHAR UVScale[] = TEXT("NPR_MatCapUVScale");
    inline constexpr TCHAR UVOffset[] = TEXT("NPR_MatCapUVOffset");
    inline constexpr TCHAR Rotation[] = TEXT("NPR_MatCapRotationDegrees");
    inline constexpr TCHAR MipBias[] = TEXT("NPR_MatCapMipBias");
    inline constexpr TCHAR Intensity[] = TEXT("NPR_MatCapIntensity");
    inline constexpr TCHAR MaskChannel[] = TEXT("NPR_MatCapMaskChannel");
    inline constexpr TCHAR MaskStrength[] = TEXT("NPR_MatCapMaskStrength");
    inline constexpr TCHAR InvertMask[] = TEXT("NPR_MatCapInvertMask");
    inline constexpr TCHAR Integration[] = TEXT("NPR_MatCapIntegration");
    inline constexpr TCHAR BlendMode[] = TEXT("NPR_MatCapBlendMode");
}

UENUM(BlueprintType)
enum class ENPRMatCapIntegration : uint8
{
    Emissive UMETA(DisplayName="独立自发光"),
    SurfaceColor UMETA(DisplayName="混合表面颜色")
};

UENUM(BlueprintType)
enum class ENPRMatCapBlendMode : uint8
{
    Replace,
    Add,
    Multiply,
    Screen
};

UENUM(BlueprintType)
enum class ENPRMatCapMaskChannel : uint8
{
    Red UMETA(DisplayName="R"),
    Green UMETA(DisplayName="G"),
    Blue UMETA(DisplayName="B"),
    Alpha UMETA(DisplayName="A")
};

/** One camera-aligned texture layer. Weight is a unitless semantic value from 0 to 1. */
USTRUCT(BlueprintType)
struct NPRRUNTIME_API FNPRMatCapParameters
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="启用 MatCap"))
    bool bEnabled = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="光泽贴图"))
    TObjectPtr<UTexture2D> Texture = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="混合权重", ClampMin="0", ClampMax="1"))
    float Weight = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="染色", HideAlphaChannel))
    FLinearColor Tint = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="遮罩", meta=(DisplayName="遮罩贴图", ToolTip="按网格 UV0 读取遮罩。"))
    TObjectPtr<UTexture2D> Mask = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="高级", meta=(DisplayName="表面法线影响", ClampMin="0", ClampMax="1"))
    float NormalInfluence = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="高级", meta=(DisplayName="透视修正", ClampMin="0", ClampMax="1"))
    float Perspective = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="投影", meta=(DisplayName="UV 缩放", ClampMin="0.25", ClampMax="4"))
    FVector2D UVScale = FVector2D(1, 1);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="投影", meta=(DisplayName="UV 偏移", ClampMin="-0.5", ClampMax="0.5"))
    FVector2D UVOffset = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="投影", meta=(DisplayName="旋转角度", ClampMin="-180", ClampMax="180", Units="deg"))
    float RotationDegrees = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="Mip 模糊", ClampMin="0", ClampMax="8", UIMax="4"))
    float MipBias = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="MatCap", meta=(DisplayName="光泽强度", ClampMin="0", ClampMax="4"))
    float Intensity = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="遮罩", meta=(DisplayName="遮罩通道", EditCondition="Mask != nullptr"))
    ENPRMatCapMaskChannel MaskChannel = ENPRMatCapMaskChannel::Red;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="遮罩", meta=(DisplayName="遮罩影响", ClampMin="0", ClampMax="1", EditCondition="Mask != nullptr"))
    float MaskStrength = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="遮罩", meta=(DisplayName="反转遮罩", EditCondition="Mask != nullptr"))
    bool bInvertMask = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="混合", meta=(DisplayName="光照集成"))
    ENPRMatCapIntegration Integration = ENPRMatCapIntegration::Emissive;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="混合", meta=(DisplayName="混合方式", EditCondition="Integration == ENPRMatCapIntegration::SurfaceColor"))
    ENPRMatCapBlendMode BlendMode = ENPRMatCapBlendMode::Add;

    bool Validate(FString& Error) const;
    bool CanApply(const UMaterialInterface* Material, FString& Error) const;
    bool Apply(UMaterialInstanceDynamic& Instance, FString& Error) const;
    bool RequiresFunctionControls() const;
    static bool IsSupported(const UMaterialInterface* Material);
    static bool HasFunctionControls(const UMaterialInterface* Material);
    static bool SupportsSurfaceColor(const UMaterialInterface* Material);
};

USTRUCT()
struct NPRRUNTIME_API FNPRMatCapSlot
{
    GENERATED_BODY()

    UPROPERTY()
    TObjectPtr<UMeshComponent> Mesh = nullptr;

    UPROPERTY()
    int32 Slot = INDEX_NONE;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Source = nullptr;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Material = nullptr;

    UPROPERTY()
    FNPRMatCapParameters Parameters;

    UPROPERTY()
    TObjectPtr<UNPRStyleProfile> Profile = nullptr;

    UPROPERTY()
    ENPRMaterialKind MaterialKind = ENPRMaterialKind::Generic;
};
