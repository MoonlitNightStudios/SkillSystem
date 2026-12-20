// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SaveSystem/SkillSaveArchive.h"
#include "SkillsComponent.generated.h"

class USkill;
class USkillTree;
class UGameplayAbility;


USTRUCT(BlueprintType)
struct SKILLSYSTEM_API FSkillProgressionEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Skill System")
	TObjectPtr<USkillTree> SkillTree = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Skill System")
	FName SkillId;

	UPROPERTY(BlueprintReadOnly, Category = "Skill System")
	int32 Level = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSkillProgressionChanged, FSkillProgressionEntry, Entry);


UCLASS(ClassGroup = (Skills), meta = (BlueprintSpawnableComponent))
class SKILLSYSTEM_API USkillsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USkillsComponent();

	UFUNCTION(BlueprintCallable, Category = "Skill System")
	void AddSkillTree(USkillTree* SkillTree);

	UFUNCTION(BlueprintCallable, Category = "Skill System")
	void AddSkillTrees(const TArray<USkillTree*>& InSkillTrees);

	UFUNCTION(BlueprintCallable, Category = "Skill System")
	void AddSkillTreeBySoftReference(TSoftObjectPtr<USkillTree> SkillTree);

	UFUNCTION(BlueprintCallable, Category = "Skill System")
	void AddSkillTreesBySoftReference(const TArray<TSoftObjectPtr<USkillTree>>& InSkillTrees);

	UFUNCTION(BlueprintPure, Category = "Skill System")
	const TArray<USkillTree*>& GetSkillTrees() const { return SkillTrees; }

	UFUNCTION(BlueprintPure, Category = "Skill System")
	USkill* FindSkillByAbilityClass(TSubclassOf<UGameplayAbility> AbilityClass) const;

	UFUNCTION(BlueprintPure, Category = "Skill System")
	int32 GetSkillLevel(const USkillTree* SkillTree, FName SkillId) const;

	UFUNCTION(BlueprintPure, Category = "Skill System")
	bool CanUnlockSkill(USkillTree* SkillTree, FName SkillId, FText& OutFailureReason) const;

	/** Requests the next rank. Clients submit a reliable server request; the server repeats all validation. */
	UFUNCTION(BlueprintCallable, Category = "Skill System")
	bool RequestUnlockSkill(USkillTree* SkillTree, FName SkillId);

	UFUNCTION(BlueprintCallable, Category = "Skill System|Save")
	bool SaveToArchive(FSkillSaveArchive& OutArchive) const;

	UFUNCTION(BlueprintCallable, Category = "Skill System|Save")
	bool LoadFromArchive(const FSkillSaveArchive& Archive);

	UPROPERTY(BlueprintAssignable, Category = "Skill System")
	FSkillProgressionChanged OnSkillProgressionChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UFUNCTION(Server, Reliable)
	void ServerRequestUnlockSkill(USkillTree* SkillTree, FName SkillId);

	UFUNCTION()
	void OnRep_Progression();

private:
	UPROPERTY(Replicated)
	TArray<USkillTree*> SkillTrees;

	UPROPERTY(ReplicatedUsing = OnRep_Progression)
	TArray<FSkillProgressionEntry> Progression;

	bool EvaluateRequirements(USkillTree* SkillTree, USkill* Skill, int32 RequestedLevel, FText& OutFailureReason) const;
	bool TryUnlockSkillAuthority(USkillTree* SkillTree, FName SkillId);
};