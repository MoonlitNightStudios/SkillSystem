// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "EditorModes/SkillTreeEditorMode.h"
#include "Graphs/SkillTreeCompiler.h"
#include "Graphs/SkillTreeGraph.h"
#include "Graphs/SkillTreeGraphSchema.h"
#include "Nodes/SkillTreeNodes.h"
#include "SkillTree.h"
#include "SkillTreeWidget.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "IStructureDetailsView.h"
#include "Rendering/DrawElements.h"
#include "SGraphPanel.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Textures/SlateIcon.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "SkillTreeEditorMode"


FSkillTreeEditorMode::FSkillTreeEditorMode(FName InModeName) : FApplicationMode(InModeName),
	PreviewScene(FPreviewScene::ConstructionValues().AllowAudioPlayback(true).ShouldSimulatePhysics(false))
{
	PreviewScene.GetWorld()->SetBegunPlay(false);
	
	TabLayout = FTabManager::NewLayout("SkillTreeLayout")
		->AddArea
		(
			FTabManager::NewPrimaryArea()->SetOrientation(Orient_Horizontal)
			->Split
			(
				//DetailsPanel
				FTabManager::NewStack()
				->SetSizeCoefficient(0.2f)
				->AddTab("DetailsTab", ETabState::OpenedTab)
			)
			->Split
			(
				// Graph canvas
				FTabManager::NewStack()
				->SetSizeCoefficient(0.8f)
				->SetHideTabWell(true)
				->AddTab("GraphCanvas", ETabState::OpenedTab)
			)
		);
}

void FSkillTreeEditorMode::Init(USkillTree* InSkillTree)
{
	SkillTree = InSkillTree;

	FDetailsViewArgs Args;
	Args.bHideSelectionTip = true;
	//Args.NotifyHook = this;

	FStructureDetailsViewArgs StructViewArgs;

	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertiesView = PropertyModule.CreateDetailView(Args);
	PropertiesView->OnFinishedChangingProperties().AddRaw(this, &FSkillTreeEditorMode::OnPropertiesChanged);
	PropertiesView->SetObject(InSkillTree);

	// Customize the appearance of the graph.
	FGraphAppearanceInfo AppearanceInfo;
	AppearanceInfo.CornerText = LOCTEXT("SkillTreeGraphCornerText", "SKILL TREE");
	AppearanceInfo.InstructionText = LOCTEXT("SkillTreeGraphInstructionText", "Right Click to add new nodes.");

	if (!GraphEditorCommands.IsValid())
	{
		GraphEditorCommands = MakeShareable(new FUICommandList);

		// Editing commands
		GraphEditorCommands->MapAction(FGenericCommands::Get().SelectAll,
			FExecuteAction::CreateSP(this, &FSkillTreeEditorMode::SelectAllNodes),
			FCanExecuteAction::CreateSP(this, &FSkillTreeEditorMode::CanSelectAllNodes)
		);

		GraphEditorCommands->MapAction(FGenericCommands::Get().Delete,
			FExecuteAction::CreateSP(this, &FSkillTreeEditorMode::RemoveSelectedNodes),
			FCanExecuteAction::CreateSP(this, &FSkillTreeEditorMode::CanRemoveNodes)
		);
	}

	// Register the compile action in the asset editor toolbar.
	ToolbarExtender = MakeShareable(new FExtender());
	ToolbarExtender->AddToolBarExtension("Asset", EExtensionHook::After, GraphEditorCommands,
		FToolBarExtensionDelegate::CreateSP(this, &FSkillTreeEditorMode::FillToolbar));

	// Ensure graph exists (or rebuild from compiled data for legacy/duplicated assets).
	USkillTreeGraph* SkillTreeGraph = FSkillTreeCompiler::EnsureGraph(InSkillTree);
	if (SkillTreeGraph)
	{
		SkillTreeGraph->SetPreviewWorld(PreviewScene.GetWorld());
	}

	SGraphEditor::FGraphEditorEvents InEvents;
	//InEvents.OnNodeDoubleClicked
	InEvents.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP(this, &FSkillTreeEditorMode::OnSelectedNodesChanged);

	GraphCanvas = SNew(SGraphEditor)
		.AdditionalCommands(GraphEditorCommands)
		.IsEditable(true)
		.Visibility_Lambda([this] { return bShowingSkillTreePreview ? EVisibility::Collapsed : EVisibility::Visible; })
		.Appearance(AppearanceInfo)
		.GraphToEdit(SkillTreeGraph)
		.GraphEvents(InEvents)
		.ShowGraphStateOverlay(false);

	SAssignNew(SkillTreePreviewBox, SBox)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill);

	GraphArea = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			GraphCanvas.ToSharedRef()
		]
		+ SOverlay::Slot()
		[
			SNew(SScaleBox)
			.Visibility_Lambda([this] { return bShowingSkillTreePreview ? EVisibility::Visible : EVisibility::Collapsed; })
			.Stretch(EStretch::ScaleToFit)
			[
				SkillTreePreviewBox.ToSharedRef()
			]
		];

	RefreshSkillTreePreview();
}

void FSkillTreeEditorMode::FillToolbar(FToolBarBuilder& ToolbarBuilder)
{
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FSkillTreeEditorMode::CompileSkillTree),
			FCanExecuteAction::CreateSP(this, &FSkillTreeEditorMode::CanCompileSkillTree)),
		NAME_None,
		LOCTEXT("CompileSkillTreeLabel", "Compile"),
		LOCTEXT("CompileSkillTreeTooltip", "Compile graph connections into runtime skill data."),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Confirm")
	);

	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FSkillTreeEditorMode::ToggleSkillTreePreview),
			FCanExecuteAction(),
			FIsActionChecked::CreateSP(this, &FSkillTreeEditorMode::IsSkillTreePreviewVisible)),
		NAME_None,
		LOCTEXT("SkillTreePreviewLabel", "Preview"),
		LOCTEXT("SkillTreePreviewTooltip", "Show the compiled skill tree preview in the graph area."),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Visibility"),
		EUserInterfaceActionType::ToggleButton
	);
}

void FSkillTreeEditorMode::CompileSkillTree()
{
	if (!SkillTree)
	{
		return;
	}

	if (FSkillTreeCompiler::Compile(SkillTree))
	{
		if (GraphCanvas.IsValid())
		{
			GraphCanvas->NotifyGraphChanged();
		}
		if (PropertiesView.IsValid())
		{
			PropertiesView->ForceRefresh();
		}
		RefreshSkillTreePreview();
	}
}

bool FSkillTreeEditorMode::CanCompileSkillTree() const
{
	return SkillTree != nullptr;
}

void FSkillTreeEditorMode::ToggleSkillTreePreview()
{
	bShowingSkillTreePreview = !bShowingSkillTreePreview;
	if (bShowingSkillTreePreview)
	{
		RefreshSkillTreePreview();
	}
}

bool FSkillTreeEditorMode::IsSkillTreePreviewVisible() const
{
	return bShowingSkillTreePreview;
}

void FSkillTreeEditorMode::RefreshSkillTreePreview()
{
	if (!SkillTreePreviewBox.IsValid())
	{
		return;
	}

	SkillTreePreviewWidget.Reset();
	if (!SkillTree)
	{
		SkillTreePreviewBox->SetContent(SNew(STextBlock).Text(LOCTEXT("MissingSkillTree", "Select a skill tree asset to preview it.")));
		return;
	}

	if (!SkillTree->bHasCompiledData)
	{
		SkillTreePreviewBox->SetContent(SNew(STextBlock).Text(LOCTEXT("UncompiledSkillTreePreview", "Compile the graph to build the runtime preview.")));
		return;
	}

	TSubclassOf<USkillTreeWidget> PreviewWidgetClass = SkillTree->SkillTreeWidgetClass;
	if (!PreviewWidgetClass)
	{
		PreviewWidgetClass = USkillTreeWidget::StaticClass();
	}
	USkillTreeWidget* PreviewWidget = NewObject<USkillTreeWidget>(PreviewScene.GetWorld(), PreviewWidgetClass, NAME_None, RF_Transient);
	if (!PreviewWidget || !PreviewWidget->Initialize())
	{
		SkillTreePreviewBox->SetContent(SNew(STextBlock).Text(LOCTEXT("InvalidSkillTreeWidgetClass", "The selected Skill Tree Widget could not be initialized.")));
		return;
	}

	PreviewWidget->SetEditorPreview(true);
	PreviewWidget->SetSkillTree(SkillTree);
	SkillTreePreviewWidget = TStrongObjectPtr<USkillTreeWidget>(PreviewWidget);
	SkillTreePreviewBox->SetContent(PreviewWidget->TakeWidget());
}

void FSkillTreeEditorMode::RegisterTabFactories(TSharedPtr<class FTabManager> InTabManager)
{
	RegisterTabFactoriesWithAppAndManager(GetHost().Get(), InTabManager.ToSharedRef());

	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("SkillTreeEditorMenuCategoryName", "Skill Tree Editor"));

	InTabManager->RegisterTabSpawner("GraphCanvas", FOnSpawnTab::CreateLambda([this](const FSpawnTabArgs&)
	{
		return SNew(SDockTab)
		[
			GraphArea.IsValid() ? GraphArea.ToSharedRef() : GraphCanvas.ToSharedRef()
		];
	})
	)
		.SetDisplayName(LOCTEXT("GraphCanvasDisplayName", "Graph canvas"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		;

	InTabManager->RegisterTabSpawner("DetailsTab", FOnSpawnTab::CreateLambda([this](const FSpawnTabArgs&)
	{
		return SNew(SDockTab)
		[
			PropertiesView.ToSharedRef()
		];
	})
	)
		.SetDisplayName(LOCTEXT("SkillTreeDetailsDisplayName", "Details"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef())
		;
}

bool FSkillTreeEditorMode::GetBoundsForSelectedNodes(FSlateRect& Rect, float Padding)
{
	return GraphCanvas->GetBoundsForSelectedNodes(Rect, Padding);
}

void FSkillTreeEditorMode::OnSelectedNodesChanged(const FGraphPanelSelectionSet& SelectionSet)
{
	TArray<UObject*> Entities;
	for (UObject* Object : SelectionSet)
	{
		if (USkillTreeGraphNode_Base* Node = Cast<USkillTreeGraphNode_Base>(Object))
		{
			Entities.Add(Node->GetWrappedObject());
		}
	}
	if (Entities.Num() > 0)
	{
		PropertiesView->SetObjects(Entities);
	}
	else if (USkillTreeGraph* Graph = GraphCanvas.IsValid() ? Cast<USkillTreeGraph>(GraphCanvas->GetCurrentGraph()) : nullptr)
	{
		PropertiesView->SetObject(Graph->GetSkillTree());
	}
}

void FSkillTreeEditorMode::OnPropertiesChanged(const FPropertyChangedEvent& PropertyChangedEvent)
{
	if (SkillTree)
	{
		SkillTree->MarkPackageDirty();
	}
	if (GraphCanvas.IsValid())
	{
		GraphCanvas->NotifyGraphChanged();
	}
	RefreshSkillTreePreview();
}

void FSkillTreeEditorMode::SelectAllNodes()
{
	GraphCanvas->SelectAllNodes();
}

bool FSkillTreeEditorMode::CanSelectAllNodes() const
{
	return true;
}

void FSkillTreeEditorMode::RemoveSelectedNodes()
{
	RemoveNodes(GraphCanvas->GetSelectedNodes());
	GraphCanvas->ClearSelectionSet();
}

void FSkillTreeEditorMode::RemoveNodes(const TSet<UObject*>& NodesToRemove)
{
	if (NodesToRemove.Num() == 0)
	{
		return;
	}

	FScopedTransaction Transaction(LOCTEXT("RemoveSkillTreeNodes", "Remove Skill Tree Nodes"));

	if (SkillTree)
	{
		SkillTree->Modify();
	}
	if (GraphCanvas.IsValid())
	{
		if (UEdGraph* Graph = GraphCanvas->GetCurrentGraph())
		{
			Graph->Modify();
		}
	}

	for (UObject* SelectedNode : NodesToRemove)
	{
		UEdGraphNode* Node = Cast<UEdGraphNode>(SelectedNode);
		if (Node && Node->CanUserDeleteNode())
		{
			Node->Modify();
			Node->DestroyNode();
		}
	}

	if (SkillTree)
	{
		SkillTree->MarkPackageDirty();
	}
	if (GraphCanvas.IsValid())
	{
		GraphCanvas->NotifyGraphChanged();
	}
}

bool FSkillTreeEditorMode::CanRemoveNodes() const
{
	return GraphCanvas->GetSelectedNodes().Num() > 0;
}

#undef LOCTEXT_NAMESPACE
