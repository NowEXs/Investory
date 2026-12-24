#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryInvestmentComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryLearningComponent.h"
#include "InvestoryRunSaveGame.generated.h"

/** Versioned save of a COMPLETED lap. Save only at an idle, resolved lap boundary. */
UCLASS()
class THESIS_API UInvestoryRunSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 5;
    UPROPERTY() int32 BoardIndex = 0;
    UPROPERTY() int32 RollCount = 0;
    UPROPERTY() float Money = 20000.f;
    UPROPERTY() int32 Happiness = 50;
    UPROPERTY() int32 Knowledge = 10;
    UPROPERTY() int32 KnowledgeGainedThisLap = 0;
    UPROPERTY() TMap<FName, FInvestoryStockPosition> Positions;
    UPROPERTY() TMap<FName, FInvestoryPendingOrder> PendingOrders;
    UPROPERTY() TMap<FName, float> LastKnownPrices;
    UPROPERTY() TMap<FName, float> PriceAnchors;
    UPROPERTY() float ReservedCash = 0.f;

    UPROPERTY() int32 TurnNumber = 0;
    UPROPERTY() int32 MovesSinceMarket = 0;

    UPROPERTY() int32 LastCompletedLap = 0;
    UPROPERTY() int32 MilestoneTier = 1;
    UPROPERTY() TArray<FName> CompletedMilestoneIds; // V4 compatibility: unique IDs completed at least once
    UPROPERTY() TMap<FName, int32> MilestoneCompletionCounts; // V5: repeatable per-goal levels
    UPROPERTY() TMap<FName, int32> MilestoneLastRewardRoll; // V5: per-roll payout guard
    UPROPERTY() int32 MilestonesCleared = 0;
    UPROPERTY() bool bRecoveryPending = false;
    UPROPERTY() int32 FreeRestCredits = 0;
    UPROPERTY() bool bHasLivingExpenseDiscount = false;
    UPROPERTY() int32 LivingExpenseDiscountCredits = 0;
    UPROPERTY() int32 RemainingSetbackRolls = 0; // Compatibility with pre-no-penalty saves.
    UPROPERTY() int32 ConsecutiveMilestoneFailures = 0;
    UPROPERTY() int32 FreeRestExpiryLap = 0;
    UPROPERTY() int32 LivingDiscountExpiryLap = 0;
    UPROPERTY() bool bHasDeepNewsAnalysisUnlock = false;
    UPROPERTY() int32 MilestoneStartKnowledge = 10;
    UPROPERTY() int32 MilestoneStartBuyExecuted = 0;
    UPROPERTY() int32 MilestoneStartSellExecuted = 0;
    UPROPERTY() int32 MilestoneStartPortfolioViews = 0;
    UPROPERTY() int32 LiquidityGoodLaps = 0;
    UPROPERTY() bool bLiquidityPaidAtLeastOnce = false;
    UPROPERTY() TMap<FName, bool> AnalysisPracticeAnswers;
    UPROPERTY() TArray<FInvestoryAnalysisPracticeRecord> AnalysisPracticeHistory;
    UPROPERTY() int32 AnalysisPracticeCorrect = 0;
    UPROPERTY() int32 MilestoneStartAnalysisAttempts = 0;
    UPROPERTY() int32 MilestoneStartAnalysisCorrect = 0;
    UPROPERTY() int32 PreviousLivingExpensesPaid = 0;
    UPROPERTY() int32 PreviousAnalysisAttempts = 0;
    UPROPERTY() int32 PreviousAnalysisCorrect = 0;
    UPROPERTY() bool bRetired = false;
    UPROPERTY() float PreviousNetWorth = 20000.f;
    UPROPERTY() int32 PreviousKnowledge = 0;
    UPROPERTY() int32 PreviousOrdersExecuted = 0;
    UPROPERTY() int32 PreviousPortfolioViews = 0;
    UPROPERTY() int32 PreviousUnpaidExpenses = 0;
    UPROPERTY() int32 PreviousForcedBurnouts = 0;
    UPROPERTY() int32 PreviousScamAnswered = 0;
    UPROPERTY() int32 PreviousScamGood = 0;
    UPROPERTY() int32 PreviousScamBest = 0;
    UPROPERTY() int32 PreviousExamAnswered = 0;
    UPROPERTY() float PreviousExamPoints = 0.f;
    UPROPERTY() float PreviousExamMaxPoints = 0.f;
    UPROPERTY() TArray<FInvestoryEndlessLapReport> LapHistory;

    UPROPERTY() FInvestoryPlayerProgress Progress;
    UPROPERTY() TArray<FInvestoryExperienceLogEntry> ExperienceLog;
    UPROPERTY() TArray<FInvestoryScamRecord> ScamLog;
    UPROPERTY() TArray<FInvestoryLearningExposureRecord> LearningExposureLog;
    UPROPERTY() TArray<FInvestoryKnowledgeExamRecord> KnowledgeExamLog;
    UPROPERTY() TArray<FInvestoryInvestmentRecord> InvestmentLog;
    UPROPERTY() TArray<FInvestoryStatusSnapshot> StatusHistory;
    UPROPERTY() int32 EvaluationSequenceCounter = 0;
    UPROPERTY() int32 LastNewsTurn = -1;
    UPROPERTY() bool bSessionStarted = false;
    UPROPERTY() TMap<FName, FInvestoryPendingOrder> PendingSubmissionCache;
    UPROPERTY() TArray<FName> ExposedConceptIds;

    UPROPERTY() TArray<EInvestoryLearningConcept> ExposedConcepts;
    UPROPERTY() TArray<FName> ActiveQuestionRows;
    UPROPERTY() int32 CurrentExamIndex = 0;
    UPROPERTY() int32 CurrentExamKnowledge = 0;
    UPROPERTY() int32 ExamCorrectAnswers = 0;
    UPROPERTY() float ExamPointsEarned = 0.f;
    UPROPERTY() float ExamMaxPoints = 0.f;
    UPROPERTY() bool bExamActive = false;
    UPROPERTY() bool bExamFinished = false;
    UPROPERTY() bool bExamRewardClaimed = false;
    UPROPERTY() TMap<FName, FInvestoryPendingOrder> PendingForLearning;
};
