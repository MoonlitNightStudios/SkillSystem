// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Skill.h"
#include "Layout/PaintGeometry.h"
#include "SkillTreeExtension.generated.h"

class USkillTree;

/** Geometry for a root-to-skill or skill-to-skill connection. */
struct SKILLSYSTEM_API FSkillTreeConnectionData
{
	const USkill* Parent = nullptr;
	const USkill* Child = nullptr;
	FVector2f Start = FVector2f::ZeroVector;
	FVector2f End = FVector2f::ZeroVector;
	TOptional<FSlateRect> StartBounds;
	TOptional<FSlateRect> EndBounds;
	bool bFromRoot = false;
#if WITH_EDITOR
	bool bPreview = false;
	bool bPreviewFromOutput = false;
#endif

	FSkillTreeConnectionData() = default;

	FSkillTreeConnectionData(
		const USkill* InParent,
		const USkill* InChild,
		const FVector2f& InStart,
		const FVector2f& InEnd,
		const TOptional<FSlateRect>& InStartBounds = TOptional<FSlateRect>(),
		const TOptional<FSlateRect>& InEndBounds = TOptional<FSlateRect>())
		: Parent(InParent)
		, Child(InChild)
		, Start(InStart)
		, End(InEnd)
		, StartBounds(InStartBounds)
		, EndBounds(InEndBounds)
		, bFromRoot(InParent == nullptr)
	{
	}
};

/** Shared paint context passed to extensions by the runtime widget and editor preview. */
struct SKILLSYSTEM_API FSkillTreePaintContext
{
	FSlateWindowElementList& DrawElements;
	FPaintGeometry PaintGeometry;
	int32 LayerId = 0;
	FVector2f LocalSize = FVector2f::ZeroVector;
	float ZoomFactor = 1.f;
#if WITH_EDITOR
	bool bEditor = false;
#endif
	const USkillTree* SkillTree = nullptr;
#if WITH_EDITOR
	const TArray<FSkillTreeConnectionData>* GraphConnections = nullptr;
#endif
	const TMap<const USkill*, FSlateRect>* SkillNodeBounds = nullptr;
	TOptional<FSlateRect> RootNodeBounds;

	FSkillTreePaintContext(
		FSlateWindowElementList& InDrawElements,
		const FPaintGeometry& InPaintGeometry,
		int32 InLayerId,
		const FVector2f& InLocalSize,
		float InZoomFactor = 1.f,
#if WITH_EDITOR
		bool bInEditor = false,
#endif
		const USkillTree* InSkillTree = nullptr,
#if WITH_EDITOR
		const TArray<FSkillTreeConnectionData>* InGraphConnections = nullptr,
#endif
		const TMap<const USkill*, FSlateRect>* InSkillNodeBounds = nullptr,
		const TOptional<FSlateRect>& InRootNodeBounds = TOptional<FSlateRect>())
		: DrawElements(InDrawElements)
		, PaintGeometry(InPaintGeometry)
		, LayerId(InLayerId)
		, LocalSize(InLocalSize)
		, ZoomFactor(InZoomFactor)
#if WITH_EDITOR
		, bEditor(bInEditor)
#endif
		, SkillTree(InSkillTree)
#if WITH_EDITOR
		, GraphConnections(InGraphConnections)
#endif
		, SkillNodeBounds(InSkillNodeBounds)
		, RootNodeBounds(InRootNodeBounds)
	{
	}
};

/**
 * Base class for extensible skill tree drawing.
 * Extensions add instanced subclasses to USkillTree::Extensions.
 * The runtime widget and editor preview dispatch through the same hooks.
 * Adds CanExtend()/Extend() interface for optional override.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced)
class SKILLSYSTEM_API USkillTreeExtension : public UObject
{
	GENERATED_BODY()

public:

	/** Returns true when this extension participates in drawing (can extend the widget). */
	virtual bool CanExtend() const { return true; }

	/** Called by the widget to allow the extension to draw.
	 *  The default implementation does nothing; subclasses can override to draw custom content.
	 *  LayerId is the base layer. */
	virtual void Extend(const FSkillTreePaintContext& Context) {}

	/** Virtual destructor. */
	virtual ~USkillTreeExtension() {}
};