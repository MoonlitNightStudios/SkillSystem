// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "Graphs/SkillTreeCompiler.h"
#include "Graphs/SkillTreeGraph.h"
#include "Graphs/SkillTreeConnectionDrawingPolicy.h"
#include "Nodes/SkillTreeNodes.h"
#include "Skill.h"
#include "SkillTree.h"
#include "SkillTreeConnectionDrawingExtension.h"
#include "SkillTreeExtensionTestTypes.h"
#include "SkillTreeWidget.h"
#include "SkillsComponent.h"
#include "SkillRequirement.h"
#include "Abilities/GameplayAbility.h"
#include "Blueprint/UserWidget.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillTreeRootRelativeLayoutTest, "SkillSystem.Editor.Compiler.RootRelativeLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillTreeRootRelativeLayoutTest::RunTest(const FString& Parameters)
{
	USkillTree* Tree = NewObject<USkillTree>();
	USkill* Skill = Tree->AddSkill();
	TestFalse(TEXT("New skills have a default root-relative location"), Skill->NodeLocation.IsNearlyZero());
	USkillTreeGraph* Graph = FSkillTreeCompiler::EnsureGraph(Tree);
	TestNotNull(TEXT("Graph is initialized"), Graph);
	if (!Graph)
	{
		return false;
	}

	USkillTreeRootNode* RootNode = nullptr;
	USkillNode* SkillNode = nullptr;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (USkillTreeRootNode* RootCandidate = Cast<USkillTreeRootNode>(Node))
		{
			RootNode = RootCandidate;
		}
		else if (USkillNode* SkillCandidate = Cast<USkillNode>(Node))
		{
			SkillNode = SkillCandidate;
		}
	}

	TestNotNull(TEXT("Root node exists"), RootNode);
	TestNotNull(TEXT("Skill node exists"), SkillNode);
	if (!RootNode || !SkillNode)
	{
		return false;
	}

	RootNode->NodePosX = 100;
	RootNode->NodePosY = 50;
	SkillNode->NodePosX = 450;
	SkillNode->NodePosY = 250;

	UEdGraphPin* RootOutput = nullptr;
	UEdGraphPin* SkillInput = nullptr;
	for (UEdGraphPin* Pin : RootNode->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Output)
		{
			RootOutput = Pin;
			break;
		}
	}
	for (UEdGraphPin* Pin : SkillNode->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Input)
		{
			SkillInput = Pin;
			break;
		}
	}

	TestNotNull(TEXT("Root output pin exists"), RootOutput);
	TestNotNull(TEXT("Skill input pin exists"), SkillInput);
	if (!RootOutput || !SkillInput)
	{
		return false;
	}

	TestTrue(TEXT("Root connection is accepted"), Graph->GetSchema()->TryCreateConnection(RootOutput, SkillInput));
	TestTrue(TEXT("Graph compiles"), FSkillTreeCompiler::Compile(Tree));
	TestTrue(TEXT("Compiled tree has root skill"), Tree->RootSkills.Contains(Skill));
	TestTrue(TEXT("Skill position is relative to the root"), Skill->NodeLocation.Equals(FVector2f(350.f, 200.f)));

	USkillTreeConnectionDrawingExtension* Extension = NewObject<USkillTreeConnectionDrawingExtension>();
	TestNotNull(TEXT("Connection extension can be instantiated"), Extension);
	if (Extension)
	{
		const FSkillTreeConnectionData Connection(nullptr, Skill, FVector2f(640.f, 720.f), FVector2f(990.f, 920.f));
		TestTrue(TEXT("Root connections are identified"), Connection.bFromRoot);
		TestTrue(TEXT("Connection child is preserved"), Connection.Child == Skill);
		TestTrue(TEXT("Connection extension participates"), Extension->CanExtend());
	}

	USkill* ChildSkill = Tree->AddSkill();
	ChildSkill->NodeLocation = FVector2f(200.f, -100.f);
	Skill->NodeLocation = FVector2f(-150.f, -250.f);
	ChildSkill->Parents.Add(Skill);
	Tree->bHasCompiledData = true;
	Tree->RootSkills.Empty();
	Tree->RootSkills.Add(Skill);

	USkill* InvalidParent = NewObject<USkill>(Tree);
	ChildSkill->Parents.Add(ChildSkill);
	ChildSkill->Parents.Add(InvalidParent);
	Tree->RootSkills.Add(InvalidParent);

	USkillTreeConnectionDrawingTestExtension* DrawingTestExtension = NewObject<USkillTreeConnectionDrawingTestExtension>();
	TSharedPtr<SWindow> PaintWindow;
	FSlateWindowElementList DrawElements(PaintWindow);
	const FVector2f WidgetSize(1000.f, 800.f);
	const FSkillTreePaintContext PaintContext(DrawElements, FPaintGeometry(), 0, WidgetSize, 1.f, false, Tree);
	DrawingTestExtension->Extend(PaintContext);
	TestEqual(TEXT("Connection extension dispatches root and parent links to DrawConnection"), DrawingTestExtension->DrawnConnections.Num(), 2);
	if (DrawingTestExtension->DrawnConnections.Num() == 2)
	{
		TestTrue(TEXT("First dispatched link starts at the root"), DrawingTestExtension->DrawnConnections[0].bFromRoot);
		TestTrue(TEXT("Second dispatched link preserves its parent"), DrawingTestExtension->DrawnConnections[1].Parent == Skill);
		TestTrue(TEXT("Root-relative start position uses the widget center and bottom"), DrawingTestExtension->DrawnConnections[0].Start.Equals(FVector2f(500.f, 800.f)));
	}

	USkillTreeConnectionDrawingExtension* ProductionDrawingExtension = NewObject<USkillTreeConnectionDrawingExtension>();
	TMap<const USkill*, FSlateRect> RuntimeNodeBounds;
	RuntimeNodeBounds.Add(Skill, FSlateRect(330.f, 530.f, 370.f, 570.f));
	RuntimeNodeBounds.Add(ChildSkill, FSlateRect(680.f, 680.f, 720.f, 720.f));
	TSharedPtr<SWindow> RuntimePaintWindow;
	FSlateWindowElementList RuntimeDrawElements(RuntimePaintWindow);
	const FSlateRect RuntimeRootBounds(480.f, 780.f, 520.f, 820.f);
	const FSkillTreePaintContext RuntimePaintContext(RuntimeDrawElements, FPaintGeometry(), 0, WidgetSize, 1.f, false, Tree, nullptr, &RuntimeNodeBounds, RuntimeRootBounds);
	ProductionDrawingExtension->Extend(RuntimePaintContext);
	const auto& RuntimeLines = RuntimeDrawElements.GetUncachedDrawElements().Get<(uint8)EElementType::ET_Line>();
	TestEqual(TEXT("Runtime drawing emits the compiled connections as lines"), RuntimeLines.Num(), 2);
	if (RuntimeLines.Num() == 2 && RuntimeLines[0].Points.Num() == 2 && RuntimeLines[1].Points.Num() == 2)
	{
		TestTrue(TEXT("Runtime root line starts at the outside of the root widget"), RuntimeLines[0].Points[0].Equals(FVector2f(488.f, 780.f)));
		TestTrue(TEXT("Runtime root line ends at the outside of its skill widget"), RuntimeLines[0].Points[1].Equals(FVector2f(362.f, 570.f)));
		TestTrue(TEXT("Runtime parent line starts at the outside of its parent skill"), RuntimeLines[1].Points[0].Equals(FVector2f(370.f, 558.5714f), 0.01f));
		TestTrue(TEXT("Runtime parent line ends at the outside of its child skill"), RuntimeLines[1].Points[1].Equals(FVector2f(680.f, 691.4286f), 0.01f));
	}
	TestEqual(TEXT("The default runtime extension does not emit spline elements"), RuntimeDrawElements.GetUncachedDrawElements().Get<(uint8)EElementType::ET_Spline>().Num(), 0);

	Tree->bHasCompiledData = false;
	DrawingTestExtension->Extend(PaintContext);
	TestEqual(TEXT("Uncompiled trees do not dispatch connections"), DrawingTestExtension->DrawnConnections.Num(), 2);

	TArray<FSkillTreeConnectionData> LiveConnections;
	LiveConnections.Emplace(
		Skill,
		ChildSkill,
		FVector2f(120.f, 240.f),
		FVector2f(420.f, 520.f),
		FSlateRect(100.f, 200.f, 140.f, 280.f),
		FSlateRect(400.f, 500.f, 440.f, 540.f));
	TSharedPtr<SWindow> GraphPaintWindow;
	FSlateWindowElementList GraphDrawElements(GraphPaintWindow);
	const FSkillTreePaintContext GraphPaintContext(GraphDrawElements, FPaintGeometry(), 0, WidgetSize, 0.5f, true, Tree, &LiveConnections);
	DrawingTestExtension->Extend(GraphPaintContext);
	TestEqual(TEXT("Graph paint dispatches current graph connections without compiled data"), DrawingTestExtension->DrawnConnections.Num(), 3);
	TestTrue(TEXT("Graph paint preserves the live parent link"), DrawingTestExtension->DrawnConnections.Last().Parent == Skill);
	TestTrue(TEXT("Graph paint preserves live pin endpoints"), DrawingTestExtension->DrawnConnections.Last().Start.Equals(FVector2f(120.f, 240.f)) && DrawingTestExtension->DrawnConnections.Last().End.Equals(FVector2f(420.f, 520.f)));
	TestEqual(TEXT("Graph paint passes its zoom factor to the extension"), DrawingTestExtension->LastDrawZoomFactor, 0.5f);
	ProductionDrawingExtension->StartOffset = FVector2f(3.f, 6.f);
	ProductionDrawingExtension->EndOffset = FVector2f(-9.f, 12.f);
	ProductionDrawingExtension->Extend(GraphPaintContext);
	const auto& GraphLines = GraphDrawElements.GetUncachedDrawElements().Get<(uint8)EElementType::ET_Line>();
	TestEqual(TEXT("Graph drawing emits each live graph connection as a line"), GraphLines.Num(), 1);
	if (GraphLines.Num() == 1 && GraphLines[0].Points.Num() == 2)
	{
		TestTrue(TEXT("Graph line starts at the clipped node boundary plus zoomed offset"), GraphLines[0].Points[0].Equals(FVector2f(141.5f, 261.6667f), 0.01f));
		TestTrue(TEXT("Graph line ends at the clipped node boundary plus zoomed offset"), GraphLines[0].Points[1].Equals(FVector2f(395.5f, 507.3333f), 0.01f));
		TestEqual(TEXT("Graph line thickness scales with zoom"), GraphLines[0].Thickness, ProductionDrawingExtension->ConnectionThickness * 0.5f);
	}

	ProductionDrawingExtension->StartOffset = FVector2f::ZeroVector;
	ProductionDrawingExtension->EndOffset = FVector2f::ZeroVector;
	ProductionDrawingExtension->DrawConnection(GraphPaintContext, FSkillTreeConnectionData(Skill, ChildSkill, FVector2f(10.f, 20.f), FVector2f(90.f, 100.f)));
	TestTrue(TEXT("Missing node bounds preserve the existing connection endpoints"), GraphLines.Last().Points[0].Equals(FVector2f(10.f, 20.f)) && GraphLines.Last().Points[1].Equals(FVector2f(90.f, 100.f)));
	const int32 LineCountBeforeOverlap = GraphLines.Num();
	ProductionDrawingExtension->DrawConnection(
		GraphPaintContext,
		FSkillTreeConnectionData(
			Skill,
			ChildSkill,
			FVector2f(50.f, 50.f),
			FVector2f(100.f, 50.f),
			FSlateRect(0.f, 0.f, 100.f, 100.f),
			FSlateRect(50.f, 0.f, 150.f, 100.f)));
	TestEqual(TEXT("Overlapping nodes do not emit a reversed line"), GraphLines.Num(), LineCountBeforeOverlap);

	Tree->Extensions.Empty();
	TestEqual(TEXT("No connection extension is selected when the tree has none"), FSkillTreeGraphConnectionDrawingPolicy::CollectExtensions(Tree).Num(), 0);
	FConnectionDrawingPolicy* DefaultGraphPolicy = Graph->GetSchema()->CreateConnectionDrawingPolicy(0, 1, 0.5f, FSlateRect(0.f, 0.f, 1000.f, 800.f), DrawElements, Graph);
	TestNotNull(TEXT("The graph schema provides a default policy when no extension is present"), DefaultGraphPolicy);
	if (DefaultGraphPolicy)
	{
		TMap<TSharedRef<SWidget>, FArrangedWidget> PinGeometries;
		FArrangedChildren ArrangedNodes(EVisibility::Visible);
		DefaultGraphPolicy->Draw(PinGeometries, ArrangedNodes);
		delete DefaultGraphPolicy;
	}
	TestEqual(TEXT("The default policy does not dispatch connection extensions"), DrawingTestExtension->ExtendCalls, 3);

	Tree->Extensions.Add(DrawingTestExtension);
	USkillTreeConnectionDrawingTestExtension* SecondDrawingTestExtension = NewObject<USkillTreeConnectionDrawingTestExtension>();
	Tree->Extensions.Add(SecondDrawingTestExtension);
	TestEqual(TEXT("All active connection extensions are selected"), FSkillTreeGraphConnectionDrawingPolicy::CollectExtensions(Tree).Num(), 2);

	FConnectionDrawingPolicy* GraphPolicy = Graph->GetSchema()->CreateConnectionDrawingPolicy(0, 1, 0.5f, FSlateRect(0.f, 0.f, 1000.f, 800.f), DrawElements, Graph);
	TestNotNull(TEXT("A connection drawing policy is created for the graph"), GraphPolicy);
	if (GraphPolicy)
	{
		TMap<TSharedRef<SWidget>, FArrangedWidget> PinGeometries;
		FArrangedChildren ArrangedNodes(EVisibility::Visible);
		GraphPolicy->Draw(PinGeometries, ArrangedNodes);
		delete GraphPolicy;
	}
	TestEqual(TEXT("The graph policy dispatches each active connection extension"), DrawingTestExtension->ExtendCalls, 4);
	TestEqual(TEXT("The graph policy dispatches multiple connection extensions"), SecondDrawingTestExtension->ExtendCalls, 1);

	TArray<USkillTreeConnectionDrawingExtension*> PreviewExtensions;
	PreviewExtensions.Add(DrawingTestExtension);
	FSkillTreeGraphConnectionDrawingPolicy PreviewPolicy(0, 1, 0.5f, FSlateRect(0.f, 0.f, 1000.f, 800.f), DrawElements, Tree, MoveTemp(PreviewExtensions));
	TMap<TSharedRef<SWidget>, FArrangedWidget> PreviewPinGeometries;
	FArrangedChildren PreviewArrangedNodes(EVisibility::Visible);
	const int32 ConnectionsBeforeOutputPreview = DrawingTestExtension->DrawnConnections.Num();
	PreviewPolicy.DrawPreviewConnector(FGeometry(), FVector2f(150.f, 260.f), FVector2f(320.f, 410.f), RootOutput);
	TestEqual(TEXT("A drag preview waits for node geometry from the graph draw pass"), DrawingTestExtension->DrawnConnections.Num(), ConnectionsBeforeOutputPreview);
	PreviewPolicy.Draw(PreviewPinGeometries, PreviewArrangedNodes);
	TestEqual(TEXT("Dragging from an output pin dispatches a preview link"), DrawingTestExtension->DrawnConnections.Num(), ConnectionsBeforeOutputPreview + 1);
	if (DrawingTestExtension->DrawnConnections.Num() == ConnectionsBeforeOutputPreview + 1)
	{
		const FSkillTreeConnectionData& PreviewConnection = DrawingTestExtension->DrawnConnections.Last();
		TestTrue(TEXT("Output preview links are marked as temporary and output-directed"), PreviewConnection.bPreview && PreviewConnection.bPreviewFromOutput);
		TestTrue(TEXT("Root output previews retain root-link identity"), PreviewConnection.bFromRoot && PreviewConnection.Parent == nullptr);
		TestTrue(TEXT("Output preview preserves the live cursor endpoints"), PreviewConnection.Start.Equals(FVector2f(150.f, 260.f)) && PreviewConnection.End.Equals(FVector2f(320.f, 410.f)));
	}

	const int32 ConnectionsBeforeInputPreview = DrawingTestExtension->DrawnConnections.Num();
	PreviewPolicy.DrawPreviewConnector(FGeometry(), FVector2f(320.f, 410.f), FVector2f(480.f, 520.f), SkillInput);
	PreviewPolicy.Draw(PreviewPinGeometries, PreviewArrangedNodes);
	TestEqual(TEXT("Dragging from an input pin dispatches a preview link"), DrawingTestExtension->DrawnConnections.Num(), ConnectionsBeforeInputPreview + 1);
	if (DrawingTestExtension->DrawnConnections.Num() == ConnectionsBeforeInputPreview + 1)
	{
		const FSkillTreeConnectionData& PreviewConnection = DrawingTestExtension->DrawnConnections.Last();
		TestTrue(TEXT("Input preview links retain input direction and destination skill"), PreviewConnection.bPreview && !PreviewConnection.bPreviewFromOutput && PreviewConnection.Child == Skill);
		TestFalse(TEXT("An input preview with an unknown source is not mislabeled as a root link"), PreviewConnection.bFromRoot);
	}

	TSharedPtr<SWindow> PreviewPaintWindow;
	FSlateWindowElementList PreviewDrawElements(PreviewPaintWindow);
	TArray<USkillTreeConnectionDrawingExtension*> ProductionPreviewExtensions;
	ProductionPreviewExtensions.Add(ProductionDrawingExtension);
	FSkillTreeGraphConnectionDrawingPolicy ProductionPreviewPolicy(0, 1, 0.5f, FSlateRect(0.f, 0.f, 1000.f, 800.f), PreviewDrawElements, Tree, MoveTemp(ProductionPreviewExtensions));
	const FSkillTreePaintContext ProductionPreviewContext(PreviewDrawElements, FPaintGeometry(), 0, FVector2f::ZeroVector, 0.5f, true, Tree);
	ProductionPreviewPolicy.DrawPreviewConnector(FGeometry(), FVector2f(25.f, 35.f), FVector2f(125.f, 135.f), RootOutput);
	ProductionPreviewPolicy.Draw(PreviewPinGeometries, PreviewArrangedNodes);
	const auto& PreviewLines = PreviewDrawElements.GetUncachedDrawElements().Get<(uint8)EElementType::ET_Line>();
	TestEqual(TEXT("The production connection extension visibly draws a drag-preview line"), PreviewLines.Num(), 1);
	if (PreviewLines.Num() == 1 && PreviewLines[0].Points.Num() == 2)
	{
		TestTrue(TEXT("The drag-preview line uses the live graph endpoints"), PreviewLines[0].Points[0].Equals(FVector2f(25.f, 35.f)) && PreviewLines[0].Points[1].Equals(FVector2f(125.f, 135.f)));
	}

	FSkillTreeConnectionData OutputPreview(nullptr, Skill, FVector2f(300.f, 150.f), FVector2f(400.f, 150.f), FSlateRect(100.f, 100.f, 300.f, 200.f));
	OutputPreview.bPreview = true;
	OutputPreview.bPreviewFromOutput = true;
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, OutputPreview);
	TestTrue(TEXT("An output preview starts at the right boundary of translated, scaled node bounds"), PreviewLines.Last().Points[0].Equals(FVector2f(300.f, 150.f)));
	OutputPreview.End = FVector2f(0.f, 150.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, OutputPreview);
	TestTrue(TEXT("Moving the output cursor across the node moves the preview start to the opposite boundary"), PreviewLines.Last().Points[0].Equals(FVector2f(100.f, 150.f)));
	OutputPreview.End = FVector2f(200.f, 300.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, OutputPreview);
	TestTrue(TEXT("Moving the output cursor vertically recalculates the preview start"), PreviewLines.Last().Points[0].Equals(FVector2f(200.f, 200.f)));
	OutputPreview.End = FVector2f(200.f, 150.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, OutputPreview);
	TestTrue(TEXT("A cursor inside the output node keeps its pin endpoint instead of reversing to the boundary"), PreviewLines.Last().Points[0].Equals(OutputPreview.Start));

	FSkillTreeConnectionData InputPreview(nullptr, Skill, FVector2f(0.f, 150.f), FVector2f(100.f, 150.f), TOptional<FSlateRect>(), FSlateRect(100.f, 100.f, 300.f, 200.f));
	InputPreview.bPreview = true;
	InputPreview.bPreviewFromOutput = false;
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, InputPreview);
	TestTrue(TEXT("An input preview ends at the left boundary of its translated, scaled node bounds"), PreviewLines.Last().Points[1].Equals(FVector2f(100.f, 150.f)));
	InputPreview.Start = FVector2f(400.f, 150.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, InputPreview);
	TestTrue(TEXT("Moving the input cursor across the node moves the preview end to the opposite boundary"), PreviewLines.Last().Points[1].Equals(FVector2f(300.f, 150.f)));
	InputPreview.Start = FVector2f(200.f, 150.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, InputPreview);
	TestTrue(TEXT("A cursor inside the input node keeps its pin endpoint rather than reversing to the boundary"), PreviewLines.Last().Points[1].Equals(InputPreview.End));
	InputPreview.EndBounds.Reset();
	InputPreview.Start = FVector2f(400.f, 150.f);
	ProductionDrawingExtension->DrawConnection(ProductionPreviewContext, InputPreview);
	TestTrue(TEXT("Missing preview node geometry preserves the pin and cursor endpoints"), PreviewLines.Last().Points[0].Equals(InputPreview.Start) && PreviewLines.Last().Points[1].Equals(InputPreview.End));

	USkillTreeWidgetTestHarness* ViewWidget = NewObject<USkillTreeWidgetTestHarness>();
	TestNotNull(TEXT("Skill tree view controls are available without constructing a player widget"), ViewWidget);
	if (ViewWidget)
	{
		ViewWidget->PanSkillTree(FVector2D(10.f, -5.f));
		TestTrue(TEXT("Panning updates the view offset"), ViewWidget->GetSkillTreeViewOffset().Equals(FVector2D(10.f, -5.f)));
		ViewWidget->SetSkillTreeZoomAtPosition(2.f, FVector2D(100.f, 50.f));
		TestTrue(TEXT("Zooming around a point keeps the content under the anchor fixed"), ViewWidget->GetSkillTreeViewOffset().Equals(FVector2D(-80.f, -60.f)));
		ViewWidget->SetSkillTreeZoomAtPosition(0.1f, FVector2D(100.f, 50.f));
		TestEqual(TEXT("Zoom is clamped to the configured minimum"), ViewWidget->GetSkillTreeZoom(), 0.25f);
		TestTrue(TEXT("Clamped zoom preserves the anchor position"), (ViewWidget->GetSkillTreeViewOffset() + FVector2D(90.f, 55.f) * ViewWidget->GetSkillTreeZoom()).Equals(FVector2D(100.f, 50.f)));
		ViewWidget->SetSkillTreeZoom(10.f);
		TestEqual(TEXT("Zoom is clamped to the configured maximum"), ViewWidget->GetSkillTreeZoom(), 2.5f);
		ViewWidget->ResetSkillTreeView();
		TestEqual(TEXT("Reset restores the default zoom"), ViewWidget->GetSkillTreeZoom(), 1.f);
		TestTrue(TEXT("Reset clears the view pan"), ViewWidget->GetSkillTreeViewOffset().IsNearlyZero());
	}

	FSkillTreePresentationEntry BehindConnections;
	BehindConnections.WidgetClass = UUserWidget::StaticClass();
	BehindConnections.Layer = ESkillTreePresentationLayer::BehindConnections;
	FSkillTreePresentationEntry FrontOfNodes;
	FrontOfNodes.WidgetClass = UUserWidget::StaticClass();
	FrontOfNodes.Layer = ESkillTreePresentationLayer::InFrontOfNodes;
	Tree->PresentationWidgets = {BehindConnections, FrontOfNodes};
	TestEqual(TEXT("Presentation entries retain their authored order"), Tree->PresentationWidgets.Num(), 2);
	TestTrue(TEXT("Presentation entry keeps its configured layer"), Tree->PresentationWidgets[0].Layer == ESkillTreePresentationLayer::BehindConnections);
	TestTrue(TEXT("Later presentation entry keeps its configured layer"), Tree->PresentationWidgets[1].Layer == ESkillTreePresentationLayer::InFrontOfNodes);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillTreeExistingSkillConnectionTest, "SkillSystem.Editor.Graph.ExistingSkillConnections", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillTreeExistingSkillConnectionTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("The built-in skill tree widget can be instantiated without a Blueprint subclass"), USkillTreeWidget::StaticClass()->HasAnyClassFlags(CLASS_Abstract));
	TestTrue(TEXT("The default root graph title is Root"), USkillTreeRootNode::StaticClass()->GetDefaultObject<USkillTreeRootNode>()->GetNodeTitle(ENodeTitleType::ListView).EqualTo(FText::FromString(TEXT("Root"))));

	USkillTree* Tree = NewObject<USkillTree>();
	USkill* ParentSkill = Tree->AddSkill();
	USkill* ChildSkill = Tree->AddSkill();
	USkillTreeGraph* Graph = FSkillTreeCompiler::EnsureGraph(Tree);
	TestNotNull(TEXT("Graph is initialized for existing skills"), Graph);
	if (!Graph)
	{
		return false;
	}

	USkillNode* ParentNode = nullptr;
	USkillNode* ChildNode = nullptr;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (USkillNode* SkillNode = Cast<USkillNode>(Node))
		{
			if (SkillNode->Skill == ParentSkill)
			{
				ParentNode = SkillNode;
			}
			else if (SkillNode->Skill == ChildSkill)
			{
				ChildNode = SkillNode;
			}
		}
	}
	TestNotNull(TEXT("Parent skill node exists"), ParentNode);
	TestNotNull(TEXT("Child skill node exists"), ChildNode);
	if (!ParentNode || !ChildNode)
	{
		return false;
	}

	UEdGraphPin* ParentOutput = nullptr;
	UEdGraphPin* ChildInput = nullptr;
	for (UEdGraphPin* Pin : ParentNode->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Output)
		{
			ParentOutput = Pin;
			break;
		}
	}
	for (UEdGraphPin* Pin : ChildNode->Pins)
	{
		if (Pin && Pin->Direction == EGPD_Input)
		{
			ChildInput = Pin;
			break;
		}
	}
	TestNotNull(TEXT("Existing parent node exposes an output"), ParentOutput);
	TestNotNull(TEXT("Receiving child node exposes an input"), ChildInput);
	if (ParentOutput && ChildInput)
	{
		TestTrue(TEXT("Dragging from the receiving input connects the existing skills"), Graph->GetSchema()->TryCreateConnection(ChildInput, ParentOutput));
		TestTrue(TEXT("The receiving skill input stores the parent output link"), ChildInput->LinkedTo.Contains(ParentOutput));
	}

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillTreeCompileValidationTest, "SkillSystem.Editor.Compiler.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillTreeCompileValidationTest::RunTest(const FString& Parameters)
{
	USkillTree* InvalidTree = NewObject<USkillTree>();
	USkill* InvalidSkill = InvalidTree->AddSkill();
	InvalidSkill->Requirements.Add(FInstancedStruct::Make<FVector>());
	TestFalse(TEXT("Compilation rejects a requirement struct that is not derived from FSkillRequirement"), FSkillTreeCompiler::Compile(InvalidTree));
	TestFalse(TEXT("Invalid requirement data does not mark the tree compiled"), InvalidTree->bHasCompiledData);

	USkillTree* RepairableTree = NewObject<USkillTree>();
	USkill* FirstSkill = RepairableTree->AddSkill();
	USkill* DuplicateIdSkill = RepairableTree->AddSkill();
	DuplicateIdSkill->SkillId = FirstSkill->SkillId;
	FirstSkill->MaximumLevel = 0;
	TestTrue(TEXT("Compilation repairs recoverable skill metadata"), FSkillTreeCompiler::Compile(RepairableTree));
	TestTrue(TEXT("Compilation restores unique skill identifiers"), FirstSkill->SkillId != DuplicateIdSkill->SkillId);
	TestEqual(TEXT("Compilation clamps an invalid maximum level"), FirstSkill->MaximumLevel, 1);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkillProgressionRequirementsTest, "SkillSystem.Runtime.ProgressionAndRequirements", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillProgressionRequirementsTest::RunTest(const FString& Parameters)
{
	FSkillRequirementContext EmptyContext;
	FText RequirementFailure;
	FSkillRequirementGroup AllRequirements;
	TestTrue(TEXT("An empty AND requirement group is satisfied"), AllRequirements.Evaluate(EmptyContext, RequirementFailure));

	FSkillRequirementGroup AnyRequirements;
	AnyRequirements.Match = ESkillRequirementMatch::Any;
	TestFalse(TEXT("An empty OR requirement group is not satisfied"), AnyRequirements.Evaluate(EmptyContext, RequirementFailure));

	AActor* Owner = NewObject<AActor>();
	USkillsComponent* SkillsComponent = Owner ? NewObject<USkillsComponent>(Owner) : nullptr;
	TestNotNull(TEXT("A progression component can be created for an actor"), SkillsComponent);
	if (!Owner || !SkillsComponent)
	{
		return false;
	}
	TestTrue(TEXT("Progression state is configured for replication"), SkillsComponent->GetIsReplicated());

	USkillTree* Tree = NewObject<USkillTree>();
	USkill* Skill = NewObject<USkill>(Tree);
	Skill->SkillId = TEXT("RankedSkill");
	Skill->MaximumLevel = 2;
	Skill->Ability = UGameplayAbility::StaticClass();
	Tree->Skills.Add(Skill);
	SkillsComponent->AddSkillTree(Tree);
	SkillsComponent->AddSkillTree(Tree);
	SkillsComponent->AddSkillTree(nullptr);
	TestEqual(TEXT("Hard-reference registration ignores duplicates and null trees"), SkillsComponent->GetSkillTrees().Num(), 1);

	USkillTree* SoftTree = NewObject<USkillTree>();
	const TSoftObjectPtr<USkillTree> SoftTreeReference(SoftTree);
	SkillsComponent->AddSkillTreeBySoftReference(SoftTreeReference);
	TArray<TSoftObjectPtr<USkillTree>> SoftTreeReferences = {SoftTreeReference, TSoftObjectPtr<USkillTree>()};
	SkillsComponent->AddSkillTreesBySoftReference(SoftTreeReferences);
	TestTrue(TEXT("Soft-reference registration loads and registers trees"), SkillsComponent->GetSkillTrees().Contains(SoftTree));
	TestEqual(TEXT("Soft-reference registration ignores duplicates and null references"), SkillsComponent->GetSkillTrees().Num(), 2);
	TestTrue(TEXT("Ability classes resolve to their registered skill"), SkillsComponent->FindSkillByAbilityClass(UGameplayAbility::StaticClass()) == Skill);
	TestNull(TEXT("Unknown ability classes do not resolve to a skill"), SkillsComponent->FindSkillByAbilityClass(nullptr));

	FText FailureReason;
	TestTrue(TEXT("The first rank is available"), SkillsComponent->CanUnlockSkill(Tree, Skill->SkillId, FailureReason));
	TestTrue(TEXT("The server accepts the first rank"), SkillsComponent->RequestUnlockSkill(Tree, Skill->SkillId));
	TestEqual(TEXT("The learned rank is tracked per character"), SkillsComponent->GetSkillLevel(Tree, Skill->SkillId), 1);
	TestTrue(TEXT("The second rank is available"), SkillsComponent->RequestUnlockSkill(Tree, Skill->SkillId));
	TestEqual(TEXT("The skill reaches its configured maximum level"), SkillsComponent->GetSkillLevel(Tree, Skill->SkillId), 2);
	TestFalse(TEXT("A skill cannot exceed its configured maximum level"), SkillsComponent->RequestUnlockSkill(Tree, Skill->SkillId));

	USkillTree* UnknownTree = NewObject<USkillTree>();
	TestFalse(TEXT("A character cannot unlock a skill from an unregistered tree"), SkillsComponent->RequestUnlockSkill(UnknownTree, Skill->SkillId));
	return true;
}

#endif