#if WITH_DEV_AUTOMATION_TESTS

#include "Components/MeshComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "NPREyeMaterial.h"
#include "NPRStyleBindingComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPREyeRestoredMapTest, "NPR.Eye.RestoredMap",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FNPREyeRestoredMapTest::RunTest(const FString&)
{
    TSet<ENPREyeDepthMode> Modes;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        UWorld* World = Context.World();
        if (!World || !World->IsGameWorld() || World->GetMapName() != TEXT("L_NPREye_Demo"))
        {
            continue;
        }
        for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
        {
            auto* Mesh = Actor->FindComponentByClass<UMeshComponent>();
            auto* Binding = Actor->FindComponentByClass<UNPRStyleBindingComponent>();
            if (!Mesh || !Binding)
            {
                continue;
            }
            const FNPREyeSlot* Slot = Binding->FindEye(Mesh, 0);
            if (!TestNotNull(TEXT("The cooked mesh slot has its serialized binding"), Slot))
            {
                continue;
            }
            auto* MID = Binding->GetOwnedMaterial(Mesh, 0);
            if (!TestTrue(TEXT("Registration reinstates the MID from the cooked derivative"),
                MID && Mesh->GetMaterial(0) == MID && MID->Parent == Slot->Derived && Slot->Source != Slot->Derived))
            {
                continue;
            }
            const ENPREyeDepthMode Mode = Slot->Primary.Overrides.Values.DepthMode;
            const auto Parameter = [](const TCHAR* Name)
            {
                return FHashedMaterialParameterInfo(NPREyeMaterial::Parameter(NPREyeMaterial::ESide::Primary, Name));
            };
            FLinearColor Trace;
            UTexture* Texture = nullptr;
            TestTrue(TEXT("The cooked optical mode reaches the MID"),
                MID->GetVectorParameterValue(Parameter(TEXT("TraceSettings")), Trace) &&
                Trace.R == static_cast<float>(Mode));
            TestTrue(TEXT("The cooked Iris texture reaches the MID"),
                MID->GetTextureParameterValue(Parameter(TEXT("IrisTexture")), Texture) &&
                Texture && Texture == Slot->Primary.Overrides.Values.IrisTexture);
            const FNPREyeSlot Saved = *Slot;
            FNPREyeSlot Disabled = Saved;
            Disabled.Primary.Overrides.Fields.Add(GET_MEMBER_NAME_CHECKED(FNPREyeParameters, bEnabled));
            Disabled.Primary.Overrides.Values.bEnabled = false;
            FString Error;
            TestTrue(TEXT("Disabling the cooked slot restores its source"),
                Binding->ConfigureEye(Disabled, Error) && Mesh->GetMaterial(0) == Saved.Source);
            TestTrue(TEXT("The cooked slot can reapply"),
                Binding->ConfigureEye(Saved, Error) && Binding->GetOwnedMaterial(Mesh, 0));
            Modes.Add(Mode);
        }
    }
    return TestEqual(TEXT("The cooked demo restored five distinct optical modes"), Modes.Num(), 5);
}

#endif
