#include "NPRFaceDistanceAtlas.h"

#include "Algo/BinarySearch.h"
#include "Engine/Texture2DArray.h"

namespace
{
    bool IsFullAngleAxis(TConstArrayView<float> Keys, float Extent)
    {
        if (Keys.Num() < 3 || Keys[0] != -Extent || Keys.Last() != Extent)
        {
            return false;
        }
        for (int32 Index = 1; Index < Keys.Num(); ++Index)
        {
            if (!FMath::IsFinite(Keys[Index]) || Keys[Index] <= Keys[Index - 1])
            {
                return false;
            }
        }
        return true;
    }
}

bool FNPRFaceDistanceGrid::Validate(FString& OutError) const
{
    OutError.Reset();
    if (!IsFullAngleAxis(YawDegrees, 180.f) || !IsFullAngleAxis(PitchDegrees, 90.f))
    {
        OutError = TEXT("Face 图集的水平角键须严格递增并覆盖 −180° 到 +180°，俯仰键须覆盖 −90° 到 +90°。");
        return false;
    }
    if (UVLayout.IsNone() || UVChannel < 0 || UVChannel > 7
        || !FMath::IsFinite(DistanceLimitUV) || DistanceLimitUV < 0.001f || DistanceLimitUV > 0.5f)
    {
        OutError = TEXT("Face 图集需要 UV 布局标识、0–7 的 UV 通道和 0.001–0.5 的 UV 距离上限。");
        return false;
    }

    const int64 LayersPerPose = int64(YawDegrees.Num()) * PitchDegrees.Num();
    if (Poses.IsEmpty() || Poses.Num() > MAX_ARRAY_SLICES / LayersPerPose)
    {
        OutError = TEXT("Face 图集须有至少一个姿态，且角键与姿态合计不能超过 512 层。");
        return false;
    }
    TSet<FName> Seen;
    for (FName Pose : Poses)
    {
        if (Pose.IsNone() || Seen.Contains(Pose))
        {
            OutError = TEXT("Face 图集的姿态名称须非空且各不相同。");
            return false;
        }
        Seen.Add(Pose);
    }
    return true;
}

int32 FNPRFaceDistanceGrid::NumSlices() const
{
    return YawDegrees.Num() * PitchDegrees.Num() * Poses.Num();
}

int32 FNPRFaceDistanceGrid::SliceIndex(int32 YawIndex, int32 PitchIndex, int32 PoseIndex) const
{
    return YawIndex + YawDegrees.Num() * (PitchIndex + PitchDegrees.Num() * PoseIndex);
}

bool UNPRFaceDistanceAtlas::Validate(FString& OutError) const
{
    if (!Grid.Validate(OutError))
    {
        return false;
    }
    bool bMatchingFormat = false;
    if (IsValid(Distances) && !Distances->SRGB && Resolution.X > 0 && Resolution.Y > 0)
    {
#if WITH_EDITOR
        // Level registration can run before the editor has finished building the loaded array.
        // Use the authored source contract while the platform resource is pending.
        if (Distances->Source.IsValid() && (Distances->IsCompiling() || Distances->GetPixelFormat() == PF_Unknown))
        {
            bMatchingFormat = Distances->CompressionSettings == TC_HalfFloat && Distances->Source.GetFormat() == TSF_R16F
                && Distances->Source.GetNumSlices() == Grid.NumSlices()
                && Distances->Source.GetSizeX() == Resolution.X && Distances->Source.GetSizeY() == Resolution.Y;
        }
        else
#endif
        {
            bMatchingFormat = Distances->GetPixelFormat() == PF_R16F && Distances->GetArraySize() == Grid.NumSlices()
                && Distances->GetSizeX() == Resolution.X && Distances->GetSizeY() == Resolution.Y;
        }
    }
    if (!bMatchingFormat)
    {
        OutError = TEXT("Face 图集需要与角键、姿态和分辨率匹配的线性 R16F 纹理数组。");
        return false;
    }
    return true;
}

namespace
{
    // Exact endpoints are collapsed to an adjacent pair with weight 0 or 1.
    int32 FindLowerKey(TConstArrayView<float> Keys, double Angle, double& Fraction)
    {
        const int32 Lower = FMath::Clamp(Algo::UpperBound(Keys, Angle) - 1, 0, Keys.Num() - 2);
        Fraction = FMath::Clamp((Angle - Keys[Lower]) / (Keys[Lower + 1] - Keys[Lower]), 0.0, 1.0);
        return Lower;
    }
}

FNPRFaceLightAngles FNPRFaceLightAngles::FromDirection(const FVector& HeadLocalLight)
{
    const FVector Direction = HeadLocalLight.GetSafeNormal();
    FNPRFaceLightAngles Angles;
    Angles.Horizontal = FVector2D(Direction.X, Direction.Y).Size();
    Angles.YawDegrees = Angles.Horizontal > UE_DOUBLE_SMALL_NUMBER
        ? FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) : 0.0;
    Angles.PitchDegrees = FMath::RadiansToDegrees(FMath::Atan2(Direction.Z, Angles.Horizontal));
    return Angles;
}

FNPRFaceDirectionSample FNPRFaceDistanceGrid::SelectDirection(const FNPRFaceLightAngles& Angles, int32 PoseIndex) const
{
    check(YawDegrees.Num() >= 3 && PitchDegrees.Num() >= 3 && Poses.IsValidIndex(PoseIndex));

    FNPRFaceDirectionSample Sample;
    const int32 Yaw = FindLowerKey(YawDegrees, Angles.YawDegrees, Sample.Blend.X);
    const int32 Pitch = FindLowerKey(PitchDegrees, Angles.PitchDegrees, Sample.Blend.Y);
    Sample.Slices = FIntVector4(SliceIndex(Yaw, Pitch, PoseIndex), SliceIndex(Yaw + 1, Pitch, PoseIndex),
        SliceIndex(Yaw, Pitch + 1, PoseIndex), SliceIndex(Yaw + 1, Pitch + 1, PoseIndex));
    return Sample;
}
