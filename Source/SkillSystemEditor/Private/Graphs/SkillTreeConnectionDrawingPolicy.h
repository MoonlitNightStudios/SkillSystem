// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "ConnectionDrawingPolicy.h"

class USkillTree;
class USkillTreeConnectionDrawingExtension;

class FSkillTreeGraphConnectionDrawingPolicy final : public FConnectionDrawingPolicy
{
public:
	FSkillTreeGraphConnectionDrawingPolicy(
		int32 InBackLayerID,
		int32 InFrontLayerID,
		float InZoomFactor,
		const FSlateRect& InClippingRect,
		FSlateWindowElementList& InDrawElements,
		USkillTree* InSkillTree,
		TArray<USkillTreeConnectionDrawingExtension*> InExtensions);

	static TArray<USkillTreeConnectionDrawingExtension*> CollectExtensions(const USkillTree* SkillTree);

	virtual void Draw(TMap<TSharedRef<SWidget>, FArrangedWidget>& InPinGeometries, FArrangedChildren& ArrangedNodes) override;
	virtual void DrawPreviewConnector(const FGeometry& PinGeometry, const FVector2f& StartPoint, const FVector2f& EndPoint, UEdGraphPin* Pin) override;
	virtual void DetermineWiringStyle(UEdGraphPin* OutputPin, UEdGraphPin* InputPin, FConnectionParams& Params) override;

private:
	struct FPendingPreviewConnector
	{
		UEdGraphPin* Pin = nullptr;
		FGeometry PinGeometry;
		FVector2f StartPoint = FVector2f::ZeroVector;
		FVector2f EndPoint = FVector2f::ZeroVector;
	};

	USkillTree* SkillTree = nullptr;
	TArray<USkillTreeConnectionDrawingExtension*> Extensions;
	TArray<FPendingPreviewConnector> PendingPreviewConnectors;
};