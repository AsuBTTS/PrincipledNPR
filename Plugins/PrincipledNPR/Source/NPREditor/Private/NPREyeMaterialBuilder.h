#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UMaterialInstanceConstant;

namespace NPREyeMaterialBuilder
{
    UMaterialInstanceConstant* Build(UMaterialInterface* Source, int32 UVChannel, bool bSharedSlot,
        FString& Error);
    UMaterialInstanceConstant* Bake(UMaterialInstanceConstant* Preview, const FString& Root,
        FString& Error);
}
