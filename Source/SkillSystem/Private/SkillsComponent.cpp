// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "SkillsComponent.h"

#include "Abilities/GameplayAbility.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "Skill.h"
#include "SkillRequirement.h"
#include "SkillTree.h"


USkillsComponent::USkillsComponent()
{
	SetIsReplicatedByDefault(true);
}


void USkillsComponent::AddSkillTree(USkillTree* SkillTree)
{
	if (!SkillTree || (GetOwner() && !GetOwner()->HasAuthority()))
	{
		return;
	}

	if (!SkillTrees.Contains(SkillTree))
	{
		SkillTrees.Add(SkillTree);
		if (GetOwner())
		{
			GetOwner()->ForceNetUpdate();
		}
	}
}


void USkillsComponent::AddSkillTrees(const TArray<USkillTree*>& InSkillTrees)
{
	for (USkillTree* SkillTree : InSkillTrees)
	{
		AddSkillTree(SkillTree);
	}
}


void USkillsComponent::AddSkillTreeBySoftReference(TSoftObjectPtr<USkillTree> SkillTree)
{
	if ((GetOwner() && !GetOwner()->HasAuthority()) || SkillTree.IsNull())
	{
		return;
	}

	if (USkillTree* LoadedSkillTree = SkillTree.LoadSynchronous())
	{
		AddSkillTree(LoadedSkillTree);
	}
}


void USkillsComponent::AddSkillTreesBySoftReference(const TArray<TSoftObjectPtr<USkillTree>>& InSkillTrees)
{
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		return;
	}

	for (const TSoftObjectPtr<USkillTree>& SkillTree : InSkillTrees)
	{
		AddSkillTreeBySoftReference(SkillTree);
	}
}


USkill* USkillsComponent::FindSkillByAbilityClass(TSubclassOf<UGameplayAbility> AbilityClass) const
{
	if (!AbilityClass)
	{
		return nullptr;
	}

	for (const USkillTree* SkillTree : SkillTrees)
	{
		if (!SkillTree)
		{
			continue;
		}

		for (USkill* Skill : SkillTree->GetSkills())
		{
			if (Skill && Skill->Ability == AbilityClass)
			{
				return Skill;
			}
		}
	}

	return nullptr;
}


int32 USkillsComponent::GetSkillLevel(const USkillTree* SkillTree, FName SkillId) const
{
	if (!SkillTree || SkillId.IsNone())
	{
		return 0;
	}

	for (const FSkillProgressionEntry& Entry : Progression)
	{
		if (Entry.SkillTree == SkillTree && Entry.SkillId == SkillId)
		{
			return Entry.Level;
		}
	}
	return 0;
}


bool USkillsComponent::CanUnlockSkill(USkillTree* SkillTree, FName SkillId, FText& OutFailureReason) const
{
	OutFailureReason = FText::GetEmpty();
	if (!SkillTree || !SkillTrees.Contains(SkillTree) || SkillId.IsNone())
	{
		OutFailureReason = FText::FromString(TEXT("The skill tree or skill identifier is not available to this character."));
		return false;
	}

	USkill* Skill = SkillTree->FindSkillById(SkillId);
	if (!Skill || !SkillTree->GetSkills().Contains(Skill))
	{
		OutFailureReason = FText::FromString(TEXT("The requested skill does not exist in this tree."));
		return false;
	}

	int32 MatchingIds = 0;
	for (const USkill* Candidate : SkillTree->GetSkills())
	{
		MatchingIds += Candidate && Candidate->SkillId == SkillId ? 1 : 0;
	}
	if (MatchingIds != 1)
	{
		OutFailureReason = FText::FromString(TEXT("Skill identifiers must be unique within a tree."));
		return false;
	}

	const int32 CurrentLevel = GetSkillLevel(SkillTree, SkillId);
	const int32 MaximumLevel = FMath::Max(Skill->MaximumLevel, 1);
	if (CurrentLevel >= MaximumLevel)
	{
		OutFailureReason = FText::FromString(TEXT("This skill has already reached its maximum level."));
		return false;
	}
	if (!Skill->CanUnlockAtLevel(CurrentLevel + 1))
	{
		OutFailureReason = FText::FromString(TEXT("The skill cannot be unlocked at the requested level."));
		return false;
	}

	return EvaluateRequirements(SkillTree, Skill, CurrentLevel + 1, OutFailureReason);
}


bool USkillsComponent::RequestUnlockSkill(USkillTree* SkillTree, FName SkillId)
{
	AActor* Owner = GetOwner();
	if (!Owner || !SkillTree || SkillId.IsNone())
	{
		return false;
	}

	if (Owner->HasAuthority())
	{
		return TryUnlockSkillAuthority(SkillTree, SkillId);
	}

	if (Owner->GetLocalRole() != ROLE_AutonomousProxy || !GetIsReplicated())
	{
		return false;
	}

	ServerRequestUnlockSkill(SkillTree, SkillId);
	return true;
}


bool USkillsComponent::SaveToArchive(FSkillSaveArchive& OutArchive) const
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}

	FSkillSaveArchive NewArchive;
	TSet<const USkillTree*> RegisteredTrees;
	for (const USkillTree* SkillTree : SkillTrees)
	{
		if (!IsValid(SkillTree) || RegisteredTrees.Contains(SkillTree))
		{
			return false;
		}
		RegisteredTrees.Add(SkillTree);
		NewArchive.RegisteredSkillTrees.Add(TSoftObjectPtr<USkillTree>(const_cast<USkillTree*>(SkillTree)));
	}

	TMap<const USkillTree*, TSet<FName>> SavedSkillIds;
	for (const FSkillProgressionEntry& Entry : Progression)
	{
		const USkillTree* SkillTree = Entry.SkillTree;
		if (!IsValid(SkillTree) || !RegisteredTrees.Contains(SkillTree) || Entry.SkillId.IsNone() || Entry.Level <= 0)
		{
			return false;
		}

		USkill* Skill = SkillTree->FindSkillById(Entry.SkillId);
		int32 MatchingIds = 0;
		for (const USkill* Candidate : SkillTree->GetSkills())
		{
			MatchingIds += Candidate && Candidate->SkillId == Entry.SkillId ? 1 : 0;
		}
		if (!Skill || !SkillTree->GetSkills().Contains(Skill) || MatchingIds != 1
			|| Entry.Level > FMath::Max(Skill->MaximumLevel, 1) || SavedSkillIds.FindOrAdd(SkillTree).Contains(Entry.SkillId))
		{
			return false;
		}
		SavedSkillIds.FindOrAdd(SkillTree).Add(Entry.SkillId);

		FSkillProgressionSaveEntry& SavedEntry = NewArchive.Progression.AddDefaulted_GetRef();
		SavedEntry.SkillTree = TSoftObjectPtr<USkillTree>(const_cast<USkillTree*>(SkillTree));
		SavedEntry.SkillId = Entry.SkillId;
		SavedEntry.Level = Entry.Level;
	}

	OutArchive = MoveTemp(NewArchive);
	return true;
}


bool USkillsComponent::LoadFromArchive(const FSkillSaveArchive& Archive)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}

	TArray<USkillTree*> NewSkillTrees;
	for (const TSoftObjectPtr<USkillTree>& SkillTreeReference : Archive.RegisteredSkillTrees)
	{
		USkillTree* SkillTree = SkillTreeReference.LoadSynchronous();
		if (!IsValid(SkillTree) || NewSkillTrees.Contains(SkillTree))
		{
			return false;
		}
		NewSkillTrees.Add(SkillTree);
	}

	TArray<FSkillProgressionEntry> NewProgression;
	TMap<USkillTree*, TSet<FName>> SeenSkillIds;
	for (const FSkillProgressionSaveEntry& SavedEntry : Archive.Progression)
	{
		USkillTree* SkillTree = SavedEntry.SkillTree.LoadSynchronous();
		if (!IsValid(SkillTree) || !NewSkillTrees.Contains(SkillTree) || SavedEntry.SkillId.IsNone() || SavedEntry.Level <= 0)
		{
			return false;
		}

		USkill* Skill = SkillTree->FindSkillById(SavedEntry.SkillId);
		int32 MatchingIds = 0;
		for (const USkill* Candidate : SkillTree->GetSkills())
		{
			MatchingIds += Candidate && Candidate->SkillId == SavedEntry.SkillId ? 1 : 0;
		}
		TSet<FName>& SkillIds = SeenSkillIds.FindOrAdd(SkillTree);
		if (!Skill || !SkillTree->GetSkills().Contains(Skill) || MatchingIds != 1
			|| SavedEntry.Level > FMath::Max(Skill->MaximumLevel, 1) || SkillIds.Contains(SavedEntry.SkillId))
		{
			return false;
		}
		SkillIds.Add(SavedEntry.SkillId);

		FSkillProgressionEntry& Entry = NewProgression.AddDefaulted_GetRef();
		Entry.SkillTree = SkillTree;
		Entry.SkillId = SavedEntry.SkillId;
		Entry.Level = SavedEntry.Level;
	}

	const TArray<FSkillProgressionEntry> PreviousProgression = Progression;
	SkillTrees = MoveTemp(NewSkillTrees);
	Progression = MoveTemp(NewProgression);
	Owner->ForceNetUpdate();

	for (const FSkillProgressionEntry& PreviousEntry : PreviousProgression)
	{
		if (!Progression.ContainsByPredicate([&PreviousEntry](const FSkillProgressionEntry& Entry)
		{
			return Entry.SkillTree == PreviousEntry.SkillTree && Entry.SkillId == PreviousEntry.SkillId;
		}))
		{
			FSkillProgressionEntry RemovedEntry = PreviousEntry;
			RemovedEntry.Level = 0;
			OnSkillProgressionChanged.Broadcast(RemovedEntry);
		}
	}
	for (const FSkillProgressionEntry& Entry : Progression)
	{
		OnSkillProgressionChanged.Broadcast(Entry);
	}

	return true;
}


void USkillsComponent::ServerRequestUnlockSkill_Implementation(USkillTree* SkillTree, FName SkillId)
{
	TryUnlockSkillAuthority(SkillTree, SkillId);
}


bool USkillsComponent::EvaluateRequirements(USkillTree* SkillTree, USkill* Skill, int32 RequestedLevel, FText& OutFailureReason) const
{
	const AActor* Owner = GetOwner();
	FSkillRequirementContext Context;
	Context.SkillsComponent = const_cast<USkillsComponent*>(this);
	Context.Owner = const_cast<AActor*>(Owner);
	Context.SkillTree = SkillTree;
	Context.Skill = Skill;
	Context.RequestedLevel = RequestedLevel;

	for (const FInstancedStruct& RequirementInstance : Skill->Requirements)
	{
		const FSkillRequirement* Requirement = RequirementInstance.GetPtr<FSkillRequirement>();
		if (!Requirement || !Requirement->Evaluate(Context, OutFailureReason))
		{
			if (OutFailureReason.IsEmpty())
			{
				OutFailureReason = FText::FromString(TEXT("A skill requirement is invalid or was not met."));
			}
			return false;
		}
	}
	return true;
}


bool USkillsComponent::TryUnlockSkillAuthority(USkillTree* SkillTree, FName SkillId)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return false;
	}

	FText FailureReason;
	if (!CanUnlockSkill(SkillTree, SkillId, FailureReason))
	{
		return false;
	}

	const int32 NewLevel = GetSkillLevel(SkillTree, SkillId) + 1;
	FSkillProgressionEntry* ExistingEntry = Progression.FindByPredicate([SkillTree, SkillId](const FSkillProgressionEntry& Entry)
	{
		return Entry.SkillTree == SkillTree && Entry.SkillId == SkillId;
	});

	if (ExistingEntry)
	{
		ExistingEntry->Level = NewLevel;
	}
	else
	{
		FSkillProgressionEntry& NewEntry = Progression.AddDefaulted_GetRef();
		NewEntry.SkillTree = SkillTree;
		NewEntry.SkillId = SkillId;
		NewEntry.Level = NewLevel;
		ExistingEntry = &NewEntry;
	}

	Owner->ForceNetUpdate();
	OnSkillProgressionChanged.Broadcast(*ExistingEntry);
	return true;
}


void USkillsComponent::OnRep_Progression()
{
	for (const FSkillProgressionEntry& Entry : Progression)
	{
		OnSkillProgressionChanged.Broadcast(Entry);
	}
}


void USkillsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(USkillsComponent, SkillTrees);
	DOREPLIFETIME(USkillsComponent, Progression);
}