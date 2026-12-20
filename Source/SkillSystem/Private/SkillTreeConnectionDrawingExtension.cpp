// Copyright Moonlit Night Studios Ltd. All Rights Reserved.

#include "SkillTreeConnectionDrawingExtension.h"
#include "SkillTree.h"
#include "Skill.h"
#include "Rendering/DrawElements.h"

namespace
{
	bool FindRectangleBoundaryPoint(const FSlateRect& Bounds, const FVector2f& TowardPoint, FVector2f& OutPoint)
	{
		if (!Bounds.IsValid() || Bounds.GetSize2f().X <= UE_SMALL_NUMBER || Bounds.GetSize2f().Y <= UE_SMALL_NUMBER)
		{
			return false;
		}

		const FVector2f Center = Bounds.GetCenter2f();
		const FVector2f Direction = TowardPoint - Center;
		if (Direction.IsNearlyZero())
		{
			return false;
		}

		const FVector2f HalfSize = Bounds.GetSize2f() * 0.5f;
		float DistanceScale = TNumericLimits<float>::Max();
		if (!FMath::IsNearlyZero(Direction.X))
		{
			DistanceScale = FMath::Min(DistanceScale, HalfSize.X / FMath::Abs(Direction.X));
		}
		if (!FMath::IsNearlyZero(Direction.Y))
		{
			DistanceScale = FMath::Min(DistanceScale, HalfSize.Y / FMath::Abs(Direction.Y));
		}
		if (!FMath::IsFinite(DistanceScale))
		{
			return false;
		}

		OutPoint = Center + Direction * DistanceScale;
		return true;
	}

#if WITH_EDITOR
	bool IsPointInsideRectangle(const FSlateRect& Bounds, const FVector2f& Point)
	{
		return Bounds.IsValid()
			&& Point.X >= Bounds.Left && Point.X <= Bounds.Right
			&& Point.Y >= Bounds.Top && Point.Y <= Bounds.Bottom;
	}
#endif

	bool GetConnectionEndpoints(const FSkillTreeConnectionData& Connection, FVector2f& OutStart, FVector2f& OutEnd)
	{
		OutStart = Connection.Start;
		OutEnd = Connection.End;

#if WITH_EDITOR
		if (Connection.bPreview)
		{
			if (Connection.bPreviewFromOutput && Connection.StartBounds.IsSet() && Connection.StartBounds->IsValid())
			{
				if (!IsPointInsideRectangle(*Connection.StartBounds, Connection.End))
				{
					FindRectangleBoundaryPoint(*Connection.StartBounds, Connection.End, OutStart);
				}
			}
			else if (!Connection.bPreviewFromOutput && Connection.EndBounds.IsSet() && Connection.EndBounds->IsValid())
			{
				if (!IsPointInsideRectangle(*Connection.EndBounds, Connection.Start))
				{
					FindRectangleBoundaryPoint(*Connection.EndBounds, Connection.Start, OutEnd);
				}
			}
			return true;
		}
#endif

		if (!Connection.StartBounds.IsSet() || !Connection.EndBounds.IsSet()
			|| !Connection.StartBounds->IsValid() || !Connection.EndBounds->IsValid())
		{
			return true;
		}

		const FVector2f StartCenter = Connection.StartBounds->GetCenter2f();
		const FVector2f EndCenter = Connection.EndBounds->GetCenter2f();
		const FVector2f Direction = EndCenter - StartCenter;
		if (Direction.IsNearlyZero()
			|| !FindRectangleBoundaryPoint(*Connection.StartBounds, EndCenter, OutStart)
			|| !FindRectangleBoundaryPoint(*Connection.EndBounds, StartCenter, OutEnd))
		{
			return false;
		}

		return FVector2f::DotProduct(OutEnd - OutStart, Direction) > UE_SMALL_NUMBER;
	}
}

void USkillTreeConnectionDrawingExtension::Extend(const FSkillTreePaintContext& Context)
{
#if WITH_EDITOR
	if (Context.GraphConnections)
	{
		for (const FSkillTreeConnectionData& Connection : *Context.GraphConnections)
		{
			DrawConnection(Context, Connection);
		}
		return;
	}
#endif

	const USkillTree* Tree = Context.SkillTree;
	if (!Tree || !Tree->bHasCompiledData)
	{
		return;
	}

	const FVector2f RootCenter(Context.LocalSize.X * 0.5f, Context.LocalSize.Y);
	for (USkill* Skill : Tree->RootSkills)
	{
		if (Skill && Tree->Skills.Contains(Skill))
		{
			const FSlateRect* SkillBounds = Context.SkillNodeBounds ? Context.SkillNodeBounds->Find(Skill) : nullptr;
			const FSkillTreeConnectionData Connection(
				nullptr,
				Skill,
				RootCenter,
				RootCenter + Skill->NodeLocation,
				Context.RootNodeBounds,
				SkillBounds ? TOptional<FSlateRect>(*SkillBounds) : TOptional<FSlateRect>());
			DrawConnection(Context, Connection);
		}
	}

	for (USkill* Child : Tree->Skills)
	{
		if (!Child)
		{
			continue;
		}

		for (USkill* Parent : Child->Parents)
		{
			if (Parent && Parent != Child && Tree->Skills.Contains(Parent))
			{
				const FSlateRect* ParentBounds = Context.SkillNodeBounds ? Context.SkillNodeBounds->Find(Parent) : nullptr;
				const FSlateRect* ChildBounds = Context.SkillNodeBounds ? Context.SkillNodeBounds->Find(Child) : nullptr;
				const FSkillTreeConnectionData Connection(
					Parent,
					Child,
					RootCenter + Parent->NodeLocation,
					RootCenter + Child->NodeLocation,
					ParentBounds ? TOptional<FSlateRect>(*ParentBounds) : TOptional<FSlateRect>(),
					ChildBounds ? TOptional<FSlateRect>(*ChildBounds) : TOptional<FSlateRect>());
				DrawConnection(Context, Connection);
			}
		}
	}
}

void USkillTreeConnectionDrawingExtension::DrawConnection(const FSkillTreePaintContext& Context, const FSkillTreeConnectionData& Connection) const
{
	const float ZoomFactor = FMath::Max(0.f, Context.ZoomFactor);
	FVector2f Start;
	FVector2f End;
	if (!GetConnectionEndpoints(Connection, Start, End))
	{
		return;
	}

	Start += StartOffset * ZoomFactor;
	End += EndOffset * ZoomFactor;
	if ((End - Start).IsNearlyZero())
	{
		return;
	}

	FSlateDrawElement::MakeLines(
		Context.DrawElements,
		Context.LayerId,
		Context.PaintGeometry,
		TArray<FVector2f>{Start, End},
		ESlateDrawEffect::None,
		ConnectionColor,
		true,
		FMath::Max(0.f, ConnectionThickness) * ZoomFactor);
}
