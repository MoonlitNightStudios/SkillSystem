// Copyright Moonlit Night Studios Ltd. All Rights Reserved.


#include "SkillTreeWidget.h"

#include "Skill.h"
#include "SkillNodeWidgetInterface.h"
#include "SkillTree.h"
#include "SkillTreeExtension.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"


class SSkillTreePaintWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSkillTreePaintWidget) {}
		SLATE_ARGUMENT(USkillTreeWidget*, OwnerWidget)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerWidget = InArgs._OwnerWidget;
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D::ZeroVector;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		int32 LastLayerId = LayerId;
		if (USkillTreeWidget* Owner = OwnerWidget.Get())
		{
			Owner->PaintSkillTreeExtensions(AllottedGeometry, OutDrawElements, LastLayerId);
		}
		return LastLayerId + 1;
	}

private:

	TWeakObjectPtr<USkillTreeWidget> OwnerWidget;
};

class SSkillTreeViewport : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSkillTreeViewport) {}
		SLATE_ARGUMENT(USkillTreeWidget*, OwnerWidget)
		SLATE_ARGUMENT(TSharedPtr<SWidget>, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerWidget = InArgs._OwnerWidget;
		ContentWidget = InArgs._Content.IsValid() ? InArgs._Content : SNullWidget::NullWidget;
		ChildSlot
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			ContentWidget.ToSharedRef()
		];
		SetClipping(EWidgetClipping::ClipToBounds);
	}

	void SetViewTransform(float Zoom, const FVector2D& Offset)
	{
		ContentWidget->SetRenderTransform(FSlateRenderTransform(FScale2D(Zoom), FVector2f(Offset)));
		ContentWidget->SetRenderTransformPivot(FVector2D::ZeroVector);
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		const FKey Button = MouseEvent.GetEffectingButton();
		if (Button != EKeys::RightMouseButton && Button != EKeys::MiddleMouseButton)
		{
			return FReply::Unhandled();
		}

		PanButton = Button;
		if (USkillTreeWidget* Owner = OwnerWidget.Get())
		{
			Owner->LastViewportSize = MyGeometry.GetLocalSize();
		}
		LastMousePosition = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (PanButton.IsValid() && MouseEvent.GetEffectingButton() == PanButton)
		{
			PanButton = FKey();
			return FReply::Handled().ReleaseMouseCapture();
		}
		return FReply::Unhandled();
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (!PanButton.IsValid())
		{
			return FReply::Unhandled();
		}
		if (!HasMouseCapture())
		{
			PanButton = FKey();
			return FReply::Unhandled();
		}

		const FVector2D CurrentPosition = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		if (USkillTreeWidget* Owner = OwnerWidget.Get())
		{
			Owner->PanSkillTree(CurrentPosition - LastMousePosition);
		}
		LastMousePosition = CurrentPosition;
		return FReply::Handled();
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		if (USkillTreeWidget* Owner = OwnerWidget.Get())
		{
			Owner->LastViewportSize = MyGeometry.GetLocalSize();
			const float Multiplier = FMath::IsFinite(Owner->WheelZoomMultiplier)
				? FMath::Max(1.01f, Owner->WheelZoomMultiplier)
				: 1.15f;
			const float NewZoom = Owner->GetSkillTreeZoom() * FMath::Pow(Multiplier, MouseEvent.GetWheelDelta());
			Owner->SetSkillTreeZoomAtPosition(NewZoom, MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

private:
	TWeakObjectPtr<USkillTreeWidget> OwnerWidget;
	TSharedPtr<SWidget> ContentWidget;
	FVector2D LastMousePosition = FVector2D::ZeroVector;
	FKey PanButton;
};

static TOptional<FSlateRect> GetWidgetBoundsInPaintSpace(const UWidget* Widget, const FGeometry& PaintGeometry)
{
	if (!Widget)
	{
		return TOptional<FSlateRect>();
	}

	const FGeometry& WidgetGeometry = Widget->GetCachedGeometry();
	if (WidgetGeometry.GetLocalSize().X <= UE_SMALL_NUMBER || WidgetGeometry.GetLocalSize().Y <= UE_SMALL_NUMBER)
	{
		return TOptional<FSlateRect>();
	}

	const FSlateRect AbsoluteBounds = WidgetGeometry.GetRenderBoundingRect();
	const FVector2f LocalFirst = PaintGeometry.AbsoluteToLocal(FVector2f(AbsoluteBounds.Left, AbsoluteBounds.Top));
	const FVector2f LocalSecond = PaintGeometry.AbsoluteToLocal(FVector2f(AbsoluteBounds.Right, AbsoluteBounds.Bottom));
	const FVector2f Minimum(FMath::Min(LocalFirst.X, LocalSecond.X), FMath::Min(LocalFirst.Y, LocalSecond.Y));
	const FVector2f Maximum(FMath::Max(LocalFirst.X, LocalSecond.X), FMath::Max(LocalFirst.Y, LocalSecond.Y));
	return TOptional<FSlateRect>(FSlateRect(Minimum, Maximum));
}


void USkillTreeWidget::SetSkillTree(USkillTree* Tree)
{
	SkillTree = Tree;
	if (!bHasUserAdjustedView)
	{
		bNeedsInitialFit = Tree != nullptr;
	}
	if (!WidgetTree)
	{
		return;
	}

	EnsureCanvas();
	RefreshBackgroundWidget();
	RefreshPresentationWidgets();
	if (!Canvas)
	{
		return;
	}

	Canvas->ClearChildren();
	RootWidget = nullptr;
	RootFocusButton = nullptr;
	SkillWidgets.Empty();
	SkillNodeButtons.Empty();

	if (Tree)
	{
		TSubclassOf<UUserWidget> RootWidgetClass = Tree->RootWidget;
		if (!RootWidgetClass)
		{
			RootWidgetClass = USkillTreeDefaultNodeWidget::StaticClass();
		}
		if (UUserWidget* NewRootWidget = CreateWidget<UUserWidget>(this, RootWidgetClass))
		{
			if (USkillTreeDefaultNodeWidget* DefaultRootWidget = Cast<USkillTreeDefaultNodeWidget>(NewRootWidget))
			{
				DefaultRootWidget->Init(nullptr);
			}

			RootFocusButton = WidgetTree->ConstructWidget<USkillTreeNodeButton>(USkillTreeNodeButton::StaticClass());
			if (RootFocusButton)
			{
				RootFocusButton->InitializeForRoot(this);
				RootFocusButton->SetContent(NewRootWidget);
				RootWidget = RootFocusButton;
				if (UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(RootFocusButton))
				{
					CanvasSlot->SetPosition(FVector2D::ZeroVector);
					CanvasSlot->SetAutoSize(true);
					CanvasSlot->SetAlignment(FVector2D(0.5, 0.5));
					CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
				}
			}
		}

		for (USkill* Skill : Tree->Skills)
		{
			if (!Skill)
			{
				continue;
			}

			UUserWidget* SkillWidget = CreateWidget<UUserWidget>(this, Tree->GetSkillNodeWidgetClass(Skill));
			if (!SkillWidget)
			{
				continue;
			}

			if (SkillWidget->Implements<USkillNodeWidgetInterface>())
			{
				ISkillNodeWidgetInterface::Execute_Init(SkillWidget, Skill);
			}

			USkillTreeNodeButton* SkillButton = WidgetTree->ConstructWidget<USkillTreeNodeButton>(USkillTreeNodeButton::StaticClass());
			if (!SkillButton)
			{
				continue;
			}

			SkillButton->InitializeForSkill(this, Skill);
			SkillButton->SetContent(SkillWidget);

			if (UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(SkillButton))
			{
				CanvasSlot->SetAlignment(FVector2D(0.5, 0.5));
				CanvasSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
				CanvasSlot->SetAutoSize(true);
				CanvasSlot->SetPosition(FVector2D(Skill->NodeLocation));
			}

			SkillWidgets.Add(Skill, SkillWidget);
			SkillNodeButtons.Add(Skill, SkillButton);
		}
	}
	else
	{
		bNeedsInitialFit = false;
	}
	if (bNeedsInitialFit && SkillTreeViewport.IsValid())
	{
		FitSkillTreeToView();
	}

	if (SkillTreePaintLayer.IsValid())
	{
		SkillTreePaintLayer->Invalidate(EInvalidateWidgetReason::Paint);
	}
}


void USkillTreeWidget::PanSkillTree(FVector2D Delta)
{
	if (!FMath::IsFinite(Delta.X) || !FMath::IsFinite(Delta.Y))
	{
		return;
	}

	ViewOffset += Delta;
	bNeedsInitialFit = false;
	bHasUserAdjustedView = true;
	ApplyViewTransform();
}


void USkillTreeWidget::SetSkillTreeZoom(float Zoom)
{
	FVector2D Anchor = LastViewportSize * 0.5;
	if (SkillTreeViewport.IsValid())
	{
		Anchor = SkillTreeViewport->GetCachedGeometry().GetLocalSize() * 0.5;
	}
	SetSkillTreeZoomAtPosition(Zoom, Anchor);
}


void USkillTreeWidget::SetSkillTreeZoomAtPosition(float Zoom, FVector2D AnchorPosition)
{
	const float MinimumZoom = FMath::IsFinite(MinimumViewZoom) ? FMath::Max(MinimumViewZoom, 0.05f) : 0.25f;
	const float MaximumZoom = FMath::IsFinite(MaximumViewZoom) ? FMath::Max(MaximumViewZoom, MinimumZoom) : FMath::Max(2.5f, MinimumZoom);
	const float RequestedZoom = FMath::IsFinite(Zoom) ? Zoom : ViewZoom;
	const float NewZoom = FMath::Clamp(RequestedZoom, MinimumZoom, MaximumZoom);
	if (!FMath::IsFinite(AnchorPosition.X) || !FMath::IsFinite(AnchorPosition.Y) || FMath::IsNearlyEqual(NewZoom, ViewZoom))
	{
		return;
	}

	const float ZoomRatio = NewZoom / ViewZoom;
	ViewOffset = AnchorPosition - (AnchorPosition - ViewOffset) * ZoomRatio;
	ViewZoom = NewZoom;
	bNeedsInitialFit = false;
	bHasUserAdjustedView = true;
	ApplyViewTransform();
}


void USkillTreeWidget::ResetSkillTreeView()
{
	ViewOffset = FVector2D::ZeroVector;
	const float MinimumZoom = FMath::IsFinite(MinimumViewZoom) ? FMath::Max(MinimumViewZoom, 0.05f) : 0.25f;
	const float MaximumZoom = FMath::IsFinite(MaximumViewZoom) ? FMath::Max(MaximumViewZoom, MinimumZoom) : FMath::Max(2.5f, MinimumZoom);
	ViewZoom = FMath::Clamp(1.f, MinimumZoom, MaximumZoom);
	bNeedsInitialFit = false;
	bHasUserAdjustedView = false;
	ApplyViewTransform();
}


void USkillTreeWidget::FitSkillTreeToView()
{
	if (!SkillTree || !SkillTreeViewport.IsValid())
	{
		return;
	}

	const FVector2D ViewportSize = SkillTreeViewport->GetCachedGeometry().GetLocalSize();
	if (ViewportSize.X <= 1.f || ViewportSize.Y <= 1.f)
	{
		bNeedsInitialFit = true;
		return;
	}

	FVector2D RootSize = RootFocusButton ? RootFocusButton->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
	if (RootSize.X <= 1.f || RootSize.Y <= 1.f)
	{
		RootSize = FVector2D(192.f, 96.f);
	}
	FVector2D Minimum = -RootSize * 0.5;
	FVector2D Maximum = RootSize * 0.5;
	for (const USkill* Skill : SkillTree->Skills)
	{
		if (Skill)
		{
			FVector2D NodeSize = FVector2D::ZeroVector;
			if (USkillTreeNodeButton* const* SkillButton = SkillNodeButtons.Find(const_cast<USkill*>(Skill)))
			{
				NodeSize = (*SkillButton)->GetCachedGeometry().GetLocalSize();
			}
			if (NodeSize.X <= 1.f || NodeSize.Y <= 1.f)
			{
				NodeSize = FVector2D(192.f, 96.f);
			}

			const FVector2D NodeCenter(Skill->NodeLocation.X, Skill->NodeLocation.Y);
			const FVector2D NodeHalfSize = NodeSize * 0.5;
			Minimum.X = FMath::Min(Minimum.X, NodeCenter.X - NodeHalfSize.X);
			Minimum.Y = FMath::Min(Minimum.Y, NodeCenter.Y - NodeHalfSize.Y);
			Maximum.X = FMath::Max(Maximum.X, NodeCenter.X + NodeHalfSize.X);
			Maximum.Y = FMath::Max(Maximum.Y, NodeCenter.Y + NodeHalfSize.Y);
		}
	}

	const FVector2D ContentSize = Maximum - Minimum + FVector2D(64.f, 64.f);
	const float MinimumZoom = FMath::IsFinite(MinimumViewZoom) ? FMath::Max(MinimumViewZoom, 0.05f) : 0.25f;
	const float MaximumZoom = FMath::IsFinite(MaximumViewZoom) ? FMath::Max(MaximumViewZoom, MinimumZoom) : FMath::Max(2.5f, MinimumZoom);
	const float FitZoom = FMath::Min(ViewportSize.X / ContentSize.X, ViewportSize.Y / ContentSize.Y);
	ViewZoom = FMath::Clamp(FitZoom, MinimumZoom, MaximumZoom);
	const FVector2D ContentCenter = (Minimum + Maximum) * 0.5;
	ViewOffset = ViewportSize * 0.5 - ContentCenter * ViewZoom;
	LastViewportSize = ViewportSize;
	bNeedsInitialFit = false;
	bHasUserAdjustedView = false;
	ApplyViewTransform();
}


bool USkillTreeWidget::FocusRootNode()
{
	if (!RootFocusButton)
	{
		return false;
	}

	RootFocusButton->SetKeyboardFocus();
	return true;
}


void USkillTreeWidget::ApplyViewTransform()
{
	if (SkillTreeViewport.IsValid())
	{
		SkillTreeViewport->SetViewTransform(ViewZoom, ViewOffset);
	}
}


void USkillTreeWidget::EnsureCanvas()
{
	if (!WidgetTree || Canvas)
	{
		return;
	}

	Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Canvas)
	{
		Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SkillTreeCanvas"));
		WidgetTree->RootWidget = Canvas;
	}
}


void USkillTreeWidget::RefreshBackgroundWidget()
{
	TSubclassOf<UUserWidget> BackgroundClass = SkillTree ? SkillTree->BackgroundWidgetClass : nullptr;
	if (!BackgroundClass)
	{
		BackgroundWidget = nullptr;
	}
	else if (!BackgroundWidget || BackgroundWidget->GetClass() != BackgroundClass.Get())
	{
		BackgroundWidget = CreateWidget<UUserWidget>(this, BackgroundClass);
	}

	if (BackgroundWidgetSlot.IsValid())
	{
		if (BackgroundWidget)
		{
			BackgroundWidgetSlot->SetContent(BackgroundWidget->TakeWidget());
		}
		else
		{
			BackgroundWidgetSlot->SetContent(SNullWidget::NullWidget);
		}
	}
}


void USkillTreeWidget::RefreshPresentationWidgets()
{
	if (BehindConnectionsLayer.IsValid())
	{
		BehindConnectionsLayer->ClearChildren();
	}
	if (BetweenConnectionsAndNodesLayer.IsValid())
	{
		BetweenConnectionsAndNodesLayer->ClearChildren();
	}
	if (InFrontOfNodesLayer.IsValid())
	{
		InFrontOfNodesLayer->ClearChildren();
	}

	PresentationWidgetInstances.Empty();
	if (!SkillTree)
	{
		return;
	}

	PresentationWidgetInstances.Reserve(SkillTree->PresentationWidgets.Num());
	for (const FSkillTreePresentationEntry& Entry : SkillTree->PresentationWidgets)
	{
		PresentationWidgetInstances.Add(Entry.WidgetClass ? CreateWidget<UUserWidget>(this, Entry.WidgetClass) : nullptr);
	}

	for (int32 Index = 0; Index < SkillTree->PresentationWidgets.Num(); ++Index)
	{
		UUserWidget* Widget = PresentationWidgetInstances[Index];
		if (!Widget)
		{
			continue;
		}

		TSharedPtr<SOverlay> TargetLayer;
		switch (SkillTree->PresentationWidgets[Index].Layer)
		{
		case ESkillTreePresentationLayer::BehindConnections:
			TargetLayer = BehindConnectionsLayer;
			break;
		case ESkillTreePresentationLayer::BetweenConnectionsAndNodes:
			TargetLayer = BetweenConnectionsAndNodesLayer;
			break;
		case ESkillTreePresentationLayer::InFrontOfNodes:
			TargetLayer = InFrontOfNodesLayer;
			break;
		default:
			continue;
		}

		if (TargetLayer.IsValid())
		{
			TargetLayer->AddSlot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				Widget->TakeWidget()
			];
		}
	}
}


TSharedRef<SWidget> USkillTreeWidget::RebuildWidget()
{
	EnsureCanvas();
	TSharedRef<SWidget> Content = Super::RebuildWidget();

	TSharedRef<SSkillTreePaintWidget> PaintLayer = SNew(SSkillTreePaintWidget).OwnerWidget(this);
	SkillTreePaintLayer = PaintLayer;
	SAssignNew(BackgroundWidgetSlot, SBox);
	SAssignNew(BehindConnectionsLayer, SOverlay);
	SAssignNew(BetweenConnectionsAndNodesLayer, SOverlay);
	SAssignNew(InFrontOfNodesLayer, SOverlay);
	RefreshBackgroundWidget();
	RefreshPresentationWidgets();

	TSharedRef<SWidget> SkillTreeContent = SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			BackgroundWidgetSlot.ToSharedRef()
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			BehindConnectionsLayer.ToSharedRef()
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			PaintLayer
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			BetweenConnectionsAndNodesLayer.ToSharedRef()
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			Content
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			InFrontOfNodesLayer.ToSharedRef()
		];

	SAssignNew(SkillTreeViewport, SSkillTreeViewport)
	.OwnerWidget(this)
	.Content(SkillTreeContent);
	ApplyViewTransform();

	if (bShowHomeButton)
	{
		const TWeakObjectPtr<USkillTreeWidget> WeakThis(this);
		return SNew(SOverlay)
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				SkillTreeViewport.ToSharedRef()
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(12.f)
			[
				SNew(SButton)
				.OnClicked_Lambda([WeakThis]()
				{
					if (USkillTreeWidget* Owner = WeakThis.Get())
					{
						Owner->FocusRootNode();
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("Home")))
				]
			];
	}

	return SkillTreeViewport.ToSharedRef();
}


void USkillTreeWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (SkillTree)
	{
		SetSkillTree(SkillTree);
	}
}


void USkillTreeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (GetOwningPlayer())
	{
		FocusRootNode();
	}
}


void USkillTreeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bNeedsInitialFit && !bHasUserAdjustedView)
	{
		FitSkillTreeToView();
	}
}


void USkillTreeWidget::NativeDestruct()
{
	SkillTreePaintLayer.Reset();
	SkillTreeViewport.Reset();
	BackgroundWidgetSlot.Reset();
	BehindConnectionsLayer.Reset();
	BetweenConnectionsAndNodesLayer.Reset();
	InFrontOfNodesLayer.Reset();
	PresentationWidgetInstances.Empty();
	Super::NativeDestruct();
}


void USkillTreeWidget::PaintSkillTreeExtensions(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32& LayerId) const
{
	if (!SkillTree)
	{
		return;
	}

	const FVector2f LocalSize = AllottedGeometry.GetLocalSize();
	const FPaintGeometry PaintGeometry = AllottedGeometry.ToPaintGeometry();
	const TOptional<FSlateRect> RootNodeBounds = GetWidgetBoundsInPaintSpace(RootWidget, AllottedGeometry);
	TMap<const USkill*, FSlateRect> SkillNodeBounds;
	SkillNodeBounds.Reserve(SkillNodeButtons.Num());
	for (const TPair<USkill*, USkillTreeNodeButton*>& SkillButton : SkillNodeButtons)
	{
		const TOptional<FSlateRect> Bounds = GetWidgetBoundsInPaintSpace(SkillButton.Value, AllottedGeometry);
		if (Bounds.IsSet())
		{
			SkillNodeBounds.Add(SkillButton.Key, Bounds.GetValue());
		}
	}

	for (const TObjectPtr<USkillTreeExtension>& Extension : SkillTree->Extensions)
	{
		if (!Extension || !Extension->CanExtend())
		{
			continue;
		}

		LayerId++;
#if WITH_EDITOR
		const FSkillTreePaintContext Context(OutDrawElements, PaintGeometry, LayerId, LocalSize, 1.f, bEditorPreview, SkillTree, nullptr, &SkillNodeBounds, RootNodeBounds);
#else
		const FSkillTreePaintContext Context(OutDrawElements, PaintGeometry, LayerId, LocalSize, 1.f, SkillTree, &SkillNodeBounds, RootNodeBounds);
#endif
		Extension->Extend(Context);
	}
}


void USkillTreeWidget::OnSkillButtonClicked(USkill* Skill)
{
	if (!Skill)
	{
		return;
	}

	SkillSelected(Skill);
	OnSkillSelected.Broadcast(Skill);
}


void USkillTreeNodeButton::InitializeForSkill(USkillTreeWidget* OwnerWidget, USkill* InSkill)
{
	SkillTreeWidget = OwnerWidget;
	Skill = InSkill;
	InitIsFocusable(true);
	OnClicked.AddDynamic(this, &USkillTreeNodeButton::HandleSkillClicked);
}


void USkillTreeNodeButton::InitializeForRoot(USkillTreeWidget* OwnerWidget)
{
	SkillTreeWidget = OwnerWidget;
	Skill = nullptr;
	InitIsFocusable(true);
	OnClicked.AddDynamic(this, &USkillTreeNodeButton::HandleSkillClicked);
}


void USkillTreeNodeButton::HandleSkillClicked()
{
	if (SkillTreeWidget)
	{
		SkillTreeWidget->OnSkillButtonClicked(Skill);
	}
}


void USkillTreeDefaultNodeWidget::Init_Implementation(USkill* InSkill)
{
	Skill = InSkill;
}


TSharedRef<SWidget> USkillTreeDefaultNodeWidget::RebuildWidget()
{
	FText Label = Skill ? Skill->SkillName : FText::FromString(TEXT("Root"));
	if (Skill && Label.IsEmpty())
	{
		Label = FText::FromName(Skill->SkillId);
	}

	const FLinearColor BackgroundColor = Skill
		? FLinearColor(0.055f, 0.11f, 0.17f, 0.96f)
		: FLinearColor(0.45f, 0.28f, 0.08f, 0.98f);
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(BackgroundColor)
		.Padding(FMargin(14.f, 8.f))
		[
			SNew(STextBlock)
			.Text(Label)
			.ColorAndOpacity(FLinearColor::White)
		];
}