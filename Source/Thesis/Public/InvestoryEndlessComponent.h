#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InvestoryEndlessComponent.generated.h"

/** Economic conditions rotate without endlessly increasing difficulty numbers. */
UENUM(BlueprintType)
enum class EInvestoryEndlessEconomyPhase : uint8
{
    Stable UMETA(DisplayName="Stable"),
    RisingCosts UMETA(DisplayName="Rising Costs"),
    Slowdown UMETA(DisplayName="Slowdown"),
    Recovery UMETA(DisplayName="Recovery")
};

/** One completed circuit of the 32-tile board. It is NOT a game-over result. */
USTRUCT(BlueprintType)
struct FInvestoryEndlessLapReport
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") bool bNewLap = false;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 CompletedLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 MilestoneTier = 1;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") FName MilestoneId = NAME_None;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") FText MilestoneTitle;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") FText MilestoneObjective;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") bool bMilestonePassed = false;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") bool bRecoverySuggested = false;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") FText Consequence;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float CashBeforeIncome = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float PortfolioValue = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float NetWorth = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float LapIncomeGranted = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 Happiness = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 Knowledge = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 KnowledgeGainedThisLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 OrdersExecutedThisLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 UnpaidExpensesThisLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 ScamAnswersThisLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") int32 ExamAnswersThisLap = 0;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float FinancialScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float KnowledgeScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float WellbeingScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float InvestmentScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float RoundScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") float RollingThreeRoundScore = 0.0f;
    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless") FString RoundGrade = TEXT("F");
};

/** Read-only cumulative report. No replay of a prior lap's reward/penalty. */
USTRUCT(BlueprintType)
struct FInvestoryEndlessFinalReport
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) int32 TotalLaps = 0;
    UPROPERTY(BlueprintReadOnly) int32 MilestonesCleared = 0;
    UPROPERTY(BlueprintReadOnly) float AverageScore = 0.f;
    UPROPERTY(BlueprintReadOnly) float BestScore = 0.f;
    UPROPERTY(BlueprintReadOnly) float LastThreeAverage = 0.f;
    UPROPERTY(BlueprintReadOnly) float CurrentCash = 0.f;
    UPROPERTY(BlueprintReadOnly) float CurrentPortfolioValue = 0.f;
    UPROPERTY(BlueprintReadOnly) float CurrentNetWorth = 0.f;
    UPROPERTY(BlueprintReadOnly) FString CumulativeGrade = TEXT("F");
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInvestoryEndlessLapCompleted, FInvestoryEndlessLapReport, Report);

/**
 * Endless progression (separate from the thesis's terminal/final evaluation).
 * BP_TopDownCharacter MUST call CompleteBoardLap exactly when crossing START;
 * C++ cannot remove the old 4-lap branch embedded in Blueprint assets.
 */
UCLASS(ClassGroup=(Investory), meta=(BlueprintSpawnableComponent))
class THESIS_API UInvestoryEndlessComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UInvestoryEndlessComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Economy", meta=(ClampMin="0.0"))
    float IncomePerCompletedLap = 1000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Rewards", meta=(ClampMin="0.0"))
    float LivingExpenseDiscountAmount = 200.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Setback", meta=(ClampMin="0"))
    int32 SetbackRollCount = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Setback", meta=(ClampMin="0"))
    int32 ExtraHappinessPerSetbackRoll = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Setback", meta=(ClampMin="0", ClampMax="100"))
    int32 MinimumHappinessForSetback = 35;

    /** Persist the lap CSV after each completed circuit, even when the player keeps playing. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Log")
    bool bAutoExportLapReports = true;

    UPROPERTY(BlueprintAssignable, Category="Investory|Endless")
    FOnInvestoryEndlessLapCompleted OnEndlessLapCompleted;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Endless")
    TArray<FInvestoryEndlessLapReport> LapHistory;

    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    void ResetEndlessRun();

    /** Idempotent by completed-lap number. Uses CURRENT status and EvaluationComponent counters. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    FInvestoryEndlessLapReport CompleteBoardLap(int32 CompletedLaps, float PortfolioMarketValue);

    /** Called when player presses "Retire" on the per-lap report. Never triggers at lap 4 automatically. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    bool TryRetireAfterLap(FInvestoryEndlessFinalReport& OutReport);

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    FInvestoryEndlessFinalReport GetCumulativeReport() const;

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    bool IsRetired() const { return bRetired; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    bool IsAtLapBoundary() const { return bAtLapBoundary; }

    /** Called when the next successful dice roll begins. */
    void MarkContinuingAfterLap() { bAtLapBoundary = false; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    int32 GetLastCompletedLap() const { return LastCompletedLap; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    int32 GetCurrentMilestoneTier() const { return CurrentMilestoneTier; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    bool IsRecoveryMissionPending() const { return bRecoveryMissionPending; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    FText GetNextMilestoneDescription() const;

    /** Phase of the NEXT playable lap. Repeats every 8 laps, no unbounded scaling. */
    UFUNCTION(BlueprintPure, Category="Investory|Endless|Economy")
    EInvestoryEndlessEconomyPhase GetCurrentEconomyPhase() const;

    UFUNCTION(BlueprintPure, Category="Investory|Endless|Economy")
    FText GetCurrentEconomyPhaseDescription() const;

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    int32 GetFreeRestCredits() const { return FreeRestCredits; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    bool HasLivingExpenseDiscount() const { return bHasLivingExpenseDiscount; }

    UFUNCTION(BlueprintPure, Category="Investory|Endless")
    float PeekLivingExpenseDiscount() const { return bHasLivingExpenseDiscount ? FMath::Max(0.0f, LivingExpenseDiscountAmount) : 0.0f; }

    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    float ConsumeLivingExpenseDiscount();

    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    bool ConsumeFreeRestCredit();

    /** Only call once when a dice roll successfully starts (not when Burnout blocks it). */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    int32 ConsumeSetbackOnSuccessfulRoll(int32 CurrentHappiness);

    /** Optional manual export, separate from the existing session CSV files. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless|Log")
    bool ExportLapReportsCsv(FString& OutPath) const;

private:
    friend class AInvestoryCharacterBase; // Explicit run SaveGame snapshot/restore.

    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") bool bRetired = false;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") bool bAtLapBoundary = false;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 LastCompletedLap = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 CurrentMilestoneTier = 1;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 MilestonesCleared = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") bool bRecoveryMissionPending = false;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 FreeRestCredits = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") bool bHasLivingExpenseDiscount = false;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 RemainingSetbackRolls = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") float PreviousNetWorth = 20000.0f;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousKnowledge = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousOrdersExecuted = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousPortfolioViews = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousUnpaidExpenses = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousForcedBurnouts = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousScamAnswered = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousScamGood = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousScamBest = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") int32 PreviousExamAnswered = 0;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") float PreviousExamPoints = 0.0f;
    UPROPERTY(VisibleAnywhere, Category="Investory|Endless") float PreviousExamMaxPoints = 0.0f;

    void GetMilestone(int32 Tier, FName& OutId, FText& OutTitle, FText& OutObjective) const;
    FString GradeForScore(float Score) const;
};
