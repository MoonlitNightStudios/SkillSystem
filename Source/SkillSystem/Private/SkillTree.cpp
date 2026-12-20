// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "SkillTree.h"
#include "Skill.h"
#include "SkillTreeExtension.h"
#include "SkillTreeWidget.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#if WITH_EDITOR
#include "Misc/Guid.h"
#endif

#if WITH_EDITOR

void USkillTree::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
}

static FName MakeUniqueSkillId(const USkillTree* Tree)
{
	FName NewId;
	do
	{
		NewId = FName(*FString::Printf(TEXT("Skill_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Short)));
	}
	while (Tree && Tree->Skills.ContainsByPredicate([NewId](const USkill* Skill)
	{
		return Skill && Skill->SkillId == NewId;
	}));

	return NewId;
}

USkill* USkillTree::AddSkill()
{
	Modify();
	USkill* Skill = NewObject<USkill>(this);
	const int32 SkillIndex = Skills.Num();
	Skill->SkillId = MakeUniqueSkillId(this);
	Skill->NodeLocation = FVector2f((SkillIndex % 4) * 300.f, -(SkillIndex / 4 + 1) * 220.f);
	Skills.Add(Skill);
	MarkPackageDirty();
	return Skill;
}

void USkillTree::RemoveSkill(USkill* Skill)
{
	if (!Skill)
	{
		return;
	}

	Modify();
	Skills.Remove(Skill);
	RootSkills.Remove(Skill);
	MarkPackageDirty();
}
#endif

USkill* USkillTree::FindSkillById(FName InSkillId) const
{
	if (InSkillId.IsNone())
	{
		return nullptr;
	}

	for (USkill* Skill : Skills)
	{
		if (Skill && Skill->SkillId == InSkillId)
		{
			return Skill;
		}
	}
	return nullptr;
}

UUserWidget* USkillTree::CreateWidget()
{
	UWorld* World = GetWorld();
	return CreateWidgetForPlayer(World ? World->GetFirstPlayerController() : nullptr);
}

USkillTreeWidget* USkillTree::CreateWidgetForPlayer(APlayerController* OwningPlayer)
{
	if (!OwningPlayer)
	{
		return nullptr;
	}

	TSubclassOf<USkillTreeWidget> WidgetClass = SkillTreeWidgetClass;
	if (!WidgetClass)
	{
		WidgetClass = USkillTreeWidget::StaticClass();
	}
	USkillTreeWidget* Widget = ::CreateWidget<USkillTreeWidget>(OwningPlayer, WidgetClass);
	if (Widget)
	{
		Widget->SetSkillTree(this);
	}
	return Widget;
}

TSubclassOf<UUserWidget> USkillTree::GetSkillNodeWidgetClass(USkill* Skill) const
{
	if (Skill && Skill->SkillWidgetOverride)
	{
		return Skill->SkillWidgetOverride;
	}
	if (DefaultSkillWidget)
	{
		return DefaultSkillWidget;
	}
	return USkillTreeDefaultNodeWidget::StaticClass();
}
