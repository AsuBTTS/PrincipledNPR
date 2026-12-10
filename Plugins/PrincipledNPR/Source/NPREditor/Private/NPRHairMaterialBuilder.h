#pragma once

#include "CoreMinimal.h"
#include "NPRHairParameters.h"

class UMaterialInstanceConstant;
class UMaterialInterface;

namespace NPRHairMaterialBuilder
{
    UMaterialInstanceConstant* Build(UMaterialInterface* Source, FString& Error, ENPRHairModel Model = ENPRHairModel::Texture,
        bool bFaceShadowOverlay = false, bool bRequireBangs = false);
}
