// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "Graphs/SkillTreeConnectionDrawingPolicy.h"
#include "Graphs/SkillTreeGraph.h"
#include "Nodes/SkillTreeNodes.h"
#include "SkillTree.h"
#include "SkillTreeConnectionDrawingExtension.h"
#include "SGraphPin.h"
#include "SGraphNode.h"

FSkillTreeGraphConnectionDrawingPolicy::FSkillTreeGraphConnectionDrawingPolicy(
	int32 InBackLayerID,
	int32 InFrontLayerID,
	float InZoomFactor,
	const FSlateRect& InClippingRect,
	FSlateWindowElementList& InDrawElements,
	USkillTree* InSkillTree,
	TArray<USkillTreeConnectionDrawingExtension*> InExtensions)
	: FConnectionDrawingPolicy(InBackLayerID, InFrontLayerID, InZoomFactor, InClippingRect, InDrawElements)
	, SkillTree(InSkillTree)
	, Extensions(MoveTemp(InExtensions))
{
}

TArray<USkillTreeConnectionDrawingExtension*> FSkillTreeGraphConnectionDrawingPolicy::CollectExtensions(const USkillTree* SkillTree)
{
	TArray<USkillTreeConnectionDrawingExtension*> Result;
	if (!SkillTree)
	{
		return Result;
	}

	for (USkillTreeExtension* Extension : SkillTree->Extensions)
	{
		if (USkillTreeConnectionDrawingExtension* ConnectionExtension = Cast<USkillTreeConnectionDrawingExtension>(Extension))
		{
			if (ConnectionExtension->CanExtend())
			{
				Result.Add(ConnectionExtension);
			}
		}
	}
	return Result;
}

void FSkillTreeGraphConnectionDrawingPolicy::Draw(TMap<TSharedRef<SWidget>, FArrangedWidget>& InPinGeometries, FArrangedChildren& ArrangedNodes)
{
	if (SkillTree && Extensions.Num() > 0)
	{
		TMap<UEdGraphNode*, FSlateRect> NodeBounds;
		for (int32 NodeIndex = 0; NodeIndex < ArrangedNodes.Num(); ++NodeIndex)
		{
			const FArrangedWidget& ArrangedNode = ArrangedNodes[NodeIndex];
			const TSharedRef<SGraphNode> GraphNodeWidget = StaticCastSharedRef<SGraphNode>(ArrangedNode.Widget);
			UEdGraphNode* GraphNode = GraphNodeWidget->GetNodeObj();
			if (!GraphNode)
			{
				continue;
			}

			TArray<FVector2f> NodePoints;
			FGeometryHelper::ConvertToPoints(ArrangedNode.Geometry, NodePoints);
			if (NodePoints.IsEmpty())
			{
				continue;
			}

			FVector2f Minimum = NodePoints[0];
			FVector2f Maximum = NodePoints[0];
			for (const FVector2f& Point : NodePoints)
			{
				Minimum.X = FMath::Min(Minimum.X, Point.X);
				Minimum.Y = FMath::Min(Minimum.Y, Point.Y);
				Maximum.X = FMath::Max(Maximum.X, Point.X);
				Maximum.Y = FMath::Max(Maximum.Y, Point.Y);
			}
			NodeBounds.Add(GraphNode, FSlateRect(Minimum, Maximum));
		}

		TMap<UEdGraphPin*, FVector2f> PinPositions;
		PinPositions.Reserve(InPinGeometries.Num());
		for (const TPair<TSharedRef<SWidget>, FArrangedWidget>& PinGeometry : InPinGeometries)
		{
			const TSharedRef<SGraphPin> PinWidget = StaticCastSharedRef<SGraphPin>(PinGeometry.Key);
			UEdGraphPin* Pin = PinWidget->GetPinObj();
			if (!Pin)
			{
				continue;
			}

			const FVector2f PinPosition = Pin->Direction == EGPD_Output
				? FVector2f(FGeometryHelper::VerticalMiddleRightOf(PinGeometry.Value.Geometry))
				: FVector2f(FGeometryHelper::VerticalMiddleLeftOf(PinGeometry.Value.Geometry));
			PinPositions.Add(Pin, PinPosition);
		}

		TArray<FSkillTreeConnectionData> GraphConnections;
		for (const TPair<UEdGraphPin*, FVector2f>& PinPosition : PinPositions)
		{
			UEdGraphPin* OutputPin = PinPosition.Key;
			if (!OutputPin || OutputPin->Direction != EGPD_Output || !OutputPin->GetOwningNode() || OutputPin->GetOwningNode()->GetGraph() != SkillTree->Graph)
			{
				continue;
			}

			USkillTreeGraphNode_Base* ParentNode = Cast<USkillTreeGraphNode_Base>(OutputPin->GetOwningNode());
			if (!ParentNode)
			{
				continue;
			}

			USkill* ParentSkill = Cast<USkill>(ParentNode->GetWrappedObject());
			if (!ParentSkill && !Cast<USkillTreeRootNode>(ParentNode))
			{
				continue;
			}

			for (UEdGraphPin* InputPin : OutputPin->LinkedTo)
			{
				const FVector2f* EndPosition = PinPositions.Find(InputPin);
				USkillNode* ChildNode = InputPin && InputPin->Direction == EGPD_Input
					? Cast<USkillNode>(InputPin->GetOwningNode())
					: nullptr;
				if (!EndPosition || !ChildNode || !ChildNode->Skill || ChildNode->GetGraph() != SkillTree->Graph)
				{
					continue;
				}

				const FSlateRect* StartBounds = NodeBounds.Find(OutputPin->GetOwningNode());
				const FSlateRect* EndBounds = NodeBounds.Find(InputPin->GetOwningNode());
				GraphConnections.Emplace(
					ParentSkill,
					ChildNode->Skill,
					PinPosition.Value,
					*EndPosition,
					StartBounds ? TOptional<FSlateRect>(*StartBounds) : TOptional<FSlateRect>(),
					EndBounds ? TOptional<FSlateRect>(*EndBounds) : TOptional<FSlateRect>());
			}
		}

		const FSkillTreePaintContext Context(DrawElementsList, FPaintGeometry(), WireLayerID, FVector2f::ZeroVector, ZoomFactor, true, SkillTree, &GraphConnections);
		for (USkillTreeConnectionDrawingExtension* Extension : Extensions)
		{
			if (Extension && Extension->CanExtend())
			{
				Extension->Extend(Context);
			}
		}

		if (!PendingPreviewConnectors.IsEmpty())
		{
			TArray<FSkillTreeConnectionData> PreviewConnections;
			PreviewConnections.Reserve(PendingPreviewConnectors.Num());
			for (const FPendingPreviewConnector& PendingPreview : PendingPreviewConnectors)
			{
				UEdGraphPin* Pin = PendingPreview.Pin;
				UEdGraphNode* GraphNode = Pin ? Pin->GetOwningNode() : nullptr;
				if (!GraphNode || GraphNode->GetGraph() != SkillTree->Graph)
				{
					continue;
				}

				const bool bFromOutput = Pin->Direction == EGPD_Output;
				USkillTreeGraphNode_Base* SkillGraphNode = Cast<USkillTreeGraphNode_Base>(GraphNode);
				USkill* PinSkill = SkillGraphNode ? Cast<USkill>(SkillGraphNode->GetWrappedObject()) : nullptr;
				const bool bIsRootNode = SkillGraphNode && Cast<USkillTreeRootNode>(SkillGraphNode);
				if (!SkillGraphNode || (bFromOutput ? (!PinSkill && !bIsRootNode) : !PinSkill))
				{
					continue;
				}

				const FSlateRect* PreviewNodeBounds = NodeBounds.Find(GraphNode);
				PreviewConnections.Emplace(bFromOutput ? PinSkill : nullptr, bFromOutput ? nullptr : PinSkill, PendingPreview.StartPoint, PendingPreview.EndPoint);
				FSkillTreeConnectionData& PreviewConnection = PreviewConnections.Last();
				PreviewConnection.bPreview = true;
				PreviewConnection.bPreviewFromOutput = bFromOutput;
				PreviewConnection.bFromRoot = bFromOutput && bIsRootNode;
				if (PreviewNodeBounds)
				{
					if (bFromOutput)
					{
						PreviewConnection.StartBounds = *PreviewNodeBounds;
					}
					else
					{
						PreviewConnection.EndBounds = *PreviewNodeBounds;
					}
				}
			}

			if (!PreviewConnections.IsEmpty())
			{
				const FSkillTreePaintContext PreviewContext(DrawElementsList, FPaintGeometry(), WireLayerID, FVector2f::ZeroVector, ZoomFactor, true, SkillTree, &PreviewConnections);
				bool bDrewPreview = false;
				for (USkillTreeConnectionDrawingExtension* Extension : Extensions)
				{
					if (Extension && Extension->CanExtend())
					{
						Extension->Extend(PreviewContext);
						bDrewPreview = true;
					}
				}
				if (!bDrewPreview)
				{
					for (const FPendingPreviewConnector& PendingPreview : PendingPreviewConnectors)
					{
						FConnectionDrawingPolicy::DrawPreviewConnector(PendingPreview.PinGeometry, PendingPreview.StartPoint, PendingPreview.EndPoint, PendingPreview.Pin);
					}
				}
			}
		}
	}
	PendingPreviewConnectors.Reset();

	FConnectionDrawingPolicy::Draw(InPinGeometries, ArrangedNodes);
}

void FSkillTreeGraphConnectionDrawingPolicy::DrawPreviewConnector(const FGeometry& PinGeometry, const FVector2f& StartPoint, const FVector2f& EndPoint, UEdGraphPin* Pin)
{
	if (!SkillTree || !SkillTree->Graph || !Pin || !Pin->GetOwningNode() || Pin->GetOwningNode()->GetGraph() != SkillTree->Graph)
	{
		FConnectionDrawingPolicy::DrawPreviewConnector(PinGeometry, StartPoint, EndPoint, Pin);
		return;
	}

	const bool bFromOutput = Pin->Direction == EGPD_Output;
	USkillTreeGraphNode_Base* GraphNode = Cast<USkillTreeGraphNode_Base>(Pin->GetOwningNode());
	USkill* PinSkill = GraphNode ? Cast<USkill>(GraphNode->GetWrappedObject()) : nullptr;
	const bool bIsRootNode = GraphNode && Cast<USkillTreeRootNode>(GraphNode);
	if (!GraphNode || (bFromOutput ? (!PinSkill && !bIsRootNode) : !PinSkill))
	{
		FConnectionDrawingPolicy::DrawPreviewConnector(PinGeometry, StartPoint, EndPoint, Pin);
		return;
	}

	for (USkillTreeConnectionDrawingExtension* Extension : Extensions)
	{
		if (Extension && Extension->CanExtend())
		{
			PendingPreviewConnectors.Reset();
			PendingPreviewConnectors.Add({Pin, PinGeometry, StartPoint, EndPoint});
			return;
		}
	}

	FConnectionDrawingPolicy::DrawPreviewConnector(PinGeometry, StartPoint, EndPoint, Pin);
}

void FSkillTreeGraphConnectionDrawingPolicy::DetermineWiringStyle(UEdGraphPin* OutputPin, UEdGraphPin* InputPin, FConnectionParams& Params)
{
	FConnectionDrawingPolicy::DetermineWiringStyle(OutputPin, InputPin, Params);
	Params.WireColor.A = 0.f;
	Params.bDrawBubbles = false;
}