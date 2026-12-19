// Holds the current quest line (title + objective + optional objective location) for the HUD.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EdenQuestLineSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEdenQuestChanged);

UCLASS()
class EDENTHREADANDASH_API UEdenQuestLineSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Eden|Quest")
	void SetQuest(const FText& Title, const FText& Objective);

	UFUNCTION(BlueprintCallable, Category = "Eden|Quest")
	void SetObjectiveLocation(const FVector& WorldCm);

	UFUNCTION(BlueprintCallable, Category = "Eden|Quest")
	void ClearObjectiveLocation();

	UFUNCTION(BlueprintCallable, Category = "Eden|Quest")
	void ClearQuest();

	UFUNCTION(BlueprintPure, Category = "Eden|Quest")
	FText GetTitle() const { return Title; }

	UFUNCTION(BlueprintPure, Category = "Eden|Quest")
	FText GetObjective() const { return Objective; }

	UFUNCTION(BlueprintPure, Category = "Eden|Quest")
	bool HasQuest() const { return !Title.IsEmpty() || !Objective.IsEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Eden|Quest")
	bool GetObjectiveLocation(FVector& OutWorldCm) const { OutWorldCm = ObjectiveLocation; return bHasObjectiveLocation; }

	UPROPERTY(BlueprintAssignable, Category = "Eden|Quest")
	FOnEdenQuestChanged OnQuestChanged;

private:
	FText Title;
	FText Objective;
	FVector ObjectiveLocation = FVector::ZeroVector;
	bool bHasObjectiveLocation = false;
};
