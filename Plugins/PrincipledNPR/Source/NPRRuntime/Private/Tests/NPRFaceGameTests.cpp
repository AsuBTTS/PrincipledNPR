#if WITH_DEV_AUTOMATION_TESTS

#include "Components/MeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2DArray.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "NPRFaceDistanceAtlas.h"
#include "NPRStyleBindingComponent.h"
#include "NPRStyleProfile.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPRFaceRestoredMapTest, "NPR.Face.RestoredMap",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FNPRFaceRestoredMapTest::RunTest(const FString&)
{
    int32 RestoredSlots = 0;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (!World || !World->IsGameWorld() || World->GetMapName() != TEXT("L_FaceBinding"))
            continue;

        for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
        {
            auto* Mesh = Actor->FindComponentByClass<UMeshComponent>();
            auto* Binding = Actor->FindComponentByClass<UNPRStyleBindingComponent>();
            if (!Mesh || !Binding)
                continue;

            for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
            {
                const FNPRFaceSlot* Found = Binding->FindFace(Mesh, Index);
                if (!Found)
                    continue;

                const FNPRFaceSlot Saved = *Found;
                auto* Instance = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
                if (!TestTrue(TEXT("Cooked Face slot recreates its dynamic instance"),
                    Instance && Instance->Parent == Saved.Material && Saved.Source != Saved.Material))
                    return false;

                FNPRFaceParameters Parameters;
                FString Error;
                if (!TestTrue(TEXT("Saved Face profile resolves"), Saved.Profile &&
                    Saved.Profile->ResolveFaceParameters(Saved.Overrides, Parameters, Error)))
                    return false;

                UTexture* Array = nullptr;
                const FHashedMaterialParameterInfo AtlasParameter(TEXT("NPR_Face_MultiAtlas"));
                TestTrue(TEXT("Cooked R16F atlas is valid and bound"),
                    Parameters.MultiAtlas && Parameters.MultiAtlas->Validate(Error) &&
                    Instance->GetTextureParameterValue(AtlasParameter, Array) &&
                    Array == Parameters.MultiAtlas->Distances);

                FNPRFaceSlot Disabled = Saved;
                const auto MultiWeight = GET_MEMBER_NAME_CHECKED(FNPRFaceParameters, MultiWeight);
                Disabled.Overrides.Fields.Add(MultiWeight);
                Disabled.Overrides.Values.MultiWeight = 0.f;
                TestTrue(TEXT("An explicit zero restores the original material"),
                    Binding->ConfigureFace(Disabled, Error) && Mesh->GetMaterial(Index) == Saved.Source);
                TestTrue(TEXT("Restoring inheritance reapplies the Face material"),
                    Binding->ConfigureFace(Saved, Error) && Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index)));
                ++RestoredSlots;
            }
        }
    }
    return TestEqual(TEXT("One saved Face slot was loaded from the cooked verification map"), RestoredSlots, 1);
}

#endif
