// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SkillTreeExtension.h"
#include "SkillTreeConnectionDrawingExtension.generated.h"

/**
 * Draws compiled connections in the runtime widget and live graph links in the editor.
 */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced)
class SKILLSYSTEM_API USkillTreeConnectionDrawingExtension : public USkillTreeExtension
{
	GENERATED_BODY()
public:
	virtual void Extend(const FSkillTreePaintContext& Context) override;
	virtual void DrawConnection(const FSkillTreePaintContext& Context, const FSkillTreeConnectionData& Connection) const;

	/** Color of the connection line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Connection Drawing")
	FLinearColor ConnectionColor = FLinearColor::White;
	
	/** Thickness of the connection line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Connection Drawing", meta = (ClampMin = "0.0"))
	float ConnectionThickness = 5.f;
	
	/** Optional offset applied to the clipped start point. Scaled by graph zoom in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Connection Drawing")
	FVector2f StartOffset = FVector2f::ZeroVector;
	
	/** Optional offset applied to the clipped end point. Scaled by graph zoom in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Connection Drawing")
	FVector2f EndOffset = FVector2f::ZeroVector;
	
	virtual bool CanExtend() const override { return true; }
};
