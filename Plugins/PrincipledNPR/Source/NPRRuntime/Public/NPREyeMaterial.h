#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FNPREyeFrame;
struct FNPREyeParameters;
struct FNPREyeWorldFrame;

namespace NPREyeMaterial
{
    enum class ESide : uint8 { Primary, Secondary };

    NPRRUNTIME_API FName Parameter(ESide Side, const TCHAR* Field);
    NPRRUNTIME_API bool Supports(const UMaterialInterface* Material, ESide Side);
    NPRRUNTIME_API bool CanApply(const UMaterialInterface* Material, ESide Side, const FNPREyeParameters& Eye, FString& Error);
    NPRRUNTIME_API void Apply(UMaterialInstanceDynamic& Instance, ESide Side, const FNPREyeFrame& Frame,
        const FNPREyeWorldFrame& WorldFrame, const FNPREyeParameters& Eye);
    NPRRUNTIME_API void ApplyFrame(UMaterialInstanceDynamic& Instance, ESide Side, const FNPREyeWorldFrame& Frame);
}
