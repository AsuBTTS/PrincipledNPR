#pragma once

#include "CoreMinimal.h"

namespace NPRFaceDistanceTransform
{
    /**
     * Converts a binary UV receiver mask into a signed distance field in UV units.
     * Zero is outside the receiver, one is shadowed, and two is lit.
     * Texels outside the receiver inherit the distance of the nearest receiver texel.
     */
    bool Bake(FIntPoint Size, TConstArrayView<uint8> Mask, float DistanceLimit,
        TArray<float>& OutDistances, FString& OutError);

    bool BakeRounded(FIntPoint Size, TConstArrayView<uint8> Mask, float DistanceLimit, float RadiusUV,
        TArray<float>& OutDistances, FString& OutError);
}
