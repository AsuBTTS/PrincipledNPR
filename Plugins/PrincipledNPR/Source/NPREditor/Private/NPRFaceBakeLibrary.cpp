#include "NPRFaceBakeLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2DArray.h"
#include "ImageCore.h"
#include "Math/Float16.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "NPRFaceDistanceTransform.h"
#include "NPRFaceMeshBake.h"
#include "TextureCompiler.h"
#include "UObject/SavePackage.h"

namespace
{
    bool ReadMask(UTexture2D* Texture, FIntPoint ExpectedSize, FImage& OutImage, FString& Error)
    {
        if (!IsValid(Texture) || Texture->VirtualTextureStreaming || Texture->Source.GetNumBlocks() != 1
            || !Texture->Source.GetMipImage(OutImage, 0) || OutImage.NumSlices != 1)
        {
            Error = FString::Printf(TEXT("无法读取 Face 遮罩 %s 的原始图像。请使用普通二维纹理。"),
                *GetNameSafe(Texture));
            return false;
        }
        if ((ExpectedSize != FIntPoint::ZeroValue && ExpectedSize != FIntPoint(OutImage.SizeX, OutImage.SizeY))
            || OutImage.SizeX <= 0 || OutImage.SizeY <= 0 || OutImage.SizeX > 4096 || OutImage.SizeY > 4096)
        {
            Error = FString::Printf(TEXT("Face 遮罩 %s 的尺寸须与同一批纹理一致，且每轴不超过 4096。"),
                *GetNameSafe(Texture));
            return false;
        }

        // Thresholds describe data in the file, independent of texture preview gamma.
        OutImage.GammaSpace = EGammaSpace::Linear;
        return true;
    }

    TArray<uint8> Classify(const FImage& Image, TConstArrayView<uint8> Receiver, float Cutoff)
    {
        TArray<uint8> Mask;
        Mask.SetNumUninitialized(Image.SizeX * Image.SizeY);
        for (int32 Y = 0; Y < Image.SizeY; ++Y)
        {
            for (int32 X = 0; X < Image.SizeX; ++X)
            {
                const int32 Index = Y * Image.SizeX + X;
                Mask[Index] = Receiver.IsEmpty() || Receiver[Index]
                    ? (Image.GetOnePixelLinear(X, Y).R >= Cutoff ? 2 : 1) : 0;
            }
        }
        return Mask;
    }

    UNPRFaceDistanceAtlas* BakeAtlas(const FString& PackageName, const FNPRFaceDistanceGrid& Grid,
        FIntPoint Size, TFunctionRef<bool(int32, int32, int32, TArray<uint8>&)> GetMask, FString& OutError,
        TConstArrayView<FNPRFaceBakePose> MeshPoses = {})
    {
        FString Filename;
        if (!PackageName.StartsWith(TEXT("/Game/"))
            || !FPackageName::IsValidLongPackageName(PackageName)
            || !FPackageName::TryConvertLongPackageNameToFilename(PackageName, Filename, FPackageName::GetAssetPackageExtension())
            || FPackageName::DoesPackageExist(PackageName))
        {
            OutError = TEXT("请选择 /Game 下一个新的 Face 图集资产路径。");
            return nullptr;
        }

        const int32 PixelsPerSlice = Size.X * Size.Y;
        const int32 NumSlices = Grid.NumSlices();
        const int64 TotalSamples = int64(PixelsPerSlice) * NumSlices;
        if (TotalSamples > 128 * 1024 * 1024)
        {
            OutError = TEXT("Face 图集超过 256 MiB 原始数据。请降低图像分辨率或角采样密度。");
            return nullptr;
        }

        FScopedSlowTask Progress(NumSlices, NSLOCTEXT("NPRFace", "BakeDistances", "计算 Face 距离图集"));
        Progress.MakeDialogDelayed(1.f, true);
        TArray<FFloat16> Samples;
        Samples.SetNumUninitialized(TotalSamples);
        TArray<float> Field;
        TArray<uint8> FirstYawMask;
        TArray<uint8> Mask;
        for (int32 Pose = 0; Pose < Grid.Poses.Num(); ++Pose)
        {
            for (int32 Pitch = 0; Pitch < Grid.PitchDegrees.Num(); ++Pitch)
            {
                for (int32 Yaw = 0; Yaw < Grid.YawDegrees.Num(); ++Yaw)
                {
                    if (Progress.ShouldCancel())
                    {
                        OutError = TEXT("Face 图集烘焙已取消。");
                        return nullptr;
                    }
                    Progress.EnterProgressFrame();
                    if (!GetMask(Yaw, Pitch, Pose, Mask))
                    {
                        return nullptr;
                    }

                    const int32 Slice = Grid.SliceIndex(Yaw, Pitch, Pose);
                    if (Yaw == 0)
                    {
                        FirstYawMask = Mask;
                    }
                    else if ((Yaw == Grid.YawDegrees.Num() - 1 || Pitch == 0
                        || Pitch == Grid.PitchDegrees.Num() - 1) && Mask != FirstYawMask)
                    {
                        OutError = FString::Printf(TEXT("第 %d 层与同一行的首张图不同。背向首尾和极点须使用相同明暗区域。"), Slice + 1);
                        return nullptr;
                    }
                    const float RoundUV = MeshPoses.IsEmpty() ? 0.f : MeshPoses[Pose].CornerRoundingUV;
                    if (!NPRFaceDistanceTransform::BakeRounded(Size, Mask, Grid.DistanceLimitUV,
                        RoundUV, Field, OutError))
                    {
                        return nullptr;
                    }
                    for (int32 Index = 0; Index < PixelsPerSlice; ++Index)
                    {
                        Samples[Slice * PixelsPerSlice + Index] = FFloat16(Field[Index]);
                    }
                }
            }
        }

        UPackage* Package = CreatePackage(*PackageName);
        const FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
        if (FindObjectFast<UObject>(Package, *AssetName))
        {
            OutError = TEXT("当前编辑器中已有同名 Face 图集，请选择新路径。");
            return nullptr;
        }

        auto* Atlas = NewObject<UNPRFaceDistanceAtlas>(Package, *AssetName,
            RF_Public | RF_Standalone | RF_Transactional);
        auto* Array = NewObject<UTexture2DArray>(Atlas, TEXT("Distances"), RF_Public);
        Atlas->Grid = Grid;
        Atlas->Resolution = Size;
        Atlas->Distances = Array;
        Array->PreEditChange(nullptr);
        Array->AddressX = TA_Clamp;
        Array->AddressY = TA_Clamp;
        Array->AddressZ = TA_Clamp;
        Array->SRGB = false;
        Array->CompressionSettings = TC_HalfFloat;
        Array->MipGenSettings = TMGS_NoMipmaps;
        Array->NeverStream = true;
        Array->Source.Init(Size.X, Size.Y, NumSlices, 1, TSF_R16F,
            reinterpret_cast<const uint8*>(Samples.GetData()));
        Array->PostEditChange();
        UTexture* Pending[] = {Array};
        FTextureCompilingManager::Get().FinishCompilation(Pending);

        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (!Atlas->Validate(OutError) || !UPackage::SavePackage(Package, Atlas, *Filename, Args))
        {
            Atlas->ClearFlags(RF_Public | RF_Standalone);
            Array->ClearFlags(RF_Public);
            Atlas->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
            if (OutError.IsEmpty())
            {
                OutError = TEXT("无法保存 Face 图集。");
            }
            return nullptr;
        }
        FAssetRegistryModule::AssetCreated(Atlas);
        return Atlas;
    }
}

UNPRFaceDistanceAtlas* UNPRFaceBakeLibrary::BakePaintedFaceAtlas(const FString& PackageName,
    const FNPRFaceDistanceGrid& Grid, const TArray<UTexture2D*>& LightMasks,
    UTexture2D* ReceiverMask, float Cutoff, FString& OutError)
{
    if (!Grid.Validate(OutError))
    {
        return nullptr;
    }
    if (LightMasks.Num() != Grid.NumSlices() || !FMath::IsFinite(Cutoff) || Cutoff < 0.f || Cutoff > 1.f)
    {
        OutError = TEXT("请为每个 Face 角度与姿态提供一张明暗图，阈值须在 0–1。");
        return nullptr;
    }

    FImage Image;
    if (!ReadMask(LightMasks[0], FIntPoint::ZeroValue, Image, OutError))
    {
        return nullptr;
    }
    const FIntPoint Size(Image.SizeX, Image.SizeY);
    TArray<uint8> Receiver;
    if (ReceiverMask)
    {
        FImage ReceiverImage;
        if (!ReadMask(ReceiverMask, Size, ReceiverImage, OutError))
        {
            return nullptr;
        }
        Receiver = Classify(ReceiverImage, {}, 0.5f);
        for (uint8& Texel : Receiver)
        {
            Texel = Texel == 2;
        }
    }

    return BakeAtlas(PackageName, Grid, Size, [&](int32 Yaw, int32 Pitch, int32 Pose, TArray<uint8>& Mask)
    {
        const int32 Slice = Grid.SliceIndex(Yaw, Pitch, Pose);
        if (Slice != 0 && !ReadMask(LightMasks[Slice], Size, Image, OutError))
        {
            return false;
        }
        Mask = Classify(Image, Receiver, Cutoff);
        return true;
    }, OutError);
}

UNPRFaceDistanceAtlas* UNPRFaceBakeLibrary::BakeMeshFaceAtlas(const FString& PackageName,
    const FNPRFaceDistanceGrid& Grid, const TArray<FNPRFaceBakePose>& Poses, FIntPoint Size,
    float LightThreshold, float RayBiasCm, FString& OutError)
{
    if (!Grid.Validate(OutError))
    {
        return nullptr;
    }
    if (Poses.Num() != Grid.Poses.Num() || Size.X < 1 || Size.Y < 1 || Size.X > 1024 || Size.Y > 1024
        || !FMath::IsFinite(LightThreshold) || LightThreshold < -1.f || LightThreshold > 1.f
        || !FMath::IsFinite(RayBiasCm) || RayBiasCm <= 0.f)
    {
        OutError = TEXT("请为每个姿态键提供一份网格状态，设置不大于 1024×1024 的分辨率、有限的明暗阈值和正的投射偏差。");
        return nullptr;
    }

    FNPRFaceMeshBake MeshBake(Size, Grid.UVChannel);
    return BakeAtlas(PackageName, Grid, Size, [&](int32 Yaw, int32 Pitch, int32 Pose, TArray<uint8>& Mask)
    {
        if (Yaw == 0 && Pitch == 0 && !MeshBake.LoadPose(Poses[Pose], OutError))
        {
            return false;
        }
        const double PitchRadians = FMath::DegreesToRadians(double(Grid.PitchDegrees[Pitch]));
        // The two back seam keys represent the very same direction.
        const double YawRadians = FMath::DegreesToRadians(double(Grid.YawDegrees[
            Yaw == Grid.YawDegrees.Num() - 1 ? 0 : Yaw]));
        const double Horizontal = FMath::Cos(PitchRadians);
        FVector Light(Horizontal * FMath::Cos(YawRadians), Horizontal * FMath::Sin(YawRadians), FMath::Sin(PitchRadians));
        if (Pitch == 0 || Pitch == Grid.PitchDegrees.Num() - 1)
        {
            Light = Pitch == 0 ? -FVector::UpVector : FVector::UpVector;
        }
        MeshBake.Classify(Light, LightThreshold, RayBiasCm, Mask);
        return true;
    }, OutError, Poses);
}

UTexture2DArray* UNPRFaceBakeLibrary::CreateFaceNeutralArray(FString& OutError)
{
    OutError.Reset();
    const FString PackageName = TEXT("/PrincipledNPR/Face/T_NPRFaceNeutralArray");
    FString Filename;
    if (FPackageName::DoesPackageExist(PackageName)
        || !FPackageName::TryConvertLongPackageNameToFilename(PackageName, Filename, FPackageName::GetAssetPackageExtension()))
    {
        OutError = TEXT("Face 默认距离纹理已存在，或插件内容目录不可写。");
        return nullptr;
    }

    auto* Package = CreatePackage(*PackageName);
    auto* Texture = NewObject<UTexture2DArray>(Package, TEXT("T_NPRFaceNeutralArray"), RF_Public | RF_Standalone);
    Texture->AddressX = TA_Clamp;
    Texture->AddressY = TA_Clamp;
    Texture->AddressZ = TA_Clamp;
    Texture->SRGB = false;
    Texture->CompressionSettings = TC_HalfFloat;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->NeverStream = true;
    const uint16 Zeros[16] = {};
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(4, 4, 1, 1, TSF_R16F, reinterpret_cast<const uint8*>(Zeros));
    Texture->PostEditChange();
    UTexture* Pending[] = {Texture};
    FTextureCompilingManager::Get().FinishCompilation(Pending);

    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (Texture->GetPixelFormat() != PF_R16F || !UPackage::SavePackage(Package, Texture, *Filename, Args))
    {
        OutError = TEXT("无法创建 Face 默认距离纹理。");
        Texture->ClearFlags(RF_Public | RF_Standalone);
        return nullptr;
    }
    FAssetRegistryModule::AssetCreated(Texture);
    return Texture;
}
