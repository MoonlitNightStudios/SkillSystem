// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "SkillNodeWidgetInterface.h"
#include "SkillTreeWidget.generated.h"


class FSlateWindowElementList;
class SWidget;
class SBox;
class SOverlay;
class SSkillTreeViewport;
class USkillTree;
class USkill;
class USkillTreeNodeButton;
class UUserWidget;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSkillSelectedDelegate, USkill*, Skill);


UCLASS()
class SKILLSYSTEM_API USkillTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintCallable, Category = "SkillSystem")
	void SetSkillTree(USkillTree* Tree);

	UFUNCTION(BlueprintCallable, Category = "SkillSystem")
	USkillTree* GetSkillTree() const { return SkillTree; }

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	void PanSkillTree(FVector2D Delta);

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	void SetSkillTreeZoom(float Zoom);

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	void SetSkillTreeZoomAtPosition(float Zoom, FVector2D AnchorPosition);

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	void ResetSkillTreeView();

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	void FitSkillTreeToView();

	UFUNCTION(BlueprintCallable, Category = "SkillSystem|View")
	bool FocusRootNode();

	UFUNCTION(BlueprintPure, Category = "SkillSystem|View")
	float GetSkillTreeZoom() const { return ViewZoom; }

	UFUNCTION(BlueprintPure, Category = "SkillSystem|View")
	FVector2D GetSkillTreeViewOffset() const { return ViewOffset; }

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativePreConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
#if WITH_EDITOR
	void SetEditorPreview(bool bInEditorPreview) { bEditorPreview = bInEditorPreview; }
#endif

	/** Paints extension content and compiled connections. */
	void PaintSkillTreeExtensions(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32& LayerId) const;

	UPROPERTY(BlueprintAssignable, Category = "SkillSystem")
	FSkillSelectedDelegate OnSkillSelected;
	
protected:
	
	friend class SSkillTreeViewport;
	friend class USkillTreeNodeButton;
	void OnSkillButtonClicked(USkill* Skill);
	void EnsureCanvas();
	void RefreshBackgroundWidget();
	void RefreshPresentationWidgets();
	
	UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category = "SkillSystem")
	void SkillSelected(USkill* Skill);

	UPROPERTY(EditAnywhere, Category = "SkillSystem")
	USkillTree* SkillTree = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillSystem|View", meta = (ClampMin = "0.05"))
	float MinimumViewZoom = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillSystem|View", meta = (ClampMin = "0.05"))
	float MaximumViewZoom = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillSystem|View", meta = (ClampMin = "1.01"))
	float WheelZoomMultiplier = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkillSystem|View")
	bool bShowHomeButton = false;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> BackgroundWidget;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UUserWidget>> PresentationWidgetInstances;

	TMap<USkill*, UWidget*> SkillWidgets;
	TMap<USkill*, USkillTreeNodeButton*> SkillNodeButtons;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> RootWidget;
	UPROPERTY(Transient)
	TObjectPtr<USkillTreeNodeButton> RootFocusButton;

	/** Paint layer placed below the UMG content so background/connections render behind skill nodes. */
	TSharedPtr<SWidget> SkillTreePaintLayer;
	TSharedPtr<SSkillTreeViewport> SkillTreeViewport;
	TSharedPtr<SBox> BackgroundWidgetSlot;
	TSharedPtr<SOverlay> BehindConnectionsLayer;
	TSharedPtr<SOverlay> BetweenConnectionsAndNodesLayer;
	TSharedPtr<SOverlay> InFrontOfNodesLayer;
	FVector2D ViewOffset = FVector2D::ZeroVector;
	FVector2D LastViewportSize = FVector2D::ZeroVector;
	float ViewZoom = 1.f;
	bool bNeedsInitialFit = false;
	bool bHasUserAdjustedView = false;
#if WITH_EDITOR
	bool bEditorPreview = false;
#endif

	void ApplyViewTransform();

	UPROPERTY(meta = (BindWidget))
	UCanvasPanel* Canvas = nullptr;
	
};


UCLASS()
class SKILLSYSTEM_API USkillTreeNodeButton : public UButton
{
	GENERATED_BODY()

public:
	void InitializeForSkill(USkillTreeWidget* OwnerWidget, USkill* Skill);
	void InitializeForRoot(USkillTreeWidget* OwnerWidget);

private:
	UFUNCTION()
	void HandleSkillClicked();

	UPROPERTY(Transient)
	TObjectPtr<USkillTreeWidget> SkillTreeWidget;

	UPROPERTY(Transient)
	TObjectPtr<USkill> Skill;
};


UCLASS()
class SKILLSYSTEM_API USkillTreeDefaultNodeWidget : public UUserWidget, public ISkillNodeWidgetInterface
{
	GENERATED_BODY()

public:
	virtual void Init_Implementation(USkill* InSkill) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USkill> Skill;
};
