// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "SkillTreeConnectionDrawingExtension.h"
#include "SkillTreeWidget.h"
#include "SkillTreeExtensionTestTypes.generated.h"

UCLASS()
class USkillTreeConnectionDrawingTestExtension : public USkillTreeConnectionDrawingExtension
{
	GENERATED_BODY()

public:
	virtual void Extend(const FSkillTreePaintContext& Context) override
	{
		++ExtendCalls;
		Super::Extend(Context);
	}

	virtual void DrawConnection(const FSkillTreePaintContext& Context, const FSkillTreeConnectionData& Connection) const override
	{
		DrawnConnections.Add(Connection);
		LastDrawZoomFactor = Context.ZoomFactor;
	}

	int32 ExtendCalls = 0;
	mutable float LastDrawZoomFactor = 1.f;
	mutable TArray<FSkillTreeConnectionData> DrawnConnections;
};

UCLASS()
class USkillTreeWidgetTestHarness : public USkillTreeWidget
{
	GENERATED_BODY()
};