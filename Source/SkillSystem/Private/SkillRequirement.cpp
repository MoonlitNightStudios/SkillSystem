// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "SkillRequirement.h"

#include "GameFramework/Actor.h"
#include "Skill.h"
#include "SkillTree.h"
#include "SkillsComponent.h"


bool FSkillRequirement::Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const
{
	OutFailureReason = FText::FromString(TEXT("This skill requirement type has no evaluator."));
	return false;
}


bool FSkillRequirementGroup::Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const
{
	if (Match == ESkillRequirementMatch::All)
	{
		for (const FInstancedStruct& RequirementInstance : Requirements)
		{
			const FSkillRequirement* Requirement = RequirementInstance.GetPtr<FSkillRequirement>();
			if (!Requirement || !Requirement->Evaluate(Context, OutFailureReason))
			{
				if (OutFailureReason.IsEmpty())
				{
					OutFailureReason = FText::FromString(TEXT("An AND requirement is invalid or was not met."));
				}
				return false;
			}
		}
		return true;
	}

	for (const FInstancedStruct& RequirementInstance : Requirements)
	{
		const FSkillRequirement* Requirement = RequirementInstance.GetPtr<FSkillRequirement>();
		FText FailureReason;
		if (Requirement && Requirement->Evaluate(Context, FailureReason))
		{
			return true;
		}
	}

	OutFailureReason = FText::FromString(TEXT("None of the OR requirements were met."));
	return false;
}


bool FSkillMinimumLevelRequirement::Evaluate(const FSkillRequirementContext& Context, FText& OutFailureReason) const
{
	const USkillTree* Tree = RequiredTree ? RequiredTree.Get() : Context.SkillTree;
	if (!Context.SkillsComponent || !Tree || RequiredSkillId.IsNone())
	{
		OutFailureReason = FText::FromString(TEXT("The required skill or tree is invalid."));
		return false;
	}

	if (Context.SkillsComponent->GetSkillLevel(Tree, RequiredSkillId) >= FMath::Max(MinimumLevel, 1))
	{
		return true;
	}

	OutFailureReason = FText::FromString(TEXT("The required skill level has not been reached."));
	return false;
}
