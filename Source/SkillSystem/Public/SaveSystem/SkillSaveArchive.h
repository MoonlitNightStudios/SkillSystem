// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SkillSaveArchive.generated.h"


class USkillTree;


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillProgressionSaveEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill System|Save")
	TSoftObjectPtr<USkillTree> SkillTree;

	UPROPERTY(BlueprintReadOnly, Category = "Skill System|Save")
	FName SkillId;

	UPROPERTY(BlueprintReadOnly, Category = "Skill System|Save")
	int32 Level = 0;
};


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillSaveArchive
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill System|Save")
	TArray<TSoftObjectPtr<USkillTree>> RegisteredSkillTrees;

	UPROPERTY(BlueprintReadOnly, Category = "Skill System|Save")
	TArray<FSkillProgressionSaveEntry> Progression;

	void Reset()
	{
		RegisteredSkillTrees.Reset();
		Progression.Reset();
	}
};