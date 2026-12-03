#pragma once

#include "CoreMinimal.h"
#include "NPRMatCapParameters.h"

class UMaterial;
class UMaterialExpressionMaterialFunctionCall;

namespace NPRMatCapGraph
{
    using namespace NPRMatCapContract;

    /** Connects the slot parameters to MF_MatCap. Output 0 is the linear emissive contribution. */
    UMaterialExpressionMaterialFunctionCall* Add(UMaterial& Material);

    bool NeedsSubstrateNormalUpgrade(const UMaterial& Material);
    void UpgradeSubstrateNormal(UMaterial& Material);
}
