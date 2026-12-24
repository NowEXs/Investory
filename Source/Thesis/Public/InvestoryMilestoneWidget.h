#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InvestoryMilestoneWidget.generated.h"

class UInvestoryEndlessComponent;
class UInvestoryAchievementComponent;
class UVerticalBox;
class UTextBlock;
class UButton;
class UProgressBar;
class UFont;

/**
 * In-game Milestone / Achievement collection, built in C++ UMG at runtime.
 * Does not replace or modify the existing WBP_Objective .uasset.
 * Open through AInvestoryCharacterBase::ToggleMilestonePanel (BlueprintCallable).
 */
UCLASS()
class THESIS_API UInvestoryMilestoneWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UInvestoryMilestoneWidget(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category="Investory|UI")
    void SetInvestorySources(UInvestoryEndlessComponent* InEndless, UInvestoryAchievementComponent* InAchievements);

    UFUNCTION(BlueprintCallable, Category="Investory|UI")
    void RefreshEntries();

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeDestruct() override;

private:
    UPROPERTY(Transient) TObjectPtr<UFont> UIFont;
    UPROPERTY(Transient) TObjectPtr<UInvestoryEndlessComponent> Endless;
    UPROPERTY(Transient) TObjectPtr<UInvestoryAchievementComponent> Achievements;
    UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderCount;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderSubtitle;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> MilestoneTabLabel;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> AchievementTabLabel;
    UPROPERTY(Transient) TObjectPtr<UButton> MilestoneTabButton;
    UPROPERTY(Transient) TObjectPtr<UButton> AchievementTabButton;
    UPROPERTY(Transient) TObjectPtr<UProgressBar> TotalProgress;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> Toast;
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PageLabel;
    UPROPERTY(Transient) TObjectPtr<UProgressBar> PageTrack;
    int32 PageIndex = 0;
    int32 PageCount = 1;
    UFUNCTION() void PreviousPage();
    UFUNCTION() void NextPage();
    bool bAchievementsTab = false;
    float RefreshTimer = 0.f;
    FString LastRowsKey;

    UFUNCTION() void ShowMilestones();
    UFUNCTION() void ShowAchievements();
    UFUNCTION() void ClosePanel();
    UFUNCTION() void OnMilestoneUnlocked(FName MilestoneId, FName RewardId);
    UFUNCTION() void OnAchievementUnlocked(FName AchievementId);
};
