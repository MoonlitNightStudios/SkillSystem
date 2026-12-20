// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "WorkflowOrientedApp/ApplicationMode.h"


class USkillTree;
class USkillTreeWidget;
class USkillNode;
class SWidget;
class SBox;
class FToolBarBuilder;


class FSkillTreeEditorMode : public FApplicationMode
{

public:
	
	void Init(USkillTree* InSkillTree);

	FSkillTreeEditorMode(FName InModeName);
	virtual void RegisterTabFactories(TSharedPtr<class FTabManager> InTabManager) override;
	//virtual void PreDeactivateMode() override;
	//virtual void PostActivateMode() override;

	bool GetBoundsForSelectedNodes(class FSlateRect& Rect, float Padding);

protected:

	void OnSelectedNodesChanged(const FGraphPanelSelectionSet& SelectionSet);
	void OnPropertiesChanged(const FPropertyChangedEvent& PropertyChangedEvent);

	/** Adds the Compile button to the asset editor toolbar. */
	void FillToolbar(FToolBarBuilder& ToolbarBuilder);

	/** Compiles graph edge data into runtime connection data on the skill tree asset. */
	void CompileSkillTree();
	bool CanCompileSkillTree() const;
	void ToggleSkillTreePreview();
	bool IsSkillTreePreviewVisible() const;
	void RefreshSkillTreePreview();
	
	TSharedPtr<IDetailsView> PropertiesView;
	TSharedPtr<SGraphEditor> GraphCanvas;
	TSharedPtr<SWidget> GraphArea;
	TSharedPtr<SBox> SkillTreePreviewBox;
	TStrongObjectPtr<USkillTreeWidget> SkillTreePreviewWidget;
	USkillTree* SkillTree = nullptr;
	bool bShowingSkillTreePreview = false;

	/** Command list for this editor */
	TSharedPtr<FUICommandList> GraphEditorCommands;

public:
	
	/** The preview scene that owns the preview GUI */
	FPreviewScene PreviewScene;
	
private:

	/** Select every node in the graph */
	void SelectAllNodes();

	/** Whether we can select every node */
	bool CanSelectAllNodes() const;

	/** Remove the currently selected nodes from editor view*/
	void RemoveSelectedNodes();
	void RemoveNodes(const TSet<UObject*>& NodesToRemove);

	/** Whether we are able to remove the currently selected nodes */
	bool CanRemoveNodes() const;

};
