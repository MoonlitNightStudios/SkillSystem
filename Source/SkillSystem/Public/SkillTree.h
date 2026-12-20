// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SkillTreeExtension.h"
#include "SkillTree.generated.h"


class USkill;
class USkillTreeWidget;
class UUserWidget;
class APlayerController;

UENUM(BlueprintType)
enum class ESkillTreePresentationLayer : uint8
{
	BehindConnections,
	BetweenConnectionsAndNodes,
	InFrontOfNodes
};

USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillTreePresentationEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation")
	TSubclassOf<UUserWidget> WidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Presentation")
	ESkillTreePresentationLayer Layer = ESkillTreePresentationLayer::BehindConnections;
};


UCLASS(BlueprintType)
class SKILLSYSTEM_API USkillTree : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

#if WITH_EDITORONLY_DATA
	/** Authoring graph. The graph is the source of truth; compile writes runtime connection data. */
	UPROPERTY(NonPIEDuplicateTransient)
	class UEdGraph* Graph = nullptr;
#endif

#if WITH_EDITOR
	USkill* AddSkill();
	void RemoveSkill(USkill* Skill);
#endif

	UFUNCTION(BlueprintCallable, Category = "SkillTree")
	const TArray<USkill*>& GetSkills() const {return Skills;}

	/** Finds a skill by its stable SkillId. */
	UFUNCTION(BlueprintCallable, Category = "SkillTree")
	USkill* FindSkillById(FName InSkillId) const;

	UFUNCTION(BlueprintCallable, Category = "SkillTree")
	UUserWidget* CreateWidget();

	UFUNCTION(BlueprintCallable, Category = "SkillTree")
	USkillTreeWidget* CreateWidgetForPlayer(APlayerController* OwningPlayer);

	UFUNCTION(BlueprintCallable, Category = "SkillTree")
	TSubclassOf<UUserWidget> GetSkillNodeWidgetClass(USkill* Skill) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SkillTree")
	FText SkillTreeName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node")
	TSubclassOf<UUserWidget> RootWidget;

	/** Legacy background retained for existing assets; use PresentationWidgets for new content. */
	UPROPERTY()
	TSubclassOf<UUserWidget> BackgroundWidgetClass;

	/** Ordered presentation widgets rendered around connections and skill nodes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TArray<FSkillTreePresentationEntry> PresentationWidgets;

	/** Widget class used to display the tree in game and in the editor preview. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TSubclassOf<USkillTreeWidget> SkillTreeWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Node", meta = (MustImplement = "/Script/SkillSystem.SkillNodeWidgetInterface"))
	TSubclassOf<UUserWidget> DefaultSkillWidget;

	UPROPERTY(EditAnywhere, Instanced, Category = "Debug")
	TArray<USkill*> Skills;

	/** Shared drawing/behavior extensions used by both the UMG widget and the skill tree editor. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite, Category = "Extensions")
	TArray<TObjectPtr<USkillTreeExtension>> Extensions;

	/** Compiled: skills connected directly to the root node. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Compiled")
	TArray<USkill*> RootSkills;

	/** True once the graph has been compiled into runtime connection data. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Compiled")
	bool bHasCompiledData = false;

private:

#if WITH_EDITOR
	friend class USkillTreeAssetFactory;
#endif //WITH_EDITOR

};
