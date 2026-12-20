// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Interface.h"
#include "SkillRequirement.generated.h"

class AActor;
class USkill;
class USkillTree;
class USkillsComponent;


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillRequirementContext
{
	GENERATED_BODY()

	USkillsComponent* SkillsComponent = nullptr;
	AActor* Owner = nullptr;
	USkillTree* SkillTree = nullptr;
	USkill* Skill = nullptr;
	int32 RequestedLevel = 1;
};


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillRequirement
{
	GENERATED_BODY()

	virtual bool Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const;
};


UENUM(BlueprintType)
enum class ESkillRequirementMatch : uint8
{
	All,
	Any
};


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillRequirementGroup : public FSkillRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	ESkillRequirementMatch Match = ESkillRequirementMatch::All;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement", meta = (BaseStruct = "/Script/SkillSystem.SkillRequirement", ExcludeBaseStruct))
	TArray<FInstancedStruct> Requirements;

	virtual bool Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const override;
};


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillMinimumLevelRequirement : public FSkillRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	TObjectPtr<USkillTree> RequiredTree = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	FName RequiredSkillId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement", meta = (ClampMin = "1"))
	int32 MinimumLevel = 1;

	virtual bool Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const override;
};
