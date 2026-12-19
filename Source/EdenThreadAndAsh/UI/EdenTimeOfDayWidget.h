// Small round sun / moon badge LEFT of the minimap (top-aligned with it), so it never touches the location text (UEdenLocationWidget) or the
// quest line, which sit below the minimap. Built in C++ from plain UImage discs (no texture / WBP assets). Created by UEdenTimeOfDaySubsystem
// (not by AEdenHUD), so no HUD file has to change. Position / size: Project Settings > Game > Eden Time of Day > Icon.
// Day: warm sun disc with rays (orange and low near the horizon). Night: pale moon crescent. Back disc goes navy at night.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EdenTimeOfDayWidget.generated.h"

class UImage;
class UCanvasPanelSlot;
class UEdenTimeOfDaySubsystem;

UCLASS()
class EDENTHREADANDASH_API UEdenTimeOfDayWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void Refresh();

	UPROPERTY(Transient) TObjectPtr<UImage> Back;
	UPROPERTY(Transient) TObjectPtr<UImage> Body;
	UPROPERTY(Transient) TObjectPtr<UImage> Bite;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> Rays;
	UPROPERTY(Transient) TObjectPtr<UEdenTimeOfDaySubsystem> Sub;

	float IconSize = 44.f;
	float BodySize = 18.f;
	float Accum = 1.f;
};
