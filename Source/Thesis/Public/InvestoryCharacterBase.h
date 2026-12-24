#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InvestoryTurnFlowComponent.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryLearningComponent.h"
#include "InvestoryCharacterBase.generated.h"

class UInvestoryStatusComponent;
class UInvestoryInvestmentComponent;
class UInvestoryAchievementComponent;
class UInvestoryMilestoneWidget;

USTRUCT(BlueprintType)
struct FInvestoryTurnResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    bool bCanRoll = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    bool bForcedThroughBurnout = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    bool bLivingExpenseDue = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    bool bLivingExpensePaid = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    bool bLivingExpenseUnpaid = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    int32 RollNumber = 0;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    int32 HappinessSpent = 0;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    float MoneySpent = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Turn")
    FText Message;
};

USTRUCT(BlueprintType)
struct FInvestoryRestResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Investory|Rest")
    bool bSuccess = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Rest")
    bool bEmergencyFreeRest = false;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Rest")
    float MoneySpent = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Rest")
    int32 HappinessGained = 0;

    UPROPERTY(BlueprintReadOnly, Category="Investory|Rest")
    FText Message;
};

/**
 * Lightweight C++ base class for the existing BP_TopDownCharacter.
 * Blueprint keeps movement, tile selection and UI. C++ owns reusable rules/calculations.
 */
UCLASS(Blueprintable)
class THESIS_API AInvestoryCharacterBase : public ACharacter
{
    GENERATED_BODY()

public:
    AInvestoryCharacterBase();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryStatusComponent> StatusComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryInvestmentComponent> InvestmentComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryTurnFlowComponent> TurnFlowComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryEvaluationComponent> EvaluationComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryLearningComponent> LearningComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryEndlessComponent> EndlessComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Components")
    TObjectPtr<UInvestoryAchievementComponent> AchievementComponent;
    /** Opens/closes the runtime-built, Thai Milestones + Achievements panel.
        Wire this to a button inside WBP_Objective or your HUD. */
    UFUNCTION(BlueprintCallable, Category="Investory|UI")
    void ToggleMilestonePanel();

    UPROPERTY(Transient)
    TObjectPtr<UInvestoryMilestoneWidget> MilestonePanel;


    /** Only call after EndTurn at a completed lap boundary; BoardIndex is read from the board Blueprint. */
    UFUNCTION(BlueprintCallable, Category="Investory|Save")
    bool SaveCurrentRun(int32 BoardIndex, FString Slot, FText& OutMessage);

    /** Restores C++ game state. Blueprint must set token position and BP_GameState stock prices from outputs. */
    UFUNCTION(BlueprintCallable, Category="Investory|Save")
    bool LoadCurrentRun(FString Slot, int32& OutBoardIndex, TArray<FName>& OutMarketIds, TArray<float>& OutMarketPrices, FText& OutMessage);

    /** Only callable from the lap report, when the player elects to finish. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    bool RetireAtCompletedLap(FInvestoryEndlessFinalReport& OutFinalReport);


    /** Enables new progression rules. The existing BP four-lap ending must also be removed. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless")
    bool bEndlessModeEnabled = true;

    /** On passing START after completing a full circuit, call ONCE with 1,2,3,... (not board position). */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless")
    FInvestoryEndlessLapReport CompleteEndlessBoardLap(int32 CompletedLaps);

    /** For the new Knowledge & Learning UI: authoritative table-validated answer submission. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless|Analysis")
    bool SubmitAnalysisPracticeAnswer(UDataTable* QuestionTable, FName QuestionId, int32 SelectedOption,
        bool& bOutCorrect, FText& OutExplanation);

    /** Finalize a resolved tile/market turn. Call AFTER closing every event/market UI.
        The next dice implementation remains independent; do not call this on button-click. */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow")
    FInvestoryEndlessLapReport FinishResolvedTurn(bool bCompletedFullLap, int32 CompletedLaps);

    /** Optional: use for an event/scam outcome when migrating BP; does not change stock trades or Shop pricing. */
    UFUNCTION(BlueprintCallable, Category="Investory|Endless|Balance")
    void ApplyBalancedEventOutcome(float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance", meta=(ClampMin="0.0"))
    float MaxEventMoneyGain = 700.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance", meta=(ClampMin="0.0"))
    float MaxEventMoneyLoss = 900.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance")
    bool bUseEndlessPriceGuard = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance", meta=(ClampMin="1.0"))
    float MaxPriceToAnchorRatio = 4.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance", meta=(ClampMin="0.01", ClampMax="1.0"))
    float MinPriceToAnchorRatio = 0.25f;

    // ---- Pressure rules ----------------------------------------------------
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0"))
    int32 HappinessCostPerRoll = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0"))
    int32 ExtraHappinessCostWhenForcingBurnout = 5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0"))
    int32 LivingExpenseEveryRolls = 8;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0.0"))
    float LivingExpenseAmount = 500.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0"))
    int32 UnpaidExpenseHappinessPenalty = 5;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0"))
    int32 RestHappinessGain = 12;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Turn Rules", meta=(ClampMin="0.0"))
    float RestMoneyCost = 300.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Investory|Turn")
    int32 RollCount = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Endless|Balance", meta=(ClampMin="0"))
    int32 EmergencyFreeRestHappinessGain = 6;

    // ---- High-level turn flow ---------------------------------------------

    /**
     * Starts the gameplay turn and applies periodic income once.
     * Safe to call again during the same active turn (e.g. Force Burnout retry):
     * it will not increment TurnNumber or grant income twice.
     */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow")
    FInvestoryGameplayTurnResult StartGameplayTurn();

    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow")
    void MarkResolvingBoard();

    /**
     * Call from BP_TopDownCharacter's "Finish Tile Resolution", after tile feedback.
     * True only every 3 successfully completed moves (configurable), OR any
     * investment tile. Either opening resets the counter. Rest does not count.
     * When true, Blueprint creates WBP_FInishTile; when false, do NOT create it.
     * The component ends no-market turns automatically.
     */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow|Market Event")
    bool TryShowMarketOpeningEvent(bool bInvestmentTile, int32& OutAvailableActions);

    /** Opens the post-tile market phase. Normal tile = 1 action, Investment tile = bonus actions. */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow")
    int32 OpenMarketPhase(bool bInvestmentTile);
    
    UFUNCTION(BlueprintCallable, Category = "Investory|Market")
    void CalculateFluctuatedPrices(
        const TArray<FName>& StockIds,
        const TArray<float>& CurrentPrices,
        TArray<float>& NewPrices,
        float MinChangePercent = -0.02f,
        float MaxChangePercent = 0.02f,
        float MinimumPrice = 1.0f
    );

    UFUNCTION(BlueprintCallable, Category="Investory|Turn Flow")
    void EndGameplayTurn();

    UFUNCTION(BlueprintPure, Category="Investory|Turn Flow")
    bool CanTradeThisTurn() const;

    UFUNCTION(BlueprintPure, Category="Investory|Turn Flow")
    int32 GetMarketActionsRemaining() const;

    // ---- Roll / burnout ----------------------------------------------------

    /**
     * Call immediately before the existing dice-roll flow.
     * Normal state: consumes Happiness and allows the roll.
     * Burnout: returns false unless bForceThroughBurnout is true.
     * Every N successful rolls, living expenses are charged from spendable cash.
     */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn")
    bool TryStartRoll(bool bForceThroughBurnout, FInvestoryTurnResult& OutResult);

    /** Paid rest used by the Burnout popup. Fails when spendable money is below RestMoneyCost. */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn")
    bool TryRestInsteadOfRoll(FInvestoryRestResult& OutResult);

    /** Legacy compatibility node. Prefer TryRestInsteadOfRoll so Blueprint can show failure feedback. */
    UFUNCTION(BlueprintCallable, Category="Investory|Turn", meta=(DeprecatedFunction, DeprecationMessage="Use TryRestInsteadOfRoll for paid rest and result feedback."))
    void RestInsteadOfRoll();

    // ---- Status helpers ----------------------------------------------------

    /** Convenience node for Event / Scam / Shop choices. */
    UFUNCTION(BlueprintCallable, Category="Investory|Status")
    void ApplyStatusChange(float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta);

    UFUNCTION(BlueprintPure, Category="Investory|Status")
    float GetSpendableMoney() const;

    UFUNCTION(BlueprintPure, Category="Investory|Turn")
    bool CanRollNormally() const;


    // ---- Research / evaluation --------------------------------------------

    /** Start a clean evaluation session. Call once after your Blueprint status values are initialized. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation")
    void BeginEvaluationSession(float InitialMoney, int32 InitialHappiness, int32 InitialKnowledge, FString SessionLabel);

    /** Keep the research context aligned with the board year/lap. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation")
    void SetEvaluationYear(int32 Year);

    /**
     * Call after SetEvaluationYear(3) or SetEvaluationYear(4), once per year transition.
     * True only when there are still owned shares and this year's reminder has not shown.
     * Does not sell shares, change money, advance turns, or open Market Phase.
     * On True, Blueprint should show a non-blocking popup or toast using OutTitle/OutMessage.
     * 0 completed laps = Year 1, 2 completed laps = Year 3, 3 completed laps = Year 4.
     */
    UFUNCTION(BlueprintCallable, Category="Investory|Trading|Endgame Reminder")
    bool TryGetLateGameInvestmentReminder(int32 GameYear, FText& OutTitle,
        FText& OutMessage, int32& OutSharesHeld);

    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Event")
    void RecordEventChoiceForEvaluation(FName EventId, int32 ChoiceIndex, FText ChoiceLabel,
        float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);

    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Scam")
    void RecordScamAnswerForEvaluation(FName QuestionId, int32 ChoiceIndex, EInvestoryScamAnswerQuality Quality,
        float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);


    /** Detailed Scam recorder that also returns a feedback struct ready for the feedback page. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Scam")
    FInvestoryScamFeedback RecordScamAnswerDetailedForEvaluation(FName QuestionId, int32 ChoiceIndex,
        FText ChoiceLabel, EInvestoryScamAnswerQuality Quality, FText Explanation, FText WarningSign,
        float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);


    /** One-node Scam flow: lookup feedback by displayed question title, record research log, and expose the learned concept. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Scam")
    FInvestoryScamFeedback RecordScamAnswerWithLearningForEvaluation(UDataTable* ScamFeedbackTable,
        FName QuestionId, FText QuestionTitle, int32 ChoiceIndex, FText ChoiceLabel,
        EInvestoryScamAnswerQuality Quality,
        float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge,
        FInvestoryScamLearningFeedback& OutLearningFeedback);

    /** Fixed Final Exam / knowledge-check recorder, separate from random Scam encounters. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Knowledge Exam")
    FInvestoryKnowledgeExamFeedback RecordKnowledgeExamAnswerForEvaluation(FName QuestionId,
        EInvestoryKnowledgeTopic Topic, int32 ChoiceIndex, FText ChoiceLabel, bool bCorrect,
        float PointsEarned, float MaxPoints, FText Explanation, FText LearningPoint,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);


    UFUNCTION(BlueprintCallable, Category="Investory|Learning")
    bool ExposeLearningConcept(EInvestoryLearningConcept Concept, FName SourceId, FText Note);

    UFUNCTION(BlueprintPure, Category="Investory|Learning")
    TArray<EInvestoryLearningConcept> GetExperiencedLearningConcepts() const;

    /** Starts the Final Exam from questions the player has actually been exposed to. */
    UFUNCTION(BlueprintCallable, Category="Investory|Learning|Final Exam")
    int32 StartFinalKnowledgeExam(UDataTable* QuestionTable, int32 DesiredQuestionCount, int32 CurrentKnowledge,
        int32 RandomSeed, FText& OutMessage);

    UFUNCTION(BlueprintCallable, Category="Investory|Learning|Final Exam")
    bool GetCurrentFinalKnowledgeQuestion(UDataTable* QuestionTable, FInvestoryExamQuestionView& OutQuestion) const;

    UFUNCTION(BlueprintCallable, Category="Investory|Learning|Final Exam")
    FInvestoryExamSubmitResult SubmitFinalKnowledgeExamAnswer(UDataTable* QuestionTable, int32 ChoiceIndex,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);

    UFUNCTION(BlueprintPure, Category="Investory|Learning|Final Exam")
    FInvestoryExamSessionState GetFinalKnowledgeExamState() const;

    /** Applies the one-time exam scholarship to StatusComponent. Call SyncStatusToCharacter afterward in the current hybrid setup. */
    UFUNCTION(BlueprintCallable, Category="Investory|Learning|Final Exam")
    FInvestoryExamRewardResult ClaimFinalKnowledgeExamReward();

    UFUNCTION(BlueprintCallable, Category="Investory|Learning|Final Exam")
    void ResetFinalKnowledgeExam();

    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|News")
    void RecordNewsForEvaluation(FName NewsId, FName TargetStockId, bool bBigNews,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);

    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Shop")
    void RecordShopForEvaluation(FName ItemId, float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);

    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Investment")
    void RecordPortfolioViewForEvaluation(FName StockId, int32 Shares, float UnrealizedProfitLoss,
        float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge);


    /** Read-only portfolio helper for an anytime portfolio screen. Does not consume a Market Action. */
    UFUNCTION(BlueprintPure, Category="Investory|Portfolio")
    FInvestoryPortfolioInsight GetPortfolioInsight(FName StockId, float CurrentPrice, float CurrentMoney,
        int32 Knowledge, float RequiredCashReserve) const;


    /** Preferred portfolio node: view anytime, does not consume Market Action, records the view, and unlocks concepts actually shown. */
    UFUNCTION(BlueprintCallable, Category="Investory|Portfolio")
    FInvestoryPortfolioInsight OpenPortfolioForLearning(FName StockId, float CurrentPrice, float CurrentMoney,
        int32 CurrentHappiness, int32 CurrentKnowledge, float RequiredCashReserve);

    /** Final result for WBP_Result. The existing node now includes the InvestmentComponent portfolio in Net Worth automatically. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation")
    FInvestoryEvaluationResult FinalizeInvestoryEvaluation(float FinalMoney, int32 FinalHappiness, int32 FinalKnowledge);

    /** Optional market-price sync for News/GameState. Call whenever a stock price changes so end-game Net Worth uses the freshest price. */
    UFUNCTION(BlueprintCallable, Category="Investory|Trading|Market Data")
    void RegisterInvestmentMarketPrice(FName StockId, float CurrentPrice);

    /** Generic multi-stock version; pair StockIds and CurrentPrices by index. */
    UFUNCTION(BlueprintCallable, Category="Investory|Trading|Market Data")
    void RegisterInvestmentMarketPrices(const TArray<FName>& StockIds, const TArray<float>& CurrentPrices);

    UFUNCTION(BlueprintPure, Category="Investory|Trading|Market Data")
    float GetEstimatedNetWorth(float CurrentMoney) const;

    UFUNCTION(BlueprintPure, Category="Investory|Evaluation")
    FInvestoryPlayerProgress GetEvaluationProgress() const;

    /** Writes summary.csv + detailed logs to Saved/InvestoryEvaluation/<FolderLabel>. */
    UFUNCTION(BlueprintCallable, Category="Investory|Evaluation|Export")
    bool ExportInvestoryEvaluationCsv(FString FolderLabel, FString& OutDirectory, FText& OutMessage) const;

private:
    /** Observed market prices at the start of this run, used as soft anchors for endless price fluctuations. */
    TMap<FName, float> PriceAnchors;

    /** Once per year per gameplay session. Reset when BeginEvaluationSession starts. */
    UPROPERTY(Transient)
    bool bInvestmentReminderShownYear3 = false;

    UPROPERTY(Transient)
    bool bInvestmentReminderShownYear4 = false;

public:
    // ---- Market-action-safe order wrappers --------------------------------

    /**
     * Optional replacement for calling InvestmentComponent.PlaceBuyOrder directly.
     * It enforces the current Market Phase action limit and consumes one action on success.
     */
    UFUNCTION(BlueprintCallable, Category="Investory|Trading")
    bool PlaceBuyOrderForTurn(FName StockId, int32 Quantity, float SubmittedPrice, float AvailableCash, FText& OutReason);

    /** Same as PlaceBuyOrderForTurn, for sells. */
    UFUNCTION(BlueprintCallable, Category="Investory|Trading")
    bool PlaceSellOrderForTurn(FName StockId, int32 Quantity, float SubmittedPrice, FText& OutReason);
};
