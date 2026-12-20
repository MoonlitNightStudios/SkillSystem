// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EdGraph/EdGraph.h"
#include "SkillTree.h"
#include "SkillTreeGraph.generated.h"


class UWorld;


UCLASS()
class SKILLSYSTEMEDITOR_API USkillTreeGraph : public UEdGraph
{
	GENERATED_BODY()
	
public:

	UPROPERTY()
	TObjectPtr<USkillTree> SkillTree;

	/** Prefer the owning outer so duplicated graphs automatically resolve to their duplicated tree. */
	USkillTree* GetSkillTree() const
	{
		if (USkillTree* OuterTree = Cast<USkillTree>(GetOuter()))
		{
			return OuterTree;
		}
		return SkillTree;
	}

	void SetPreviewWorld(UWorld* InWorld)
	{
		PreviewWorld = InWorld;
	}

	UWorld* GetPreviewWorld() const
	{
		return PreviewWorld.Get();
	}

private:

	/** Preview world used for creating node UMG previews without global editor lookups. */
	TWeakObjectPtr<UWorld> PreviewWorld;

};
