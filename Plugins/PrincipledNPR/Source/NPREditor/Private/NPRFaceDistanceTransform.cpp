#include "NPRFaceDistanceTransform.h"

#include <limits>

namespace
{
    constexpr double InfiniteDistance = std::numeric_limits<double>::infinity();

    // Each site supplies a parabola: its previous squared distance plus the new axis cost.
    // Keep only sites on the lower envelope and the positions where they exchange dominance.
    void EvaluateDistanceLine(TConstArrayView<double> Input, double ScaleSquared,
        TArray<int32>& Sites, TArray<double>& Starts, TArray<int32>& Nearest)
    {
        Sites.Reset();
        Starts.Reset();
        for (int32 Index = 0; Index < Input.Num(); ++Index)
        {
            if (!FMath::IsFinite(Input[Index]))
            {
                continue;
            }

            double Start = -InfiniteDistance;
            while (!Sites.IsEmpty())
            {
                const int32 Previous = Sites.Last();
                Start = (Input[Index] - Input[Previous])
                    / (2.0 * ScaleSquared * (Index - Previous)) + 0.5 * (Index + Previous);
                if (Start > Starts.Last())
                {
                    break;
                }
                Sites.Pop(EAllowShrinking::No);
                Starts.Pop(EAllowShrinking::No);
                Start = -InfiniteDistance;
            }
            Sites.Add(Index);
            Starts.Add(Start);
        }

        Nearest.Init(INDEX_NONE, Input.Num());
        if (Sites.IsEmpty())
        {
            return;
        }

        int32 Site = 0;
        for (int32 Index = 0; Index < Input.Num(); ++Index)
        {
            while (Site + 1 < Sites.Num() && Starts[Site + 1] < Index)
            {
                ++Site;
            }
            Nearest[Index] = Sites[Site];
        }
    }

    TArray<int32> FindNearest(FIntPoint Size, TConstArrayView<uint8> Mask, uint8 Label)
    {
        const double UStep = 1.0 / Size.X;
        const double VStep = 1.0 / Size.Y;
        const double UCost = UStep * UStep;
        const double VCost = VStep * VStep;
        TArray<int32> RowSite;
        TArray<int32> NearestTexels;
        RowSite.SetNumUninitialized(Mask.Num());
        NearestTexels.SetNumUninitialized(Mask.Num());

        TArray<double> Line;
        TArray<int32> Sites, Nearest;
        TArray<double> Starts;
        Line.SetNumUninitialized(Size.X);
        for (int32 Y = 0; Y < Size.Y; ++Y)
        {
            for (int32 X = 0; X < Size.X; ++X)
            {
                const uint8 Texel = Mask[Y * Size.X + X];
                const bool bIsSite = Label == 0 ? Texel != 0 : Texel == Label;
                Line[X] = bIsSite ? 0.0 : InfiniteDistance;
            }
            EvaluateDistanceLine(Line, UCost, Sites, Starts, Nearest);
            for (int32 X = 0; X < Size.X; ++X)
            {
                RowSite[Y * Size.X + X] = Nearest[X];
            }
        }

        Line.SetNumUninitialized(Size.Y);
        for (int32 X = 0; X < Size.X; ++X)
        {
            for (int32 Y = 0; Y < Size.Y; ++Y)
            {
                const int32 RowX = RowSite[Y * Size.X + X];
                Line[Y] = RowX == INDEX_NONE ? InfiniteDistance
                    : UCost * FMath::Square(static_cast<double>(X - RowX));
            }
            EvaluateDistanceLine(Line, VCost, Sites, Starts, Nearest);
            for (int32 Y = 0; Y < Size.Y; ++Y)
            {
                const int32 SourceY = Nearest[Y];
                NearestTexels[Y * Size.X + X] = SourceY == INDEX_NONE ? INDEX_NONE
                    : SourceY * Size.X + RowSite[SourceY * Size.X + X];
            }
        }
        return NearestTexels;
    }
}

bool NPRFaceDistanceTransform::Bake(FIntPoint Size, TConstArrayView<uint8> Mask,
    float DistanceLimit, TArray<float>& OutDistances, FString& OutError)
{
    OutError.Reset();
    if (Size.X <= 0 || Size.Y <= 0 || int64(Size.X) * Size.Y != Mask.Num()
        || !FMath::IsFinite(DistanceLimit) || DistanceLimit <= 0.0f)
    {
        OutError = TEXT("Face 距离场需要有效的纹理尺寸、接收遮罩和正的 UV 距离上限。");
        return false;
    }

    bool bHasLit = false;
    bool bHasShadow = false;
    bool bNeedsPadding = false;
    for (uint8 Texel : Mask)
    {
        if (Texel > 2)
        {
            OutError = TEXT("Face 烘焙遮罩只接受 0（岛外）、1（暗）和 2（亮）。");
            return false;
        }
        bHasLit |= Texel == 2;
        bHasShadow |= Texel == 1;
        bNeedsPadding |= Texel == 0;
    }

    if (!bHasLit && !bHasShadow)
    {
        OutError = TEXT("Face 烘焙遮罩没有接收光照的 UV 像素。");
        return false;
    }

    if (!bHasLit || !bHasShadow)
    {
        OutDistances.Init(bHasLit ? DistanceLimit : -DistanceLimit, Mask.Num());
        return true;
    }

    const TArray<int32> NearestLit = FindNearest(Size, Mask, 2);
    const TArray<int32> NearestShadow = FindNearest(Size, Mask, 1);
    OutDistances.SetNumUninitialized(Mask.Num());
    for (int32 Index = 0; Index < Mask.Num(); ++Index)
    {
        if (Mask[Index] == 0)
        {
            continue;
        }
        const bool bIsLit = Mask[Index] == 2;
        const int32 Opposite = bIsLit ? NearestShadow[Index] : NearestLit[Index];
        const double U = double(Index % Size.X - Opposite % Size.X) / Size.X;
        const double V = double(Index / Size.X - Opposite / Size.X) / Size.Y;
        const float Magnitude = FMath::Min(DistanceLimit, static_cast<float>(FMath::Sqrt(U * U + V * V)));
        OutDistances[Index] = bIsLit ? Magnitude : -Magnitude;
    }

    if (bNeedsPadding)
    {
        const TArray<int32> NearestReceiver = FindNearest(Size, Mask, 0);
        for (int32 Index = 0; Index < Mask.Num(); ++Index)
        {
            if (Mask[Index] == 0)
            {
                OutDistances[Index] = OutDistances[NearestReceiver[Index]];
            }
        }
    }
    return true;
}

namespace
{
    void BlurDistanceAxis(TConstArrayView<float> Source, TArrayView<float> Target,
        int32 Length, int32 Lines, int32 Along, int32 Across, int32 Radius)
    {
        const double Scale = 1.0 / (2 * Radius + 1);
        for (int32 Line = 0; Line < Lines; ++Line)
        {
            const int32 Base = Line * Across;
            const auto At = [Source, Base, Along, Length](int32 Index)
            {
                return Source[Base + FMath::Clamp(Index, 0, Length - 1) * Along];
            };
            double Sum = 0.0;
            for (int32 Index = -Radius; Index <= Radius; ++Index)
            {
                Sum += At(Index);
            }
            for (int32 Index = 0; Index < Length; ++Index)
            {
                Target[Base + Index * Along] = float(Sum * Scale);
                Sum += At(Index + Radius + 1) - At(Index - Radius);
            }
        }
    }
}

bool NPRFaceDistanceTransform::BakeRounded(FIntPoint Size, TConstArrayView<uint8> Mask, float DistanceLimit,
    float RadiusUV, TArray<float>& OutDistances, FString& OutError)
{
    if (!FMath::IsFinite(RadiusUV) || RadiusUV < 0.f || RadiusUV > 0.1f)
    {
        OutError = TEXT("Face 拐角圆顺半径需要在 0–0.1 UV。");
        return false;
    }
    if (RadiusUV == 0.f)
    {
        return Bake(Size, Mask, DistanceLimit, OutDistances, OutError);
    }

    TArray<float> Field;
    if (!Bake(Size, Mask, FMath::Max(DistanceLimit, 3.f * RadiusUV), Field, OutError))
    {
        return false;
    }
    const int32 RadiusU = FMath::RoundToInt(RadiusUV * Size.X);
    const int32 RadiusV = FMath::RoundToInt(RadiusUV * Size.Y);
    TArray<float> Scratch;
    Scratch.SetNumUninitialized(Mask.Num());

    // Three separable box passes approximate a Gaussian over the contour in UV units.
    for (int32 Pass = 0; Pass < 3; ++Pass)
    {
        BlurDistanceAxis(Field, Scratch, Size.X, Size.Y, 1, Size.X, RadiusU);
        BlurDistanceAxis(Scratch, Field, Size.Y, Size.X, Size.X, 1, RadiusV);
    }
    TArray<uint8> RoundedMask;
    RoundedMask.SetNumUninitialized(Mask.Num());
    for (int32 Index = 0; Index < Mask.Num(); ++Index)
    {
        RoundedMask[Index] = Mask[Index] == 0 ? 0 : Field[Index] >= 0.f ? 2 : 1;
    }

    // Restore true Euclidean signed distances to the rounded contour.
    return Bake(Size, RoundedMask, DistanceLimit, OutDistances, OutError);
}
