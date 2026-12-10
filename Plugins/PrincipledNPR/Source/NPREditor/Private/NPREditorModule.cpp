#include "Modules/ModuleManager.h"
#include "NPROutlineEditorUI.h"
#include "NPRStyleBindingComponent.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "UObject/ObjectSaveContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogNPREditor, Log, All);

class FNPREditorModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        FNPROutlineEditorUI::Register();
        PreSave = FEditorDelegates::PreSaveWorldWithContext.AddRaw(this, &FNPREditorModule::BeforeSave);
        PostSave = FEditorDelegates::PostSaveWorldWithContext.AddRaw(this, &FNPREditorModule::AfterSave);
        UE_LOG(LogNPREditor, Display, TEXT("NPR editor loaded. Window > NPR Modulation opens the Principled NPR workspace."));
    }
    virtual void ShutdownModule() override
    {
        FEditorDelegates::PreSaveWorldWithContext.Remove(PreSave);
        FEditorDelegates::PostSaveWorldWithContext.Remove(PostSave);
        FNPROutlineEditorUI::Unregister();
    }

private:
    void BeforeSave(UWorld* World, FObjectPreSaveContext Context)
    {
        if (!World) return;
        auto& Bindings = ReapplyAfterSave.FindOrAdd(World);
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            for (auto* Binding : TInlineComponentArray<UNPRStyleBindingComponent*>(*It))
            {
                const bool bNeedsSaveGuard = Binding->HasEyeSettings() || Binding->HasFaceSettings() || Binding->HasHairSettings() ||
                    (!Context.IsCooking() && Binding->HasMatCapSettings());
                if (bNeedsSaveGuard && Binding->HasTrackedMaterials())
                {
                    Bindings.Add(Binding);
                    Binding->SuspendRuntimeMaterialsForSave();
                }
            }
        }
    }

    void AfterSave(UWorld* World, FObjectPostSaveContext Context)
    {
        TArray<TWeakObjectPtr<UNPRStyleBindingComponent>> Bindings;
        if (!ReapplyAfterSave.RemoveAndCopyValue(World, Bindings)) return;
        for (const auto& Weak : Bindings)
            if (auto* Binding = Weak.Get()) Binding->ResumeRuntimeMaterialsAfterSave();
    }

    FDelegateHandle PreSave, PostSave;
    TMap<UWorld*, TArray<TWeakObjectPtr<UNPRStyleBindingComponent>>> ReapplyAfterSave;
};

IMPLEMENT_MODULE(FNPREditorModule, NPREditor);
