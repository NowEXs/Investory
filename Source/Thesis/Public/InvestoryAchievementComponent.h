#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/SaveGame.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryAchievementComponent.generated.h"

/** Display data suitable for an Achievement Collection widget. */
USTRUCT(BlueprintType)
struct FInvestoryAchievementView
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName Id = NAME_None;
    UPROPERTY(BlueprintReadOnly) FText Title;
    UPROPERTY(BlueprintReadOnly) FText Requirement;
    UPROPERTY(BlueprintReadOnly) FName Category = NAME_None;
    UPROPERTY(BlueprintReadOnly) bool bUnlocked = false;
    UPROPERTY(BlueprintReadOnly) int32 Progress = 0;
    UPROPERTY(BlueprintReadOnly) int32 Target = 1;
};

/** One cursor per unique session prevents loading old run saves to farm profile progress. */
USTRUCT()
struct FInvestoryAchievementRunCursor
{
    GENERATED_BODY()
    UPROPERTY() int32 LastLap = 0;
    UPROPERTY() int32 LivingExpensesPaid = 0;
    UPROPERTY() int32 LivingExpensesUnpaid = 0;
    UPROPERTY() int32 ExamCorrect = 0;
    UPROPERTY() int32 ScamBest = 0;
    UPROPERTY() int32 MilestonesCleared = 0;
    UPROPERTY() int32 AnalysisCorrect = 0;
    UPROPERTY() bool bEverUnpaid = false;
    UPROPERTY() int32 RecoveryPaidLapStreak = 0;
};

/** V1 profiles contained unlocked IDs only. V2 preserves them and adds durable counters. */
UCLASS()
class THESIS_API UInvestoryProfileSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 2;
    UPROPERTY() TArray<FName> UnlockedAchievementIds;
    UPROPERTY() TMap<FString, FInvestoryAchievementRunCursor> SessionCursors;
    UPROPERTY() int32 TotalExpensesPaid = 0;
    UPROPERTY() int32 TotalExamCorrect = 0;
    UPROPERTY() int32 TotalScamBest = 0;
    UPROPERTY() int32 TotalMilestonesCleared = 0;
    UPROPERTY() int32 TotalAnalysisCorrect = 0;
    UPROPERTY() int32 TotalBalancedLaps = 0;
    UPROPERTY() int32 HighestSessionLap = 0;
    UPROPERTY() int32 BestRecoveryPaidLapStreak = 0;
    UPROPERTY() TArray<FName> UniqueBoughtStocks;
    UPROPERTY() TArray<FName> SeenInvestmentConcepts;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInvestoryAchievementUnlocked, FName, AchievementId);

/** Offline achievements persist across sessions; milestone rewards stay per-run. */
UCLASS(ClassGroup=(Investory), meta=(BlueprintSpawnableComponent))
class THESIS_API UInvestoryAchievementComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UInvestoryAchievementComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Achievements|Save")
    FString ProfileSlot = TEXT("Investory_Profile_0");
    UPROPERTY(BlueprintAssignable, Category="Investory|Achievements")
    FOnInvestoryAchievementUnlocked OnAchievementUnlocked;

    UFUNCTION(BlueprintCallable, Category="Investory|Achievements") bool LoadPermanentAchievements();
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements") bool SavePermanentAchievements() const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") bool HasAchievement(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") TArray<FInvestoryAchievementView> GetAchievementCatalog() const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") TArray<FName> GetUnlockedAchievementIds() const { return UnlockedAchievementIds; }

    /** Call for each newly completed lap. Never call from a repeated widget Construct event. */
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements")
    void EvaluateCompletedLap(const FInvestoryEndlessLapReport& Report, const FInvestoryPlayerProgress& Progress);
    /** Update permanent MilestoneMaster progress when a concurrent goal unlocks, before any completed lap. */
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements")
    void EvaluateLiveMilestoneProgress(const FInvestoryPlayerProgress& Progress, int32 MilestonesClearedThisRun);


protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY() TArray<FName> UnlockedAchievementIds;
    UPROPERTY() TMap<FString, FInvestoryAchievementRunCursor> SessionCursors;
    UPROPERTY() int32 TotalExpensesPaid = 0;
    UPROPERTY() int32 TotalExamCorrect = 0;
    UPROPERTY() int32 TotalScamBest = 0;
    UPROPERTY() int32 TotalMilestonesCleared = 0;
    UPROPERTY() int32 TotalAnalysisCorrect = 0;
    UPROPERTY() int32 TotalBalancedLaps = 0;
    UPROPERTY() int32 HighestSessionLap = 0;
    UPROPERTY() int32 BestRecoveryPaidLapStreak = 0;
    UPROPERTY() TArray<FName> UniqueBoughtStocks;
    UPROPERTY() TArray<FName> SeenInvestmentConcepts;
    bool UnlockOnce(FName Id);
};
