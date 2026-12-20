// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#include "Graphs/SkillTreeGraphSchema.h"
#include "Graphs/SkillTreeGraph.h"
#include "Graphs/SkillTreeCompiler.h"
#include "EditorModes/SkillTreeEditorMode.h"
#include "SkillTree.h"
#include "SkillTreeConnectionDrawingExtension.h"
#include "Nodes/SkillTreeNodes.h"
#include "Graphs/SkillTreeConnectionDrawingPolicy.h"
#include "EdGraphNode_Comment.h"
#include "SkillEditor.h"
#include "ScopedTransaction.h"
#include "Toolkits/ToolkitManager.h"
#include "Kismet2/KismetEditorUtilities.h"

#define LOCTEXT_NAMESPACE "DialogueSchema"

void USkillTreeGraphSchema::CreateDefaultNodesForGraph(UEdGraph& Graph) const
{
	FGraphNodeCreator<USkillTreeRootNode> NodeCreator(Graph);
	USkillTreeRootNode* RootNode = NodeCreator.CreateNode();
	NodeCreator.Finalize();
}

void USkillTreeGraphSchema::GetGraphContextActions(FGraphContextMenuBuilder& ContextMenuBuilder) const
{
	GetAllNodeActions(ContextMenuBuilder);
	GetCommentAction(ContextMenuBuilder);
}

void USkillTreeGraphSchema::GetContextMenuActions(UToolMenu* Menu, UGraphNodeContextMenuContext* Context) const
{
}

const FPinConnectionResponse USkillTreeGraphSchema::CanCreateConnection(const UEdGraphPin* PinA, const UEdGraphPin* PinB) const
{
	if (!PinA || !PinB)
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("ConnectionInvalid", "Pins are invalid"));
	}

	// Make sure the pins are not on the same node
	if (PinA->GetOwningNode() == PinB->GetOwningNode())
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("ConnectionSameNode", "Both are on the same node"));
	}

	const UEdGraphPin* OutputPin = nullptr;
	const UEdGraphPin* InputPin = nullptr;
	if (PinA->Direction == EGPD_Output && PinB->Direction == EGPD_Input)
	{
		OutputPin = PinA;
		InputPin = PinB;
	}
	else if (PinA->Direction == EGPD_Input && PinB->Direction == EGPD_Output)
	{
		OutputPin = PinB;
		InputPin = PinA;
	}
	else
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, LOCTEXT("ConnectionIncompatible", "Connect an output pin to an input pin."));
	}

	FText Reason;
	if (!FSkillTreeCompiler::IsConnectionAllowed(OutputPin, InputPin, Reason))
	{
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, Reason);
	}
	
	return FPinConnectionResponse(CONNECT_RESPONSE_MAKE, FText::GetEmpty());
}

FLinearColor USkillTreeGraphSchema::GetPinTypeColor(const FEdGraphPinType& PinType) const
{
	return FLinearColor::Red;
}

FConnectionDrawingPolicy* USkillTreeGraphSchema::CreateConnectionDrawingPolicy(int32 InBackLayerID, int32 InFrontLayerID, float InZoomFactor, const FSlateRect& InClippingRect, FSlateWindowElementList& InDrawElements, UEdGraph* InGraphObj) const
{
	USkillTreeGraph* SkillTreeGraph = Cast<USkillTreeGraph>(InGraphObj);
	USkillTree* Tree = SkillTreeGraph ? SkillTreeGraph->GetSkillTree() : nullptr;
	TArray<USkillTreeConnectionDrawingExtension*> Extensions = FSkillTreeGraphConnectionDrawingPolicy::CollectExtensions(Tree);

	if (Extensions.IsEmpty())
	{
		return new FConnectionDrawingPolicy(InBackLayerID, InFrontLayerID, InZoomFactor, InClippingRect, InDrawElements);
	}

	return new FSkillTreeGraphConnectionDrawingPolicy(InBackLayerID, InFrontLayerID, InZoomFactor, InClippingRect, InDrawElements, Tree, MoveTemp(Extensions));
}

TSharedPtr<FEdGraphSchemaAction> USkillTreeGraphSchema::GetCreateCommentAction() const
{
	return TSharedPtr<FEdGraphSchemaAction>(static_cast<FEdGraphSchemaAction*>(new FSkillTreeGraphSchemaAction_NewComment));
}

void USkillTreeGraphSchema::GetPaletteActions(FGraphActionMenuBuilder& ActionMenuBuilder) const
{
	GetAllNodeActions(ActionMenuBuilder);
	GetCommentAction(ActionMenuBuilder);
}

void USkillTreeGraphSchema::GetCommentAction(FGraphActionMenuBuilder& ActionMenuBuilder) const
{
	if (!ActionMenuBuilder.FromPin)
	{
		const FText MenuDescription = LOCTEXT("AddCommentAction", "Add Comment...");
		const FText ToolTip = LOCTEXT("CreateCommentToolTip", "Creates a comment.");

		TSharedPtr<FSkillTreeGraphSchemaAction_NewComment> NewAction(new FSkillTreeGraphSchemaAction_NewComment(FText::GetEmpty(), MenuDescription, ToolTip, 0));
		ActionMenuBuilder.AddAction(NewAction);
	}
}

void USkillTreeGraphSchema::GetAllNodeActions(FGraphActionMenuBuilder& ActionMenuBuilder) const
{
	FText MenuDesc = LOCTEXT("AddSkillAction", "Add Skill");
	const FText AddToolTip = FText::Format(NSLOCTEXT("SkillTreeEditor", "NewSkillNodeTooltip", "Adds a new skill node here"), MenuDesc);
	FText Category = LOCTEXT("AddSkillAction", "Skills");
	TSharedPtr<FSkillTreeGraphSchemaAction_NewSkillNode> NewNodeAction(new FSkillTreeGraphSchemaAction_NewSkillNode(Category, MenuDesc, AddToolTip, 0));
	ActionMenuBuilder.AddAction(NewNodeAction);
}

void USkillTreeGraphSchema::AutowireNewNode(UEdGraphPin* FromPin, UEdGraphNode* ToNode) const
{
	if (!FromPin || !ToNode)
	{
		return;
	}

	for (UEdGraphPin* Pin : ToNode->Pins)
	{
		if (TryCreateConnection(FromPin, Pin))
		{
			return;
		}
	}
}

UEdGraphNode* FSkillTreeGraphSchemaAction_NewSkillNode::PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode)
{
	USkillTreeGraph* SkillGraph = Cast<USkillTreeGraph>(ParentGraph);
	USkillTree* SkillTree = SkillGraph ? SkillGraph->GetSkillTree() : nullptr;
	if (!SkillTree)
	{
		return nullptr;
	}

	FScopedTransaction Transaction(LOCTEXT("AddSkillNode", "Add Skill Node"));

	SkillTree->Modify();
	ParentGraph->Modify();

	USkill* NewSkill = SkillTree->AddSkill();

	FGraphNodeCreator<USkillNode> NodeCreator(*ParentGraph);
	USkillNode* NewNode = NodeCreator.CreateNode(bSelectNewNode);

	if (NewNode)
	{
		NewNode->Skill = NewSkill;
		NewSkill->NodeLocation = FVector2f(Location.X, Location.Y);
		NewNode->NodePosX = FMath::RoundToInt(Location.X);
		NewNode->NodePosY = FMath::RoundToInt(Location.Y);
	}
	NodeCreator.Finalize();

	if (FromPin && NewNode)
	{
		Cast<USkillTreeGraphSchema>(ParentGraph->GetSchema())->AutowireNewNode(FromPin, NewNode);
	}

	SkillTree->MarkPackageDirty();
	ParentGraph->NotifyGraphChanged();

	return NewNode;
}

UEdGraphNode* FSkillTreeGraphSchemaAction_NewComment::PerformAction(UEdGraph* ParentGraph, UEdGraphPin* FromPin, const FVector2D Location, bool bSelectNewNode)
{
	// Add menu item for creating comment boxes
	UEdGraphNode_Comment* CommentTemplate = NewObject<UEdGraphNode_Comment>();

	FVector2D SpawnLocation = Location;

	FSlateRect Bounds(FVector2f(Location.X - 25, Location.Y - 25), FVector2f(Location.X + 25, Location.Y + 25));
	TSharedPtr< IToolkit > FoundAssetEditor = FToolkitManager::Get().FindEditorForAsset(Cast<USkillTreeGraph>(ParentGraph)->GetSkillTree());
	TSharedPtr<FSkillEditor> Editor = nullptr;
	if (FoundAssetEditor.IsValid())
	{
		if ((Editor = StaticCastSharedPtr<FSkillEditor>(FoundAssetEditor)))
		{
			StaticCastSharedPtr<FSkillTreeEditorMode>(Editor->GetCurrentModePtr())->GetBoundsForSelectedNodes(Bounds, 50.f);
		}
	}

	CommentTemplate->SetBounds(Bounds);
	SpawnLocation.X = CommentTemplate->NodePosX;
	SpawnLocation.Y = CommentTemplate->NodePosY;

	return FEdGraphSchemaAction_NewNode::SpawnNodeFromTemplate<UEdGraphNode_Comment>(ParentGraph, CommentTemplate, SpawnLocation);
}

#undef LOCTEXT_NAMESPACE
