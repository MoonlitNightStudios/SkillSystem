// Copyright Moonlit Night Studios Ltd. All rights reserved.

#include "Graphs/SkillTreeCompiler.h"

#include "Graphs/SkillTreeGraph.h"
#include "Graphs/SkillTreeGraphSchema.h"
#include "Nodes/SkillTreeNodes.h"
#include "Skill.h"
#include "SkillTree.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "Misc/Guid.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "FSkillTreeCompiler"

namespace
{
	UEdGraphPin* FindPinByDirection(const UEdGraphNode* Node, EEdGraphPinDirection Direction)
	{
		if (!Node)
		{
			return nullptr;
		}

		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Direction)
			{
				return Pin;
			}
		}
		return nullptr;
	}

	bool IsNodeReachableThroughOutputs(const UEdGraphNode* StartNode, const UEdGraphNode* TargetNode)
	{
		if (!StartNode || !TargetNode)
		{
			return false;
		}

		TArray<const UEdGraphNode*> Stack;
		TSet<const UEdGraphNode*> Visited;
		Stack.Add(StartNode);

		while (Stack.Num() > 0)
		{
			const UEdGraphNode* CurrentNode = Stack.Pop(EAllowShrinking::No);
			if (CurrentNode == TargetNode)
			{
				return true;
			}

			if (!CurrentNode || Visited.Contains(CurrentNode))
			{
				continue;
			}
			Visited.Add(CurrentNode);

			for (const UEdGraphPin* Pin : CurrentNode->Pins)
			{
				if (!Pin || Pin->Direction != EGPD_Output)
				{
					continue;
				}

				for (const UEdGraphPin* LinkedPin : Pin->LinkedTo)
				{
					if (LinkedPin && LinkedPin->GetOwningNode())
					{
						Stack.Add(LinkedPin->GetOwningNode());
					}
				}
			}
		}

		return false;
	}

	USkillNode* CreateSkillNode(UEdGraph* Graph, USkill* Skill, int32 SkillIndex, bool bUseFallbackLocation)
	{
		FVector2f Location = Skill->NodeLocation;
		if (bUseFallbackLocation && Location.IsNearlyZero())
		{
			Location = FVector2f((SkillIndex % 4) * 300.f, -(SkillIndex / 4 + 1) * 220.f);
		}

		FGraphNodeCreator<USkillNode> NodeCreator(*Graph);
		USkillNode* Node = NodeCreator.CreateNode(false);
		Node->Skill = Skill;
		Node->NodePosX = FMath::RoundToInt(Location.X);
		Node->NodePosY = FMath::RoundToInt(Location.Y);
		NodeCreator.Finalize();
		return Node;
	}
}

bool FSkillTreeCompiler::IsConnectionAllowed(const UEdGraphPin* OutputPin, const UEdGraphPin* InputPin, FText& OutReason)
{
	const UEdGraphNode* OutputNode = OutputPin ? OutputPin->GetOwningNode() : nullptr;
	const UEdGraphNode* InputNode = InputPin ? InputPin->GetOwningNode() : nullptr;
	if (!OutputNode || !InputNode)
	{
		OutReason = LOCTEXT("InvalidConnectionPins", "Connection pins are invalid.");
		return false;
	}

	if (OutputNode == InputNode)
	{
		OutReason = LOCTEXT("ConnectionSameNode", "Both pins are on the same node.");
		return false;
	}

	const bool bOutputIsSkill = OutputNode->IsA<USkillNode>();
	const bool bInputIsSkill = InputNode->IsA<USkillNode>();

	if (bOutputIsSkill && bInputIsSkill)
	{
		// Edge direction is Parent (output) -> Child (input). Adding it creates a cycle if the
		// prospective child can already reach the prospective parent through existing child links.
		if (IsNodeReachableThroughOutputs(InputNode, OutputNode))
		{
			OutReason = LOCTEXT("ConnectionCreatesCycle", "This connection would create a cycle in the skill tree.");
			return false;
		}
	}
	else if (!bOutputIsSkill && !OutputNode->IsA<USkillTreeRootNode>())
	{
		OutReason = LOCTEXT("ConnectionInvalidOutputNode", "Only root or skill nodes can start a connection.");
		return false;
	}

	if (!bInputIsSkill)
	{
		OutReason = LOCTEXT("ConnectionInvalidInputNode", "Connections must end at a skill node.");
		return false;
	}

	return true;
}

USkillTreeGraph* FSkillTreeCompiler::EnsureGraph(USkillTree* Tree)
{
	if (!Tree)
	{
		return nullptr;
	}

	USkillTreeGraph* Graph = Cast<USkillTreeGraph>(Tree->Graph);
	if (Graph && Graph->GetSkillTree() != Tree)
	{
		// Stale shared graph (e.g. from a duplicate); rebuild against this tree.
		Graph = nullptr;
	}

	if (Graph)
	{
		const bool bHasRootNode = Graph->Nodes.ContainsByPredicate([](const UEdGraphNode* Node)
		{
			return Node && Node->IsA<USkillTreeRootNode>();
		});
		if (!bHasRootNode)
		{
			FScopedTransaction Transaction(LOCTEXT("InitializeSkillTreeRoot", "Initialize Skill Tree Graph"));
			Graph->Modify();
			Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
			Tree->MarkPackageDirty();
		}
		return Graph;
	}

	FScopedTransaction Transaction(LOCTEXT("InitializeSkillTreeGraph", "Initialize Skill Tree Graph"));
	Tree->Modify();

	Graph = NewObject<USkillTreeGraph>(Tree, USkillTreeGraph::StaticClass(), NAME_None, RF_Transactional);
	Graph->SkillTree = Tree;
	Graph->Schema = USkillTreeGraphSchema::StaticClass();
	Tree->Graph = Graph;
	Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);

	TMap<USkill*, USkillNode*> SkillNodes;
	for (int32 SkillIndex = 0; SkillIndex < Tree->Skills.Num(); ++SkillIndex)
	{
		USkill* Skill = Tree->Skills[SkillIndex];
		if (!Skill)
		{
			continue;
		}

		USkillNode* Node = CreateSkillNode(Graph, Skill, SkillIndex, !Tree->bHasCompiledData);
		SkillNodes.Add(Skill, Node);
	}

	if (Tree->bHasCompiledData)
	{
		USkillTreeRootNode* RootNode = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (USkillTreeRootNode* Candidate = Cast<USkillTreeRootNode>(Node))
			{
				RootNode = Candidate;
				break;
			}
		}

		UEdGraphPin* RootOutputPin = RootNode ? FindPinByDirection(RootNode, EGPD_Output) : nullptr;
		if (RootOutputPin)
		{
			for (USkill* RootSkill : Tree->RootSkills)
			{
				if (!RootSkill)
				{
					continue;
				}
				if (USkillNode* const* ChildNode = SkillNodes.Find(RootSkill))
				{
					if (UEdGraphPin* ChildInputPin = FindPinByDirection(*ChildNode, EGPD_Input))
					{
						Graph->GetSchema()->TryCreateConnection(RootOutputPin, ChildInputPin);
					}
				}
			}
		}

		for (TPair<USkill*, USkillNode*>& Pair : SkillNodes)
		{
			USkillNode* ChildNode = Pair.Value;
			USkill* ChildSkill = Pair.Key;
			if (!ChildNode || !ChildSkill)
			{
				continue;
			}

			UEdGraphPin* ChildInputPin = FindPinByDirection(ChildNode, EGPD_Input);
			if (!ChildInputPin)
			{
				continue;
			}

			for (USkill* ParentSkill : ChildSkill->Parents)
			{
				if (!ParentSkill)
				{
					continue;
				}
				if (USkillNode* const* ParentNode = SkillNodes.Find(ParentSkill))
				{
					if (UEdGraphPin* ParentOutputPin = FindPinByDirection(*ParentNode, EGPD_Output))
					{
						Graph->GetSchema()->TryCreateConnection(ParentOutputPin, ChildInputPin);
					}
				}
			}
		}
	}

	Tree->MarkPackageDirty();
	return Graph;
}

bool FSkillTreeCompiler::Compile(USkillTree* Tree)
{
	if (!Tree)
	{
		return false;
	}

	USkillTreeGraph* Graph = EnsureGraph(Tree);
	if (!Graph)
	{
		return false;
	}

	for (USkill* Skill : Tree->Skills)
	{
		if (!Skill)
		{
			UE_LOG(LogTemp, Error, TEXT("Cannot compile SkillTree '%s': the skill list contains a null entry."), *Tree->GetName());
			return false;
		}

		for (const FInstancedStruct& Requirement : Skill->Requirements)
		{
			const UScriptStruct* RequirementType = Requirement.GetScriptStruct();
			if (!RequirementType || !RequirementType->IsChildOf(FSkillRequirement::StaticStruct()))
			{
				UE_LOG(LogTemp, Error, TEXT("Cannot compile SkillTree '%s': skill '%s' contains an invalid requirement struct."), *Tree->GetName(), *Skill->GetName());
				return false;
			}
		}
	}

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (!Node)
		{
			continue;
		}

		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (!Pin || Pin->Direction != EGPD_Output)
			{
				continue;
			}

			for (UEdGraphPin* LinkedPin : Pin->LinkedTo)
			{
				FText FailureReason;
				if (!LinkedPin || LinkedPin->Direction != EGPD_Input || !IsConnectionAllowed(Pin, LinkedPin, FailureReason))
				{
					UE_LOG(LogTemp, Error, TEXT("Cannot compile SkillTree '%s': an invalid graph connection was found. %s"), *Tree->GetName(), *FailureReason.ToString());
					return false;
				}
			}
		}
	}

	FScopedTransaction Transaction(LOCTEXT("CompileSkillTree", "Compile Skill Tree"));
	Tree->Modify();
	Graph->Modify();

	// Collect existing skill nodes and remove nodes that no longer correspond to a skill on the tree.
	TMap<USkill*, USkillNode*> SkillNodes;
	TArray<USkillNode*> StaleNodes;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (USkillNode* SkillNode = Cast<USkillNode>(Node))
		{
			if (SkillNode->Skill && Tree->Skills.Contains(SkillNode->Skill))
			{
				SkillNodes.Add(SkillNode->Skill, SkillNode);
			}
			else
			{
				StaleNodes.Add(SkillNode);
			}
		}
	}

	for (USkillNode* StaleNode : StaleNodes)
	{
		if (StaleNode)
		{
			StaleNode->Modify();
			StaleNode->DestroyNode();
		}
	}

	// Ensure every skill has a graph node.
	for (int32 SkillIndex = 0; SkillIndex < Tree->Skills.Num(); ++SkillIndex)
	{
		USkill* Skill = Tree->Skills[SkillIndex];
		if (!Skill || SkillNodes.Contains(Skill))
		{
			continue;
		}

		USkillNode* Node = CreateSkillNode(Graph, Skill, SkillIndex, !Tree->bHasCompiledData);
		SkillNodes.Add(Skill, Node);
	}

	// Ensure stable, unique skill IDs.
	TSet<FName> UsedSkillIds;
	for (USkill* Skill : Tree->Skills)
	{
		if (!Skill)
		{
			continue;
		}

		Skill->Modify();
		if (Skill->MaximumLevel < 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("SkillTree '%s': skill '%s' had an invalid maximum level; clamping to 1."), *Tree->GetName(), *Skill->GetName());
			Skill->MaximumLevel = 1;
		}
		if (Skill->SkillId.IsNone() || UsedSkillIds.Contains(Skill->SkillId))
		{
			const FName PreviousSkillId = Skill->SkillId;
			FName NewSkillId;
			do
			{
				NewSkillId = FName(*FString::Printf(TEXT("Skill_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short)));
			}
			while (UsedSkillIds.Contains(NewSkillId));
			Skill->SkillId = NewSkillId;
			UE_LOG(LogTemp, Warning, TEXT("SkillTree '%s': skill '%s' had an empty or duplicate ID '%s'; assigned '%s'."), *Tree->GetName(), *Skill->GetName(), *PreviousSkillId.ToString(), *NewSkillId.ToString());
		}
		UsedSkillIds.Add(Skill->SkillId);
	}

	// Reset compiled data.
	Tree->RootSkills.Reset();
	Tree->bHasCompiledData = true;
	for (USkill* Skill : Tree->Skills)
	{
		if (Skill)
		{
			Skill->Modify();
			Skill->Parents.Reset();
			Skill->Children.Reset();
		}
	}

	FVector2f RootNodePosition = FVector2f::ZeroVector;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node && Node->IsA<USkillTreeRootNode>())
		{
			RootNodePosition = FVector2f(Node->NodePosX, Node->NodePosY);
			break;
		}
	}

	// Store skill locations relative to the root so runtime and editor previews share one origin.
	for (TPair<USkill*, USkillNode*>& Pair : SkillNodes)
	{
		if (Pair.Key && Pair.Value)
		{
			Pair.Key->NodeLocation = FVector2f(Pair.Value->NodePosX, Pair.Value->NodePosY) - RootNodePosition;
		}
	}

	// Read root connections.
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		USkillTreeRootNode* RootNode = Cast<USkillTreeRootNode>(Node);
		if (!RootNode)
		{
			continue;
		}

		for (UEdGraphPin* Pin : RootNode->Pins)
		{
			if (!Pin || Pin->Direction != EGPD_Output)
			{
				continue;
			}

			for (UEdGraphPin* LinkedPin : Pin->LinkedTo)
			{
				if (!LinkedPin || LinkedPin->Direction != EGPD_Input)
				{
					continue;
				}
				if (USkillNode* ChildNode = Cast<USkillNode>(LinkedPin->GetOwningNode()))
				{
					if (ChildNode->Skill && Tree->Skills.Contains(ChildNode->Skill))
					{
						Tree->RootSkills.AddUnique(ChildNode->Skill);
					}
				}
			}
		}
	}

	TSet<const UEdGraphNode*> ReachableNodes;
	TArray<const UEdGraphNode*> PendingNodes;
	for (const UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node && Node->IsA<USkillTreeRootNode>())
		{
			PendingNodes.Add(Node);
		}
	}
	while (!PendingNodes.IsEmpty())
	{
		const UEdGraphNode* CurrentNode = PendingNodes.Pop(EAllowShrinking::No);
		if (!CurrentNode || ReachableNodes.Contains(CurrentNode))
		{
			continue;
		}
		ReachableNodes.Add(CurrentNode);
		for (const UEdGraphPin* Pin : CurrentNode->Pins)
		{
			if (Pin && Pin->Direction == EGPD_Output)
			{
				for (const UEdGraphPin* LinkedPin : Pin->LinkedTo)
				{
					if (LinkedPin && LinkedPin->GetOwningNode() && LinkedPin->GetOwningNode()->GetGraph() == Graph)
					{
						PendingNodes.Add(LinkedPin->GetOwningNode());
					}
				}
			}
		}
	}
	for (const TPair<USkill*, USkillNode*>& Pair : SkillNodes)
	{
		if (Pair.Value && !ReachableNodes.Contains(Pair.Value))
		{
			UE_LOG(LogTemp, Warning, TEXT("SkillTree '%s': skill '%s' is unreachable from the root."), *Tree->GetName(), *Pair.Key->GetName());
		}
	}

	// Read parent -> child connections and write both sides.
	for (TPair<USkill*, USkillNode*>& Pair : SkillNodes)
	{
		USkill* ParentSkill = Pair.Key;
		USkillNode* ParentNode = Pair.Value;
		if (!ParentSkill || !ParentNode)
		{
			continue;
		}

		for (UEdGraphPin* Pin : ParentNode->Pins)
		{
			if (!Pin || Pin->Direction != EGPD_Output)
			{
				continue;
			}

			for (UEdGraphPin* LinkedPin : Pin->LinkedTo)
			{
				if (!LinkedPin || LinkedPin->Direction != EGPD_Input)
				{
					continue;
				}

				USkillNode* ChildNode = Cast<USkillNode>(LinkedPin->GetOwningNode());
				if (!ChildNode || !ChildNode->Skill || ChildNode->Skill == ParentSkill)
				{
					continue;
				}
				if (!Tree->Skills.Contains(ChildNode->Skill))
				{
					continue;
				}

				ParentSkill->Children.AddUnique(ChildNode->Skill);
				ChildNode->Skill->Parents.AddUnique(ParentSkill);
			}
		}
	}

	Tree->MarkPackageDirty();
	Graph->NotifyGraphChanged();

	UE_LOG(LogTemp, Log, TEXT("Compiled SkillTree '%s': %d skills, %d root skills."), *Tree->GetName(), Tree->Skills.Num(), Tree->RootSkills.Num());
	return true;
}

#undef LOCTEXT_NAMESPACE
