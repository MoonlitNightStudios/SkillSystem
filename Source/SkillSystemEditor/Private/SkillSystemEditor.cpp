// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#include "SkillSystemEditor.h"
#include "AssetToolsModule.h"
#include "AssetTypeActions/SkillTreeAssetTypeActions.h"

#define LOCTEXT_NAMESPACE "FSkillSystemEditorModule"

EAssetTypeCategories::Type SkillAssetsCategory = EAssetTypeCategories::Misc;

void FSkillSystemEditorModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	SkillAssetsCategory = AssetTools.RegisterAdvancedAssetCategory(FName(TEXT("SkillAssetsCategory")), LOCTEXT("SkillAssetsCategory", "Skill system"));

	SkillTreeAssetTypeActions = MakeShareable(new FSkillTreeAssetTypeActions());
	AssetTools.RegisterAssetTypeActions(SkillTreeAssetTypeActions.ToSharedRef());
}

void FSkillSystemEditorModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.
	if (SkillTreeAssetTypeActions.IsValid() && FModuleManager::Get().IsModuleLoaded("AssetTools"))
	{
		IAssetTools& AssetTools = FModuleManager::GetModuleChecked<FAssetToolsModule>("AssetTools").Get();
		AssetTools.UnregisterAssetTypeActions(SkillTreeAssetTypeActions.ToSharedRef());
		SkillTreeAssetTypeActions.Reset();
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FSkillSystemEditorModule, SkillSystemEditor)
