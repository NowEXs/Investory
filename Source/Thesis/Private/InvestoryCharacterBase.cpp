#include "InvestoryCharacterBase.h"
#include "InvestoryStatusComponent.h"
#include "InvestoryInvestmentComponent.h"
#include "InvestoryTurnFlowComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryLearningComponent.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryAchievementComponent.h"
#include "InvestoryMilestoneWidget.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "InvestoryRunSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/Guid.h"

#define LOCTEXT_NAMESPACE "InvestoryCharacterBase"

AInvestoryCharacterBase::AInvestoryCharacterBase()
{
    PrimaryActorTick.bCanEverTick = false;

    StatusComponent = CreateDefaultSubobject<UInvestoryStatusComponent>(TEXT("InvestoryStatus"));
    InvestmentComponent = CreateDefaultSubobject<UInvestoryInvestmentComponent>(TEXT("InvestoryInvestment"));
    TurnFlowComponent = CreateDefaultSubobject<UInvestoryTurnFlowComponent>(TEXT("InvestoryTurnFlow"));
    EvaluationComponent = CreateDefaultSubobject<UInvestoryEvaluationComponent>(TEXT("InvestoryEvaluation"));
    LearningComponent = CreateDefaultSubobject<UInvestoryLearningComponent>(TEXT("InvestoryLearning"));
    EndlessComponent = CreateDefaultSubobject<UInvestoryEndlessComponent>(TEXT("InvestoryEndless"));
    AchievementComponent = CreateDefaultSubobject<UInvestoryAchievementComponent>(TEXT("InvestoryAchievements"));
}

FInvestoryGameplayTurnResult AInvestoryCharacterBase::StartGameplayTurn()
{
    if (EndlessComponent && EndlessComponent->IsRetired())
    {
        FInvestoryGameplayTurnResult Missing;
        Missing.Message = LOCTEXT("AlreadyRetired", "การเล่นนี้สิ้นสุดแล้ว กรุณาเริ่มการเล่นใหม่");
        return Missing;
    }
    if (!TurnFlowComponent)
    {
        FInvestoryGameplayTurnResult Missing;
        Missing.Message = LOCTEXT("MissingTurnFlow", "ไม่พบระบบ Turn Flow");
        return Missing;
    }

    FInvestoryGameplayTurnResult Result = TurnFlowComponent->StartTurn();

    if (Result.bStartedNewTurn && EvaluationComponent)
    {
        EvaluationComponent->SetTurnContext(Result.TurnNumber, EvaluationComponent->GetProgress().CurrentYear);
        if (StatusComponent)
        {
            // Recorded before periodic income so the start-of-turn snapshot is not inflated by the grant.
            EvaluationComponent->RecordTurnStarted(Result.TurnNumber, StatusComponent->Money, StatusComponent->Happiness, StatusComponent->Knowledge);
        }
    }

    // Income is applied exactly once because StartTurn is idempotent while a turn is active.
    if (Result.bStartedNewTurn && Result.bIncomeGranted && StatusComponent)
    {
        StatusComponent->ChangeMoney(Result.IncomeGranted);
    }

    return Result;
}

void AInvestoryCharacterBase::MarkResolvingBoard()
{
    if (TurnFlowComponent)
    {
        TurnFlowComponent->MarkResolvingBoard();
    }
}

bool AInvestoryCharacterBase::TryShowMarketOpeningEvent(bool bInvestmentTile, int32& OutAvailableActions)
{
    OutAvailableActions = 0;
    return TurnFlowComponent && TurnFlowComponent->TryShowMarketOpeningEvent(bInvestmentTile, OutAvailableActions);
}

int32 AInvestoryCharacterBase::OpenMarketPhase(bool bInvestmentTile)
{
    return TurnFlowComponent ? TurnFlowComponent->OpenMarketPhase(bInvestmentTile) : 0;
}

void AInvestoryCharacterBase::EndGameplayTurn()
{
    if (TurnFlowComponent)
    {
        TurnFlowComponent->EndTurn();
    }
}

bool AInvestoryCharacterBase::CanTradeThisTurn() const
{
    return TurnFlowComponent && TurnFlowComponent->CanTrade();
}

int32 AInvestoryCharacterBase::GetMarketActionsRemaining() const
{
    return TurnFlowComponent ? TurnFlowComponent->GetMarketActionsRemaining() : 0;
}

bool AInvestoryCharacterBase::TryStartRoll(bool bForceThroughBurnout, FInvestoryTurnResult& OutResult)
{
    OutResult = FInvestoryTurnResult();
    OutResult.RollNumber = RollCount + 1;
    if (EndlessComponent && EndlessComponent->IsRetired())
    {
        OutResult.Message = LOCTEXT("RetiredCannotRoll", "จบการเล่นแล้ว ไม่สามารถทอยต่อได้");
        return false;
    }


    if (!StatusComponent || !InvestmentComponent)
    {
        OutResult.Message = LOCTEXT("MissingComponents", "ไม่พบระบบสถานะหรือระบบลงทุนของผู้เล่น");
        return false;
    }

    if (TurnFlowComponent && TurnFlowComponent->bEnforcePhaseGating && TurnFlowComponent->IsTurnActive() &&
        TurnFlowComponent->GetTurnPhase() != EInvestoryTurnPhase::ReadyToRoll)
    {
        OutResult.Message = LOCTEXT("TurnPhaseBlocksRoll", "ยังไม่จบขั้นตอนของเทิร์นปัจจุบัน");
        return false;
    }

    const bool bBurnout = StatusComponent->IsBurnout();
    if (bBurnout && !bForceThroughBurnout)
    {
        OutResult.bCanRoll = false;
        OutResult.Message = LOCTEXT("BurnoutBlocksRoll", "คุณอยู่ในภาวะ Burnout: พักก่อน หรือเลือกฝืนเพื่อทอยต่อ");
        if (EvaluationComponent)
        {
            EvaluationComponent->RecordBurnoutEncounter(StatusComponent->Money, StatusComponent->Happiness, StatusComponent->Knowledge);
        }
        return false;
    }

    // Expire lap vouchers before charging any cost on the first roll of a later lap.
    if (EndlessComponent) EndlessComponent->MarkContinuingAfterLap();
    ++RollCount;
    OutResult.RollNumber = RollCount;
    OutResult.bCanRoll = true;
    OutResult.bForcedThroughBurnout = bBurnout && bForceThroughBurnout;

    int32 HappinessCost = FMath::Max(0, HappinessCostPerRoll);
    // Final v1: no extra happiness loss from a failed milestone.
    if (OutResult.bForcedThroughBurnout)
    {
        HappinessCost += FMath::Max(0, ExtraHappinessCostWhenForcingBurnout);
    }

    if (HappinessCost > 0)
    {
        StatusComponent->ChangeHappiness(-HappinessCost);
        OutResult.HappinessSpent += HappinessCost;
    }

    const bool bExpenseCycleEnabled = LivingExpenseEveryRolls > 0 && LivingExpenseAmount > 0.0f;
    if (bExpenseCycleEnabled && (RollCount % LivingExpenseEveryRolls == 0))
    {
        OutResult.bLivingExpenseDue = true;
        const float SpendableCash = GetSpendableMoney();
        const float PossibleDiscount = EndlessComponent ? EndlessComponent->PeekLivingExpenseDiscount() : 0.0f;
        const float PayableExpense = FMath::Max(0.0f, LivingExpenseAmount - PossibleDiscount);

        if (SpendableCash + KINDA_SMALL_NUMBER >= PayableExpense)
        {
            if (EndlessComponent && PossibleDiscount > 0.0f)
            {
                EndlessComponent->ConsumeLivingExpenseDiscount();
            }
            StatusComponent->ChangeMoney(-PayableExpense);
            OutResult.bLivingExpensePaid = true;
            OutResult.MoneySpent = PayableExpense;
        }
        else
        {
            OutResult.bLivingExpenseUnpaid = true;
            const int32 StressPenalty = FMath::Max(0, UnpaidExpenseHappinessPenalty);
            if (StressPenalty > 0)
            {
                StatusComponent->ChangeHappiness(-StressPenalty);
                OutResult.HappinessSpent += StressPenalty;
            }
        }
    }

    if (EvaluationComponent && OutResult.bLivingExpenseDue)
    {
        EvaluationComponent->RecordLivingExpense(
            OutResult.bLivingExpensePaid,
            OutResult.bLivingExpensePaid ? OutResult.MoneySpent : LivingExpenseAmount,
            StatusComponent->Money, StatusComponent->Happiness, StatusComponent->Knowledge);
    }


    if (LearningComponent && OutResult.bLivingExpenseDue)
    {
        LearningComponent->ExposeConcept(EInvestoryLearningConcept::Budgeting, TEXT("LivingExpense"),
            LOCTEXT("BudgetingLearn", "ค่าครองชีพเกิดซ้ำ จึงควรวางแผนเงินสดก่อนใช้จ่ายหรือลงทุน"));
        if (OutResult.bLivingExpenseUnpaid)
        {
            LearningComponent->ExposeConcept(EInvestoryLearningConcept::Liquidity, TEXT("LivingExpense"),
                LOCTEXT("LiquidityLearnExpense", "เงินรวมอาจมี แต่เงินสดที่พร้อมใช้ไม่พอค่าใช้จ่ายจำเป็นได้"));
        }
    }

    if (EvaluationComponent && OutResult.bForcedThroughBurnout)
    {
        EvaluationComponent->RecordForcedBurnout(
            FMath::Max(0, ExtraHappinessCostWhenForcingBurnout),
            StatusComponent->Money, StatusComponent->Happiness, StatusComponent->Knowledge);
    }

    if (OutResult.bLivingExpenseUnpaid)
    {
        OutResult.Message = LOCTEXT("ExpenseUnpaid", "เงินสดที่ใช้ได้ไม่พอสำหรับค่าครองชีพ ทำให้เกิดความกดดันทางการเงิน");
    }
    else if (OutResult.bForcedThroughBurnout)
    {
        OutResult.Message = LOCTEXT("ForcedRoll", "คุณฝืนเล่นต่อทั้งที่ Burnout จึงเสีย Happiness เพิ่ม");
    }
    else
    {
        OutResult.Message = LOCTEXT("RollReady", "พร้อมทอย");
    }

    if (TurnFlowComponent && TurnFlowComponent->IsTurnActive())
    {
        TurnFlowComponent->MarkResolvingBoard();
    }

    return true;
}

bool AInvestoryCharacterBase::TryRestInsteadOfRoll(FInvestoryRestResult& OutResult)
{
    OutResult = FInvestoryRestResult();
    if (EndlessComponent && EndlessComponent->IsRetired())
    {
        OutResult.Message = LOCTEXT("RetiredCannotRest", "จบการเล่นแล้ว ไม่สามารถพักในเทิร์นใหม่ได้");
        return false;
    }


    if (!StatusComponent)
    {
        OutResult.Message = LOCTEXT("RestMissingStatus", "ไม่พบระบบสถานะของผู้เล่น");
        return false;
    }

    const float NormalCost = FMath::Max(0.0f, RestMoneyCost);
    const float SpendableCash = GetSpendableMoney();
    const bool bCoupon = EndlessComponent && EndlessComponent->GetFreeRestCredits() > 0;
    const bool bEmergency = !bCoupon && SpendableCash + KINDA_SMALL_NUMBER < NormalCost && StatusComponent->IsBurnout();
    const float Cost = (bCoupon || bEmergency) ? 0.0f : NormalCost;
    const int32 Gain = bEmergency ? FMath::Max(0, EmergencyFreeRestHappinessGain) : FMath::Max(0, RestHappinessGain);

    if (SpendableCash + KINDA_SMALL_NUMBER < Cost)
    {
        OutResult.Message = FText::Format(
            LOCTEXT("RestNotEnoughMoney", "เงินสดที่ใช้ได้ไม่พอสำหรับการพัก ต้องใช้ {0} บาท"),
            FText::AsNumber(Cost));
        return false;
    }
    if (bCoupon && EndlessComponent)
    {
        EndlessComponent->ConsumeFreeRestCredit();
    }
    OutResult.bEmergencyFreeRest = bEmergency;

    if (Cost > 0.0f)
    {
        StatusComponent->ChangeMoney(-Cost);
        OutResult.MoneySpent = Cost;
    }

    if (Gain > 0)
    {
        const int32 BeforeRest = StatusComponent->Happiness;
        StatusComponent->ChangeHappiness(Gain);
        OutResult.HappinessGained = FMath::Max(0, StatusComponent->Happiness - BeforeRest);
    }

    if (EvaluationComponent)
    {
        EvaluationComponent->RecordRest(OutResult.MoneySpent, OutResult.HappinessGained,
            StatusComponent->Money, StatusComponent->Happiness, StatusComponent->Knowledge);
    }


    if (LearningComponent)
    {
        LearningComponent->ExposeConcept(EInvestoryLearningConcept::OpportunityCost, TEXT("BurnoutRest"),
            LOCTEXT("RestOpportunityCost", "การพักช่วยฟื้นความสุข แต่ต้องแลกกับเงินและโอกาสในการเดินเทิร์นนั้น"));
    }

    if (EndlessComponent) EndlessComponent->MarkContinuingAfterLap();
    OutResult.bSuccess = true;
    OutResult.Message = FText::Format(
        LOCTEXT("RestSuccess", "พักสำเร็จ: เสียเงิน {0} บาท และฟื้นความสุข {1}"),
        FText::AsNumber(OutResult.MoneySpent),
        FText::AsNumber(OutResult.HappinessGained));

    // Rest is a complete turn by design. This also prevents a free extra roll afterward.
    if (TurnFlowComponent && TurnFlowComponent->IsTurnActive())
    {
        TurnFlowComponent->EndTurn();
    }

    return true;
}

void AInvestoryCharacterBase::RestInsteadOfRoll()
{
    FInvestoryRestResult Ignored;
    TryRestInsteadOfRoll(Ignored);
}

void AInvestoryCharacterBase::ToggleMilestonePanel()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC || !PC->IsLocalController()) return;

    if (MilestonePanel && MilestonePanel->IsInViewport())
    {
        MilestonePanel->RemoveFromParent();
        return;
    }
    if (!MilestonePanel)
        MilestonePanel = CreateWidget<UInvestoryMilestoneWidget>(
            PC, UInvestoryMilestoneWidget::StaticClass());
    if (!MilestonePanel) return;
    MilestonePanel->SetInvestorySources(EndlessComponent, AchievementComponent);
    MilestonePanel->AddToViewport(100);
}

bool AInvestoryCharacterBase::SubmitAnalysisPracticeAnswer(UDataTable* QuestionTable, FName QuestionId,
    int32 SelectedOption, bool& bOutCorrect, FText& OutExplanation)
{
    bOutCorrect = false;
    OutExplanation = FText::GetEmpty();
    return bEndlessModeEnabled && EndlessComponent &&
        EndlessComponent->SubmitAnalysisPracticeAnswer(QuestionTable, QuestionId,
            SelectedOption, bOutCorrect, OutExplanation);
}

FInvestoryEndlessLapReport AInvestoryCharacterBase::FinishResolvedTurn(bool bCompletedFullLap, int32 CompletedLaps)
{
    // BP calls this AFTER resolving the tile and any optional market UI.
    // TryShowMarketOpeningEvent() may have ended a non-market turn already.
    if (!TurnFlowComponent || TurnFlowComponent->GetTurnNumber() <= 0 || RollCount <= 0)
        return FInvestoryEndlessLapReport();

    if (TurnFlowComponent->IsTurnActive())
    {
        if (TurnFlowComponent->GetTurnPhase() == EInvestoryTurnPhase::ReadyToRoll)
            return FInvestoryEndlessLapReport();
        // UI must finish the market itself before invoking this function.
        // Closing an unused market allowance means explicitly skipping those actions.
        TurnFlowComponent->EndTurn();
    }
    // The turn may already be Finished by TryShowMarketOpeningEvent's no-market branch.
    if (TurnFlowComponent->GetTurnPhase() != EInvestoryTurnPhase::Finished)
        return FInvestoryEndlessLapReport();
    return bCompletedFullLap ? CompleteEndlessBoardLap(CompletedLaps) : FInvestoryEndlessLapReport();
}

FInvestoryEndlessLapReport AInvestoryCharacterBase::CompleteEndlessBoardLap(int32 CompletedLaps)
{
    // InvestmentComponent uses the most recently registered market prices.
    const float PortfolioValue = InvestmentComponent ? InvestmentComponent->GetTotalPortfolioMarketValue() : 0.0f;
    FInvestoryEndlessLapReport Report = bEndlessModeEnabled && EndlessComponent
        ? EndlessComponent->CompleteBoardLap(CompletedLaps, PortfolioValue) : FInvestoryEndlessLapReport();
    if (Report.bNewLap && AchievementComponent && EvaluationComponent)
        AchievementComponent->EvaluateCompletedLap(Report, EvaluationComponent->GetProgress());
    return Report;
}

bool AInvestoryCharacterBase::RetireAtCompletedLap(FInvestoryEndlessFinalReport& OutFinalReport)
{
    if (!bEndlessModeEnabled || !EndlessComponent || (TurnFlowComponent && TurnFlowComponent->IsTurnActive())) return false;
    return EndlessComponent->TryRetireAfterLap(OutFinalReport);
}

void AInvestoryCharacterBase::ApplyBalancedEventOutcome(float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta)
{
    float EconomicMultiplier = 1.0f;
    if (bEndlessModeEnabled && EndlessComponent)
    {
        switch (EndlessComponent->GetCurrentEconomyPhase())
        {
        case EInvestoryEndlessEconomyPhase::RisingCosts:
            EconomicMultiplier = MoneyDelta < 0.0f ? 1.10f : 1.0f; break;
        case EInvestoryEndlessEconomyPhase::Slowdown:
            EconomicMultiplier = MoneyDelta < 0.0f ? 1.15f : 0.90f; break;
        case EInvestoryEndlessEconomyPhase::Recovery:
            EconomicMultiplier = MoneyDelta < 0.0f ? 0.90f : 1.10f; break;
        default: break;
        }
    }
    const float BalancedMoney = FMath::Clamp(MoneyDelta * EconomicMultiplier,
        -FMath::Max(0.0f, MaxEventMoneyLoss), FMath::Max(0.0f, MaxEventMoneyGain));
    // Never spend cash already reserved for pending investment orders.
    ApplyStatusChange(FMath::Max(-GetSpendableMoney(), BalancedMoney), HappinessDelta, KnowledgeDelta);
}

void AInvestoryCharacterBase::ApplyStatusChange(float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta)
{
    if (!StatusComponent)
    {
        return;
    }

    if (!FMath::IsNearlyZero(MoneyDelta))
    {
        StatusComponent->ChangeMoney(MoneyDelta);
    }

    if (HappinessDelta != 0)
    {
        StatusComponent->ChangeHappiness(HappinessDelta);
    }

    if (KnowledgeDelta != 0)
    {
        StatusComponent->ChangeKnowledge(KnowledgeDelta);
    }
}

float AInvestoryCharacterBase::GetSpendableMoney() const
{
    if (!StatusComponent)
    {
        return 0.0f;
    }

    const float Reserved = InvestmentComponent ? InvestmentComponent->GetReservedCash() : 0.0f;
    return StatusComponent->GetSpendableMoney(Reserved);
}

bool AInvestoryCharacterBase::CanRollNormally() const
{
    return StatusComponent && !StatusComponent->IsBurnout();
}

void AInvestoryCharacterBase::BeginEvaluationSession(float InitialMoney, int32 InitialHappiness, int32 InitialKnowledge, FString SessionLabel)
{
    bInvestmentReminderShownYear3 = false;
    bInvestmentReminderShownYear4 = false;
    RollCount = 0;
    if (TurnFlowComponent) TurnFlowComponent->ResetTurnFlow();
    if (StatusComponent)
    {
        StatusComponent->ResetKnowledgeGainForNewLap();
    }
    PriceAnchors.Reset();

    if (LearningComponent)
    {
        LearningComponent->ResetLearningProgress();
    }
    if (EvaluationComponent)
    {
        // Session IDs must never be reused or achievement counters would be inflated or blocked.
        SessionLabel.TrimStartAndEndInline();
        const FString UniqueSessionId = (SessionLabel.IsEmpty() ? TEXT("Run") : SessionLabel) +
            TEXT("_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
        EvaluationComponent->BeginSession(InitialMoney, InitialHappiness, InitialKnowledge, UniqueSessionId);
    }
    if (EndlessComponent)
    {
        EndlessComponent->ResetEndlessRun();
    }
}

void AInvestoryCharacterBase::SetEvaluationYear(int32 Year)
{
    if (EvaluationComponent)
    {
        const int32 Turn = TurnFlowComponent ? TurnFlowComponent->GetTurnNumber() : EvaluationComponent->GetProgress().CurrentTurn;
        EvaluationComponent->SetTurnContext(Turn, Year);
    }
}

bool AInvestoryCharacterBase::TryGetLateGameInvestmentReminder(int32 GameYear,
    FText& OutTitle, FText& OutMessage, int32& OutSharesHeld)
{
    OutTitle = FText::GetEmpty();
    OutMessage = FText::GetEmpty();
    OutSharesHeld = 0;

    if (bEndlessModeEnabled || !InvestmentComponent || !EvaluationComponent || (GameYear != 3 && GameYear != 4))
    {
        return false;
    }

    // No popup when the player has no stock positions left.
    // Pending sales still count as held stock until their actual execution.
    OutSharesHeld = InvestmentComponent->GetTotalOwnedShares();
    if (OutSharesHeld <= 0)
    {
        return false;
    }

    bool& bShown = GameYear == 3 ? bInvestmentReminderShownYear3 : bInvestmentReminderShownYear4;
    if (bShown)
    {
        return false;
    }

    // Keep sell submissions distinct from executed sales.
    const bool bHasSoldSuccessfully = EvaluationComponent->GetProgress().bHasSoldStock;
    bool bHasPendingSell = false;
    for (const FName& StockId : InvestmentComponent->GetPendingStockIds())
    {
        FInvestoryPendingOrder PendingOrder;
        if (InvestmentComponent->GetPendingOrder(StockId, PendingOrder) &&
            PendingOrder.Status == EInvestoryOrderStatus::Pending &&
            PendingOrder.Side == EInvestoryOrderSide::Sell)
        {
            bHasPendingSell = true;
            break;
        }
    }

    OutTitle = GameYear == 3
        ? LOCTEXT("InvestmentReminderYear3Title", "ก่อนเข้าสู่ช่วงท้ายเกม")
        : LOCTEXT("InvestmentReminderYear4Title", "เข้าสู่รอบสุดท้ายแล้ว");

    const FText YearMessage = GameYear == 3
        ? LOCTEXT("InvestmentReminderYear3Intro", "คุณเข้าสู่รอบที่ 3/4 แล้ว")
        : LOCTEXT("InvestmentReminderYear4Intro", "คุณเข้าสู่รอบที่ 4/4 ซึ่งเป็นรอบสุดท้ายแล้ว");

    FText Advice;
    if (bHasPendingSell)
    {
        Advice = LOCTEXT("InvestmentReminderPendingSell",
            "คุณยังถือหุ้นอยู่ {0} หุ้น และมีคำสั่งขายที่รอดำเนินการอยู่ ตรวจสอบสถานะคำสั่งและพอร์ตอีกครั้งก่อนจบเกม เพราะการส่งคำสั่งขายยังไม่เท่ากับขายสำเร็จ");
    }
    else if (!bHasSoldSuccessfully)
    {
        Advice = LOCTEXT("InvestmentReminderNeverSold",
            "คุณยังถือหุ้นอยู่ {0} หุ้น และยังไม่เคยขายหุ้นสำเร็จ ลองพิจารณาขายบางส่วนเมื่อมีโอกาสเปิดตลาด เพื่อเรียนรู้กำไรหรือขาดทุนจากการขายจริง ทั้งนี้คุณไม่จำเป็นต้องขายหุ้นทั้งหมด");
    }
    else
    {
        Advice = LOCTEXT("InvestmentReminderStillHolding",
            "คุณยังถือหุ้นอยู่ {0} หุ้น แม้จะเคยขายหุ้นแล้ว ลองตรวจสอบมูลค่าพอร์ตและพิจารณาว่าจะถือต่อหรือขายบางส่วนก่อนจบเกม");
    }

    OutMessage = FText::Format(
        LOCTEXT("InvestmentReminderCombined", "{0}\n\n{1}"),
        YearMessage, FText::Format(Advice, FText::AsNumber(OutSharesHeld)));

    // Mark only when a reminder is actually returned. Multiple BP calls in one year won't duplicate it.
    bShown = true;
    return true;
}

void AInvestoryCharacterBase::RecordEventChoiceForEvaluation(FName EventId, int32 ChoiceIndex, FText ChoiceLabel,
    float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (EvaluationComponent)
    {
        EvaluationComponent->RecordEventChoice(EventId, ChoiceIndex, MoveTemp(ChoiceLabel), MoneyDelta, HappinessDelta, KnowledgeDelta,
            CurrentMoney, CurrentHappiness, CurrentKnowledge);
    }
}

void AInvestoryCharacterBase::RecordScamAnswerForEvaluation(FName QuestionId, int32 ChoiceIndex, EInvestoryScamAnswerQuality Quality,
    float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (EvaluationComponent)
    {
        EvaluationComponent->RecordScamAnswer(QuestionId, ChoiceIndex, Quality, MoneyDelta, HappinessDelta, KnowledgeDelta,
            CurrentMoney, CurrentHappiness, CurrentKnowledge);
    }
}


FInvestoryScamFeedback AInvestoryCharacterBase::RecordScamAnswerDetailedForEvaluation(
    FName QuestionId, int32 ChoiceIndex, FText ChoiceLabel, EInvestoryScamAnswerQuality Quality,
    FText Explanation, FText WarningSign, float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    return EvaluationComponent
        ? EvaluationComponent->RecordScamAnswerDetailed(QuestionId, ChoiceIndex, MoveTemp(ChoiceLabel), Quality,
            MoveTemp(Explanation), MoveTemp(WarningSign), MoneyDelta, HappinessDelta, KnowledgeDelta,
            CurrentMoney, CurrentHappiness, CurrentKnowledge)
        : FInvestoryScamFeedback();
}

FInvestoryScamFeedback AInvestoryCharacterBase::RecordScamAnswerWithLearningForEvaluation(
    UDataTable* ScamFeedbackTable, FName QuestionId, FText QuestionTitle, int32 ChoiceIndex, FText ChoiceLabel,
    EInvestoryScamAnswerQuality Quality, float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge,
    FInvestoryScamLearningFeedback& OutLearningFeedback)
{
    OutLearningFeedback = LearningComponent
        ? LearningComponent->GetScamFeedbackFromTable(ScamFeedbackTable, QuestionTitle, Quality)
        : FInvestoryScamLearningFeedback();

    if (LearningComponent && OutLearningFeedback.bFound)
    {
        LearningComponent->ExposeConcept(
            OutLearningFeedback.Concept,
            QuestionId,
            OutLearningFeedback.LearningPoint.IsEmpty() ? OutLearningFeedback.Explanation : OutLearningFeedback.LearningPoint);
    }

    FInvestoryScamFeedback Feedback;

    if (!EvaluationComponent)
    {
        return Feedback;
    }

    if (OutLearningFeedback.bCountsAsScam)
    {
        Feedback = EvaluationComponent->RecordScamAnswerDetailed(
            QuestionId,
            ChoiceIndex,
            ChoiceLabel,
            Quality,
            OutLearningFeedback.Explanation,
            OutLearningFeedback.WarningSign,
            MoneyDelta,
            HappinessDelta,
            KnowledgeDelta,
            CurrentMoney,
            CurrentHappiness,
            CurrentKnowledge);
    }
    else
    {
        // Legitimate opportunities reuse WBP_Scam's 3-choice feedback UI, but they must not
        // increase ScamAnswered or change ScamKnowledgeScore.
        EvaluationComponent->RecordEventChoice(
            QuestionId,
            ChoiceIndex,
            ChoiceLabel,
            MoneyDelta,
            HappinessDelta,
            KnowledgeDelta,
            CurrentMoney,
            CurrentHappiness,
            CurrentKnowledge);

        Feedback.Quality = Quality;
        Feedback.Explanation = OutLearningFeedback.Explanation;
        Feedback.WarningSign = OutLearningFeedback.WarningSign;
        Feedback.MoneyDelta = MoneyDelta;
        Feedback.HappinessDelta = HappinessDelta;
        Feedback.KnowledgeDelta = KnowledgeDelta;
    }

    // The feedback table may override labels so non-scam events do not say
    // "ทางเลือกนี้มีความเสี่ยงสูง" when the player merely missed a legitimate opportunity.
    if (!OutLearningFeedback.ResultLabel.IsEmpty())
    {
        Feedback.ResultLabel = OutLearningFeedback.ResultLabel;
    }

    return Feedback;
}

FInvestoryKnowledgeExamFeedback AInvestoryCharacterBase::RecordKnowledgeExamAnswerForEvaluation(
    FName QuestionId, EInvestoryKnowledgeTopic Topic, int32 ChoiceIndex, FText ChoiceLabel, bool bCorrect,
    float PointsEarned, float MaxPoints, FText Explanation, FText LearningPoint,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    return EvaluationComponent
        ? EvaluationComponent->RecordKnowledgeExamAnswer(QuestionId, Topic, ChoiceIndex, MoveTemp(ChoiceLabel), bCorrect,
            PointsEarned, MaxPoints, MoveTemp(Explanation), MoveTemp(LearningPoint),
            CurrentMoney, CurrentHappiness, CurrentKnowledge)
        : FInvestoryKnowledgeExamFeedback();
}

bool AInvestoryCharacterBase::ExposeLearningConcept(EInvestoryLearningConcept Concept, FName SourceId, FText Note)
{
    return LearningComponent && LearningComponent->ExposeConcept(Concept, SourceId, MoveTemp(Note));
}

TArray<EInvestoryLearningConcept> AInvestoryCharacterBase::GetExperiencedLearningConcepts() const
{
    return LearningComponent ? LearningComponent->GetExperiencedConcepts() : TArray<EInvestoryLearningConcept>();
}

int32 AInvestoryCharacterBase::StartFinalKnowledgeExam(UDataTable* QuestionTable, int32 DesiredQuestionCount,
    int32 CurrentKnowledge, int32 RandomSeed, FText& OutMessage)
{
    if (!LearningComponent)
    {
        OutMessage = LOCTEXT("LearningMissingExam", "ไม่พบระบบ Learning");
        return 0;
    }
    return LearningComponent->StartFinalExam(QuestionTable, DesiredQuestionCount, CurrentKnowledge, RandomSeed, OutMessage);
}

bool AInvestoryCharacterBase::GetCurrentFinalKnowledgeQuestion(UDataTable* QuestionTable,
    FInvestoryExamQuestionView& OutQuestion) const
{
    return LearningComponent && LearningComponent->GetCurrentExamQuestion(QuestionTable, OutQuestion);
}

FInvestoryExamSubmitResult AInvestoryCharacterBase::SubmitFinalKnowledgeExamAnswer(UDataTable* QuestionTable,
    int32 ChoiceIndex, float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (!LearningComponent)
    {
        FInvestoryExamSubmitResult Missing;
        Missing.Message = LOCTEXT("LearningMissingSubmit", "ไม่พบระบบ Learning");
        return Missing;
    }
    return LearningComponent->SubmitCurrentExamAnswer(
        QuestionTable, ChoiceIndex, CurrentMoney, CurrentHappiness, CurrentKnowledge);
}

FInvestoryExamSessionState AInvestoryCharacterBase::GetFinalKnowledgeExamState() const
{
    return LearningComponent ? LearningComponent->GetExamState() : FInvestoryExamSessionState();
}

FInvestoryExamRewardResult AInvestoryCharacterBase::ClaimFinalKnowledgeExamReward()
{
    if (!LearningComponent)
    {
        FInvestoryExamRewardResult Missing;
        Missing.Message = LOCTEXT("LearningMissingReward", "ไม่พบระบบ Learning");
        return Missing;
    }

    FInvestoryExamRewardResult Result = LearningComponent->ClaimExamReward();
    if (Result.bSuccess && Result.MoneyReward > 0.0f && StatusComponent)
    {
        StatusComponent->ChangeMoney(Result.MoneyReward);
        if (EvaluationComponent)
        {
            EvaluationComponent->RecordKnowledgeExamReward(
                Result.MoneyReward,
                StatusComponent->Money,
                StatusComponent->Happiness,
                StatusComponent->Knowledge);
        }
    }
    return Result;
}

void AInvestoryCharacterBase::ResetFinalKnowledgeExam()
{
    if (LearningComponent)
    {
        LearningComponent->ResetFinalExam();
    }
}

void AInvestoryCharacterBase::RecordNewsForEvaluation(FName NewsId, FName TargetStockId, bool bBigNews,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (EvaluationComponent)
    {
        EvaluationComponent->RecordNewsSeen(NewsId, TargetStockId, bBigNews, CurrentMoney, CurrentHappiness, CurrentKnowledge);
    }
    if (LearningComponent)
    {
        LearningComponent->ExposeConcept(EInvestoryLearningConcept::NewsImpact, NewsId,
            LOCTEXT("NewsImpactLearn", "ข่าวสามารถเปลี่ยนราคาหุ้นและทำให้การตัดสินใจซื้อ/ขายมีผลต่างกัน"));
    }
}

void AInvestoryCharacterBase::RecordShopForEvaluation(FName ItemId, float MoneyDelta, int32 HappinessDelta, int32 KnowledgeDelta,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (EvaluationComponent)
    {
        EvaluationComponent->RecordShopPurchase(ItemId, MoneyDelta, HappinessDelta, KnowledgeDelta,
            CurrentMoney, CurrentHappiness, CurrentKnowledge);
    }
}

void AInvestoryCharacterBase::RecordPortfolioViewForEvaluation(FName StockId, int32 Shares, float UnrealizedProfitLoss,
    float CurrentMoney, int32 CurrentHappiness, int32 CurrentKnowledge)
{
    if (EvaluationComponent)
    {
        EvaluationComponent->RecordPortfolioViewed(StockId, Shares, UnrealizedProfitLoss,
            CurrentMoney, CurrentHappiness, CurrentKnowledge);
    }
}


FInvestoryPortfolioInsight AInvestoryCharacterBase::GetPortfolioInsight(
    FName StockId, float CurrentPrice, float CurrentMoney, int32 Knowledge, float RequiredCashReserve) const
{
    return InvestmentComponent
        ? InvestmentComponent->GetPortfolioInsight(StockId, CurrentPrice, CurrentMoney, Knowledge, RequiredCashReserve)
        : FInvestoryPortfolioInsight();
}

FInvestoryPortfolioInsight AInvestoryCharacterBase::OpenPortfolioForLearning(
    FName StockId, float CurrentPrice, float CurrentMoney, int32 CurrentHappiness,
    int32 CurrentKnowledge, float RequiredCashReserve)
{
    const FInvestoryPortfolioInsight Insight = InvestmentComponent
        ? InvestmentComponent->GetPortfolioInsight(StockId, CurrentPrice, CurrentMoney, CurrentKnowledge, RequiredCashReserve)
        : FInvestoryPortfolioInsight();

    if (EvaluationComponent)
    {
        EvaluationComponent->RecordPortfolioViewedDetailed(
            StockId,
            Insight.Snapshot.Shares,
            Insight.Snapshot.UnrealizedProfitLoss,
            Insight.bShowAverageCost,
            Insight.bShowUnrealizedProfitLoss,
            Insight.bShowBreakEvenPrice,
            CurrentMoney,
            CurrentHappiness,
            CurrentKnowledge);
    }

    if (LearningComponent)
    {
        LearningComponent->RecordPortfolioInsight(StockId, Insight);
    }

    return Insight;
}

FInvestoryEvaluationResult AInvestoryCharacterBase::FinalizeInvestoryEvaluation(
    float FinalMoney, int32 FinalHappiness, int32 FinalKnowledge)
{
    if (!EvaluationComponent)
    {
        return FInvestoryEvaluationResult();
    }

    const float PortfolioMarketValue = InvestmentComponent
        ? InvestmentComponent->GetTotalPortfolioMarketValue()
        : 0.0f;

    return EvaluationComponent->FinalizeEvaluationWithPortfolio(
        FinalMoney, PortfolioMarketValue, FinalHappiness, FinalKnowledge);
}

void AInvestoryCharacterBase::RegisterInvestmentMarketPrice(FName StockId, float CurrentPrice)
{
    if (InvestmentComponent)
    {
        InvestmentComponent->UpdateMarketPrice(StockId, CurrentPrice);
    }
}

void AInvestoryCharacterBase::RegisterInvestmentMarketPrices(
    const TArray<FName>& StockIds, const TArray<float>& CurrentPrices)
{
    if (InvestmentComponent)
    {
        InvestmentComponent->UpdateMarketPrices(StockIds, CurrentPrices);
    }
}

float AInvestoryCharacterBase::GetEstimatedNetWorth(float CurrentMoney) const
{
    return InvestmentComponent
        ? InvestmentComponent->GetEstimatedNetWorth(CurrentMoney)
        : FMath::Max(0.0f, CurrentMoney);
}

FInvestoryPlayerProgress AInvestoryCharacterBase::GetEvaluationProgress() const
{
    return EvaluationComponent ? EvaluationComponent->GetProgress() : FInvestoryPlayerProgress();
}

bool AInvestoryCharacterBase::ExportInvestoryEvaluationCsv(
    FString FolderLabel, FString& OutDirectory, FText& OutMessage) const
{
    if (!EvaluationComponent)
    {
        OutMessage = LOCTEXT("EvaluationMissing", "ไม่พบระบบ Evaluation");
        OutDirectory.Reset();
        return false;
    }
    return EvaluationComponent->ExportEvaluationCsv(MoveTemp(FolderLabel), OutDirectory, OutMessage);
}

bool AInvestoryCharacterBase::PlaceBuyOrderForTurn(
    FName StockId,
    int32 Quantity,
    float SubmittedPrice,
    float AvailableCash,
    FText& OutReason)
{
    if (!InvestmentComponent || !TurnFlowComponent)
    {
        OutReason = LOCTEXT("TradeMissingComponents", "ไม่พบระบบลงทุนหรือระบบ Turn Flow");
        return false;
    }

    if (!TurnFlowComponent->CanTrade())
    {
        OutReason = LOCTEXT("NoMarketActionBuy", "ไม่มีสิทธิ์ส่งคำสั่งซื้อในช่วงนี้ หรือใช้ Market Action หมดแล้ว");
        return false;
    }

    if (!InvestmentComponent->PlaceBuyOrder(StockId, Quantity, SubmittedPrice, AvailableCash, OutReason))
    {
        return false;
    }

    TurnFlowComponent->TryConsumeMarketAction();
    return true;
}

bool AInvestoryCharacterBase::PlaceSellOrderForTurn(
    FName StockId,
    int32 Quantity,
    float SubmittedPrice,
    FText& OutReason)
{
    if (!InvestmentComponent || !TurnFlowComponent)
    {
        OutReason = LOCTEXT("TradeMissingComponentsSell", "ไม่พบระบบลงทุนหรือระบบ Turn Flow");
        return false;
    }

    if (!TurnFlowComponent->CanTrade())
    {
        OutReason = LOCTEXT("NoMarketActionSell", "ไม่มีสิทธิ์ส่งคำสั่งขายในช่วงนี้ หรือใช้ Market Action หมดแล้ว");
        return false;
    }

    if (!InvestmentComponent->PlaceSellOrder(StockId, Quantity, SubmittedPrice, OutReason))
    {
        return false;
    }

    TurnFlowComponent->TryConsumeMarketAction();
    return true;
}

void AInvestoryCharacterBase::CalculateFluctuatedPrices(
    const TArray<FName>& StockIds,
    const TArray<float>& CurrentPrices,
    TArray<float>& NewPrices,
    float MinChangePercent,
    float MaxChangePercent,
    float MinimumPrice)
{
    NewPrices.Reset();

    const int32 Count = FMath::Min(
        StockIds.Num(),
        CurrentPrices.Num()
    );

    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float CurrentPrice = CurrentPrices[Index];

        if (CurrentPrice <= 0.0f)
        {
            NewPrices.Add(MinimumPrice);
            continue;
        }

        float ChangePercent = FMath::FRandRange(MinChangePercent, MaxChangePercent);
        float NewPrice = CurrentPrice;
        if (bUseEndlessPriceGuard)
        {
            // Anchor is captured on first encounter in this run. A small mean reversion
            // limits compounding inflation in normal random fluctuations over many laps.
            float& Anchor = PriceAnchors.FindOrAdd(StockIds[Index], CurrentPrice);
            Anchor = FMath::Max(1.0f, Anchor);
            ChangePercent -= 0.005f * FMath::Clamp((CurrentPrice - Anchor) / Anchor, -3.0f, 3.0f);
            NewPrice = FMath::Clamp(CurrentPrice * (1.0f + ChangePercent),
                FMath::Max(MinimumPrice, Anchor * FMath::Clamp(MinPriceToAnchorRatio, 0.01f, 1.0f)),
                FMath::Max(MinimumPrice, Anchor * FMath::Max(1.0f, MaxPriceToAnchorRatio)));
        }
        else
        {
            NewPrice = FMath::Max(MinimumPrice, CurrentPrice * (1.0f + ChangePercent));
        }

        NewPrices.Add(
            FMath::RoundToFloat(NewPrice * 100.0f) / 100.0f
        );
    }
}

#undef LOCTEXT_NAMESPACE

// ---------------------------------------------------------------------------
// Final v1: explicit, versioned local save of a RESOLVED completed-lap state.
// Unreal Blueprint owns visual token positions and BP_GameState market prices;
// callers must restore those using the outputs from LoadCurrentRun.
// ---------------------------------------------------------------------------
bool AInvestoryCharacterBase::SaveCurrentRun(int32 BoardIndex, FString Slot, FText& OutMessage)
{
    if (!StatusComponent || !InvestmentComponent || !TurnFlowComponent || !EvaluationComponent ||
        !LearningComponent || !EndlessComponent)
    {
        OutMessage = FText::FromString(TEXT("Save failed: missing a required component."));
        return false;
    }
    if (!EndlessComponent->IsAtLapBoundary() || EndlessComponent->GetLastCompletedLap() < 1 || TurnFlowComponent->IsTurnActive())
    {
        OutMessage = FText::FromString(TEXT("บันทึกได้หลังจบรอบและปิดกิจกรรมของเทิร์นแล้วเท่านั้น"));
        return false;
    }
    if (BoardIndex < 0 || BoardIndex > 32)
    {
        OutMessage = FText::FromString(TEXT("Invalid board position; expected index 0..32."));
        return false;
    }
    if (Slot.IsEmpty()) Slot = TEXT("Investory_Run_0");
    Slot = FPaths::MakeValidFileName(Slot);
    UInvestoryRunSaveGame* S = Cast<UInvestoryRunSaveGame>(UGameplayStatics::CreateSaveGameObject(UInvestoryRunSaveGame::StaticClass()));
    if (!S) return false;
    S->BoardIndex = BoardIndex;
    S->RollCount = RollCount;
    S->Money = StatusComponent->Money;
    S->Happiness = StatusComponent->Happiness;
    S->Knowledge = StatusComponent->Knowledge;
    S->KnowledgeGainedThisLap = StatusComponent->KnowledgeGainedThisLap;
    S->Positions = InvestmentComponent->Positions;
    S->PendingOrders = InvestmentComponent->PendingOrders;
    S->ReservedCash = InvestmentComponent->ReservedCash;
    S->LastKnownPrices = InvestmentComponent->LastKnownPrices;
    S->PriceAnchors = PriceAnchors;

    S->TurnNumber = TurnFlowComponent->TurnNumber;
    S->MovesSinceMarket = TurnFlowComponent->CompletedMovesSinceMarketOpening;

    S->LastCompletedLap = EndlessComponent->LastCompletedLap;
    S->MilestoneTier = EndlessComponent->CurrentMilestoneTier;
    S->CompletedMilestoneIds = EndlessComponent->CompletedMilestoneIds;
    S->MilestoneCompletionCounts = EndlessComponent->MilestoneCompletionCounts;
    S->MilestoneLastRewardRoll = EndlessComponent->MilestoneLastRewardRoll;
    S->MilestonesCleared = EndlessComponent->MilestonesCleared;
    S->bRecoveryPending = EndlessComponent->bRecoveryMissionPending;
    S->FreeRestCredits = EndlessComponent->FreeRestCredits;
    S->bHasLivingExpenseDiscount = EndlessComponent->bHasLivingExpenseDiscount;
    S->LivingExpenseDiscountCredits = EndlessComponent->LivingExpenseDiscountCredits;
    S->RemainingSetbackRolls = 0;
    S->ConsecutiveMilestoneFailures = EndlessComponent->ConsecutiveMilestoneFailures;
    S->FreeRestExpiryLap = EndlessComponent->FreeRestExpiryLap;
    S->LivingDiscountExpiryLap = EndlessComponent->LivingDiscountExpiryLap;
    S->bHasDeepNewsAnalysisUnlock = EndlessComponent->bHasDeepNewsAnalysisUnlock;
    S->MilestoneStartKnowledge = EndlessComponent->MilestoneStartKnowledge;
    S->MilestoneStartBuyExecuted = EndlessComponent->MilestoneStartBuyExecuted;
    S->MilestoneStartSellExecuted = EndlessComponent->MilestoneStartSellExecuted;
    S->MilestoneStartPortfolioViews = EndlessComponent->MilestoneStartPortfolioViews;
    S->LiquidityGoodLaps = EndlessComponent->LiquidityGoodLaps;
    S->bLiquidityPaidAtLeastOnce = EndlessComponent->bLiquidityPaidAtLeastOnce;
    S->AnalysisPracticeAnswers = EndlessComponent->AnalysisPracticeAnswers;
    S->AnalysisPracticeHistory = EndlessComponent->AnalysisPracticeHistory;
    S->AnalysisPracticeCorrect = EndlessComponent->AnalysisPracticeCorrect;
    S->MilestoneStartAnalysisAttempts = EndlessComponent->MilestoneStartAnalysisAttempts;
    S->MilestoneStartAnalysisCorrect = EndlessComponent->MilestoneStartAnalysisCorrect;
    S->PreviousLivingExpensesPaid = EndlessComponent->PreviousLivingExpensesPaid;
    S->PreviousAnalysisAttempts = EndlessComponent->PreviousAnalysisAttempts;
    S->PreviousAnalysisCorrect = EndlessComponent->PreviousAnalysisCorrect;
    S->bRetired = EndlessComponent->bRetired;
    S->PreviousNetWorth = EndlessComponent->PreviousNetWorth;
    S->PreviousKnowledge = EndlessComponent->PreviousKnowledge;
    S->PreviousOrdersExecuted = EndlessComponent->PreviousOrdersExecuted;
    S->PreviousPortfolioViews = EndlessComponent->PreviousPortfolioViews;
    S->PreviousUnpaidExpenses = EndlessComponent->PreviousUnpaidExpenses;
    S->PreviousForcedBurnouts = EndlessComponent->PreviousForcedBurnouts;
    S->PreviousScamAnswered = EndlessComponent->PreviousScamAnswered;
    S->PreviousScamGood = EndlessComponent->PreviousScamGood;
    S->PreviousScamBest = EndlessComponent->PreviousScamBest;
    S->PreviousExamAnswered = EndlessComponent->PreviousExamAnswered;
    S->PreviousExamPoints = EndlessComponent->PreviousExamPoints;
    S->PreviousExamMaxPoints = EndlessComponent->PreviousExamMaxPoints;
    S->LapHistory = EndlessComponent->LapHistory;

    S->Progress = EvaluationComponent->Progress;
    S->ExperienceLog = EvaluationComponent->ExperienceLog;
    S->ScamLog = EvaluationComponent->ScamLog;
    S->LearningExposureLog = EvaluationComponent->LearningExposureLog;
    S->KnowledgeExamLog = EvaluationComponent->KnowledgeExamLog;
    S->InvestmentLog = EvaluationComponent->InvestmentLog;
    S->StatusHistory = EvaluationComponent->StatusHistory;
    S->EvaluationSequenceCounter = EvaluationComponent->SequenceCounter;
    S->LastNewsTurn = EvaluationComponent->LastNewsTurn;
    S->bSessionStarted = EvaluationComponent->bSessionStarted;
    S->PendingSubmissionCache = EvaluationComponent->PendingSubmissionCache;
    for (const FName& Id : EvaluationComponent->ExposedConceptIds) S->ExposedConceptIds.Add(Id);

    S->ExposedConcepts = LearningComponent->ExposedConcepts;
    S->ActiveQuestionRows = LearningComponent->ActiveQuestionRows;
    S->CurrentExamIndex = LearningComponent->CurrentExamIndex;
    S->CurrentExamKnowledge = LearningComponent->CurrentExamKnowledge;
    S->ExamCorrectAnswers = LearningComponent->ExamCorrectAnswers;
    S->ExamPointsEarned = LearningComponent->ExamPointsEarned;
    S->ExamMaxPoints = LearningComponent->ExamMaxPoints;
    S->bExamActive = LearningComponent->bExamActive;
    S->bExamFinished = LearningComponent->bExamFinished;
    S->bExamRewardClaimed = LearningComponent->bExamRewardClaimed;
    S->PendingForLearning = LearningComponent->PendingForLearning;

    const bool bSaved = UGameplayStatics::SaveGameToSlot(S, Slot, 0);
    OutMessage = FText::FromString(bSaved ? TEXT("บันทึกการเล่นเรียบร้อย") : TEXT("SaveGameToSlot failed"));
    return bSaved;
}

bool AInvestoryCharacterBase::LoadCurrentRun(FString Slot, int32& OutBoardIndex,
    TArray<FName>& OutMarketIds, TArray<float>& OutMarketPrices, FText& OutMessage)
{
    OutBoardIndex = 0;
    OutMarketIds.Reset();
    OutMarketPrices.Reset();
    if (!StatusComponent || !InvestmentComponent || !TurnFlowComponent || !EvaluationComponent ||
        !LearningComponent || !EndlessComponent)
    {
        OutMessage = FText::FromString(TEXT("Load failed: missing required components."));
        return false;
    }
    if (Slot.IsEmpty()) Slot = TEXT("Investory_Run_0");
    Slot = FPaths::MakeValidFileName(Slot);
    const UInvestoryRunSaveGame* S = Cast<UInvestoryRunSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    if (!S || (S->Version != 2 && S->Version != 3 && S->Version != 4 && S->Version != 5) || S->LastCompletedLap < 1 || S->BoardIndex < 0 || S->BoardIndex > 32)
    {
        OutMessage = FText::FromString(TEXT("ไม่พบไฟล์บันทึกที่รองรับหรือข้อมูลรอบไม่ถูกต้อง"));
        return false;
    }
    if (TurnFlowComponent->IsTurnActive())
    {
        OutMessage = FText::FromString(TEXT("Load is only allowed while no turn is active."));
        return false;
    }

    // No gameplay rules are called while restoring: money, trades and milestones must not replay.
    StatusComponent->InitializeStatus(S->Money, S->Happiness, S->Knowledge);
    StatusComponent->KnowledgeGainedThisLap = S->KnowledgeGainedThisLap;
    InvestmentComponent->Positions = S->Positions;
    InvestmentComponent->PendingOrders = S->PendingOrders;
    InvestmentComponent->ReservedCash = S->ReservedCash;
    InvestmentComponent->LastKnownPrices = S->LastKnownPrices;
    PriceAnchors = S->PriceAnchors;
    RollCount = S->RollCount;

    TurnFlowComponent->TurnNumber = S->TurnNumber;
    TurnFlowComponent->CompletedMovesSinceMarketOpening = S->MovesSinceMarket;
    TurnFlowComponent->Phase = EInvestoryTurnPhase::Finished;
    TurnFlowComponent->bTurnActive = false;
    TurnFlowComponent->MarketActionsRemaining = 0;
    TurnFlowComponent->bMarketOpeningEventCheckedThisTurn = false;
    TurnFlowComponent->bMarketOpeningEventShown = false;
    TurnFlowComponent->bMarketOpeningEventInvestmentTile = false;

    EndlessComponent->LastCompletedLap = S->LastCompletedLap;
    EndlessComponent->CurrentMilestoneTier = S->MilestoneTier;
    EndlessComponent->CompletedMilestoneIds.Reset();
    if (S->Version >= 4)
    {
        EndlessComponent->CompletedMilestoneIds = S->CompletedMilestoneIds;
    }
    else
    {
        // Migrate sequential V2/V3 saves without re-granting old milestone rewards.
        const int32 PreviouslyPassed = FMath::Clamp(S->MilestoneTier - 1, 0, 8);
        for (int32 Tier = 1; Tier <= PreviouslyPassed; ++Tier)
        {
            FName Id;
            FText Title, Objective;
            EndlessComponent->GetMilestone(Tier, Id, Title, Objective);
            if (!Id.IsNone()) EndlessComponent->CompletedMilestoneIds.AddUnique(Id);
        }
    }
    // V5 repeatable milestones. Older save's completed goals migrate as one earned level.
    EndlessComponent->MilestoneCompletionCounts.Reset();
    EndlessComponent->MilestoneLastRewardRoll.Reset();
    if (S->Version >= 5)
    {
        EndlessComponent->MilestoneCompletionCounts = S->MilestoneCompletionCounts;
        EndlessComponent->MilestoneLastRewardRoll = S->MilestoneLastRewardRoll;
    }
    else
    {
        for (const FName& Id : EndlessComponent->CompletedMilestoneIds)
        {
            EndlessComponent->MilestoneCompletionCounts.Add(Id, 1);
            EndlessComponent->MilestoneLastRewardRoll.Add(Id, S->RollCount);
        }
    }
    EndlessComponent->SetComponentTickEnabled(!S->bRetired);
    EndlessComponent->MilestonesCleared = S->Version >= 5 ? S->MilestonesCleared : EndlessComponent->CompletedMilestoneIds.Num();
    EndlessComponent->FreeRestCredits = S->FreeRestCredits;
    EndlessComponent->bHasLivingExpenseDiscount = S->bHasLivingExpenseDiscount;
    EndlessComponent->LivingExpenseDiscountCredits = S->Version >= 5 ? S->LivingExpenseDiscountCredits : (S->bHasLivingExpenseDiscount ? 1 : 0);
    // Never restore old milestone penalties from V2 saves.
    EndlessComponent->RemainingSetbackRolls = 0;
    EndlessComponent->ConsecutiveMilestoneFailures = 0; // Parallel goals never penalize.
    EndlessComponent->FreeRestExpiryLap = S->Version >= 3 ? S->FreeRestExpiryLap : S->LastCompletedLap + 2;
    EndlessComponent->LivingDiscountExpiryLap = S->Version >= 3 ? S->LivingDiscountExpiryLap : S->LastCompletedLap + 2;
    EndlessComponent->bHasDeepNewsAnalysisUnlock = S->Version >= 3 && S->bHasDeepNewsAnalysisUnlock;
    EndlessComponent->MilestoneStartKnowledge = S->Version >= 3 ? S->MilestoneStartKnowledge : S->Knowledge;
    EndlessComponent->MilestoneStartPortfolioViews = S->Version >= 3 ? S->MilestoneStartPortfolioViews : S->Progress.PortfolioViews;
    EndlessComponent->MilestoneStartBuyExecuted = S->Version >= 3 ? S->MilestoneStartBuyExecuted : 0;
    EndlessComponent->MilestoneStartSellExecuted = S->Version >= 3 ? S->MilestoneStartSellExecuted : 0;
    EndlessComponent->LiquidityGoodLaps = S->Version >= 3 ? S->LiquidityGoodLaps : 0;
    EndlessComponent->bLiquidityPaidAtLeastOnce = S->Version >= 3 && S->bLiquidityPaidAtLeastOnce;
    EndlessComponent->AnalysisPracticeAnswers = S->Version >= 3 ? S->AnalysisPracticeAnswers : TMap<FName, bool>();
    EndlessComponent->AnalysisPracticeHistory = S->Version >= 3 ? S->AnalysisPracticeHistory : TArray<FInvestoryAnalysisPracticeRecord>();
    EndlessComponent->AnalysisPracticeCorrect = S->Version >= 3 ? S->AnalysisPracticeCorrect : 0;
    EndlessComponent->MilestoneStartAnalysisAttempts = S->Version >= 3 ? S->MilestoneStartAnalysisAttempts : 0;
    EndlessComponent->MilestoneStartAnalysisCorrect = S->Version >= 3 ? S->MilestoneStartAnalysisCorrect : 0;
    EndlessComponent->PreviousLivingExpensesPaid = S->Version >= 3 ? S->PreviousLivingExpensesPaid : S->Progress.LivingExpensePaidCount;
    EndlessComponent->PreviousAnalysisAttempts = S->Version >= 3 ? S->PreviousAnalysisAttempts : 0;
    EndlessComponent->PreviousAnalysisCorrect = S->Version >= 3 ? S->PreviousAnalysisCorrect : 0;
    EndlessComponent->bRecoveryMissionPending = false; // Parallel goals have no failure state.
    EndlessComponent->bRetired = S->bRetired;
    EndlessComponent->bAtLapBoundary = true;
    EndlessComponent->PreviousNetWorth = S->PreviousNetWorth;
    EndlessComponent->PreviousKnowledge = S->PreviousKnowledge;
    EndlessComponent->PreviousOrdersExecuted = S->PreviousOrdersExecuted;
    EndlessComponent->PreviousPortfolioViews = S->PreviousPortfolioViews;
    EndlessComponent->PreviousUnpaidExpenses = S->PreviousUnpaidExpenses;
    EndlessComponent->PreviousForcedBurnouts = S->PreviousForcedBurnouts;
    EndlessComponent->PreviousScamAnswered = S->PreviousScamAnswered;
    EndlessComponent->PreviousScamGood = S->PreviousScamGood;
    EndlessComponent->PreviousScamBest = S->PreviousScamBest;
    EndlessComponent->PreviousExamAnswered = S->PreviousExamAnswered;
    EndlessComponent->PreviousExamPoints = S->PreviousExamPoints;
    EndlessComponent->PreviousExamMaxPoints = S->PreviousExamMaxPoints;
    EndlessComponent->LapHistory = S->LapHistory;

    EvaluationComponent->Progress = S->Progress;
    EvaluationComponent->ExperienceLog = S->ExperienceLog;
    EvaluationComponent->ScamLog = S->ScamLog;
    EvaluationComponent->LearningExposureLog = S->LearningExposureLog;
    EvaluationComponent->KnowledgeExamLog = S->KnowledgeExamLog;
    EvaluationComponent->InvestmentLog = S->InvestmentLog;
    if (S->Version == 2)
    {
        for (const FInvestoryInvestmentRecord& Trade : S->InvestmentLog)
        {
            if (!Trade.bSuccess) continue;
            if (Trade.Side == EInvestoryOrderSide::Buy) ++EndlessComponent->MilestoneStartBuyExecuted;
            else if (Trade.Side == EInvestoryOrderSide::Sell) ++EndlessComponent->MilestoneStartSellExecuted;
        }
    }
    EvaluationComponent->StatusHistory = S->StatusHistory;
    EvaluationComponent->SequenceCounter = S->EvaluationSequenceCounter;
    EvaluationComponent->LastNewsTurn = S->LastNewsTurn;
    EvaluationComponent->bSessionStarted = S->bSessionStarted;
    EvaluationComponent->PendingSubmissionCache = S->PendingSubmissionCache;
    EvaluationComponent->ExposedConceptIds.Reset();
    for (const FName& Id : S->ExposedConceptIds) EvaluationComponent->ExposedConceptIds.Add(Id);

    LearningComponent->ExposedConcepts = S->ExposedConcepts;
    LearningComponent->ActiveQuestionRows = S->ActiveQuestionRows;
    LearningComponent->CurrentExamIndex = S->CurrentExamIndex;
    LearningComponent->CurrentExamKnowledge = S->CurrentExamKnowledge;
    LearningComponent->ExamCorrectAnswers = S->ExamCorrectAnswers;
    LearningComponent->ExamPointsEarned = S->ExamPointsEarned;
    LearningComponent->ExamMaxPoints = S->ExamMaxPoints;
    LearningComponent->bExamActive = S->bExamActive;
    LearningComponent->bExamFinished = S->bExamFinished;
    LearningComponent->bExamRewardClaimed = S->bExamRewardClaimed;
    LearningComponent->PendingForLearning = S->PendingForLearning;
    OutBoardIndex = S->BoardIndex;
    for (const TPair<FName,float>& P : S->LastKnownPrices)
    {
        OutMarketIds.Add(P.Key);
        OutMarketPrices.Add(P.Value);
    }
    if (AchievementComponent) AchievementComponent->LoadPermanentAchievements();
    OutMessage = FText::FromString(TEXT("กู้คืนข้อมูล C++ สำเร็จ: ต้องอัปเดตตำแหน่งตัวละครและราคาใน BP_GameState จาก OutBoardIndex และ OutMarketPrices ด้วย"));
    return true;
}
