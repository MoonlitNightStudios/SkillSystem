// Copyright Moonlit Night Studios Ltd. All rights Reserved.

#include "Skill.h"

bool USkill::CanUnlockAtLevel_Implementation(int32 Level) const
{
	return Level > 0 && Level <= FMath::Max(MaximumLevel, 1);
}

//Skill status
UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_SkillTree_SkillStatus_Obtained, "SkillTree.SkillStatus.Obtained", "Skill Status: Skill has been obtained")
UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_SkillTree_SkillStatus_Hidden, "SkillTree.SkillStatus.Hidden", "Skill Status: Skill is hidden")
