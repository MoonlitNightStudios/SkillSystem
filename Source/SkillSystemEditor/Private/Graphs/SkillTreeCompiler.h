// Copyright Moonlit Night Studios Ltd. All rights reserved.

#pragma once

#include "CoreMinimal.h"

class USkillTree;
class USkillTreeGraph;
class UEdGraphPin;


/**
 * Editor-side skill tree graph compiler.
 * The graph is the authoring source of truth; Compile writes runtime connection data
 * (RootSkills, Parents, Children, NodeLocation and stable SkillIds) into the asset.
 */
class SKILLSYSTEMEDITOR_API FSkillTreeCompiler
{
public:

	/** Returns a valid authoring graph for the tree, rebuilding it from compiled data when missing/invalid. */
	static USkillTreeGraph* EnsureGraph(USkillTree* Tree);

	/** Compiles the graph into the runtime data on the skill tree asset. */
	static bool Compile(USkillTree* Tree);

	/** Returns true when connecting OutputPin -> InputPin keeps the skill graph acyclic. */
	static bool IsConnectionAllowed(const UEdGraphPin* OutputPin, const UEdGraphPin* InputPin, FText& OutReason);
};
