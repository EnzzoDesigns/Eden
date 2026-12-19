#include "UI/EdenQuestLineSubsystem.h"

void UEdenQuestLineSubsystem::SetQuest(const FText& InTitle, const FText& InObjective)
{
	Title = InTitle;
	Objective = InObjective;
	OnQuestChanged.Broadcast();
}

void UEdenQuestLineSubsystem::SetObjectiveLocation(const FVector& WorldCm)
{
	ObjectiveLocation = WorldCm;
	bHasObjectiveLocation = true;
	OnQuestChanged.Broadcast();
}

void UEdenQuestLineSubsystem::ClearObjectiveLocation()
{
	bHasObjectiveLocation = false;
	OnQuestChanged.Broadcast();
}

void UEdenQuestLineSubsystem::ClearQuest()
{
	Title = FText::GetEmpty();
	Objective = FText::GetEmpty();
	bHasObjectiveLocation = false;
	OnQuestChanged.Broadcast();
}
