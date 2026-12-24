#include "InvestoryEndlessComponent.h"
#include "InvestoryStatusComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryInvestmentComponent.h"
#include "InvestoryTurnFlowComponent.h"
#include "InvestoryCharacterBase.h"
#include "InvestoryAchievementComponent.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#define LOCTEXT_NAMESPACE "InvestoryEndless"

UInvestoryEndlessComponent::UInvestoryEndlessComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.25f; // Low-frequency rule check, not tied to a lap.
}

void UInvestoryEndlessComponent::ResetEndlessRun()
{
    LastCompletedLap = 0;
    bRetired = false;
    bAtLapBoundary = false;
    CurrentMilestoneTier = 1;
    CompletedMilestoneIds.Reset();
    MilestoneCompletionCounts.Reset();
    MilestoneLastRewardRoll.Reset();
    SetComponentTickEnabled(true);
    MilestonesCleared = 0;
    bRecoveryMissionPending = false;
    FreeRestCredits = 0;
    bHasLivingExpenseDiscount = false;
    LivingExpenseDiscountCredits = 0;
    RemainingSetbackRolls = 0;
    PreviousLivingExpensesPaid = 0;
    PreviousAnalysisAttempts = 0;
    PreviousAnalysisCorrect = 0;
    ConsecutiveMilestoneFailures = 0;
    FreeRestExpiryLap = 0;
    LivingDiscountExpiryLap = 0;
    bHasDeepNewsAnalysisUnlock = false;
    LiquidityGoodLaps = 0;
    bLiquidityPaidAtLeastOnce = false;
    AnalysisPracticeAnswers.Reset();
    AnalysisPracticeHistory.Reset();
    AnalysisPracticeCorrect = 0;
    MilestoneStartAnalysisAttempts = 0;
    MilestoneStartAnalysisCorrect = 0;
    LapHistory.Reset();

    const AActor* Owner = GetOwner();
    const UInvestoryStatusComponent* Status = Owner ? Owner->FindComponentByClass<UInvestoryStatusComponent>() : nullptr;
    const UInvestoryEvaluationComponent* Eval = Owner ? Owner->FindComponentByClass<UInvestoryEvaluationComponent>() : nullptr;
    PreviousKnowledge = Status ? Status->Knowledge : 10;
    MilestoneStartKnowledge = PreviousKnowledge;
    PreviousNetWorth = Status ? Status->Money : 20000.0f;
    PreviousOrdersExecuted = Eval ? Eval->GetProgress().OrdersExecuted : 0;
    PreviousPortfolioViews = Eval ? Eval->GetProgress().PortfolioViews : 0;
    PreviousUnpaidExpenses = Eval ? Eval->GetProgress().LivingExpenseUnpaidCount : 0;
    PreviousLivingExpensesPaid = Eval ? Eval->GetProgress().LivingExpensePaidCount : 0;
    PreviousForcedBurnouts = Eval ? Eval->GetProgress().ForceThroughBurnoutCount : 0;
    PreviousScamAnswered = Eval ? Eval->GetProgress().ScamAnswered : 0;
    PreviousScamGood = Eval ? Eval->GetProgress().ScamGood : 0;
    PreviousScamBest = Eval ? Eval->GetProgress().ScamBest : 0;
    PreviousExamAnswered = Eval ? Eval->GetProgress().FinalExamAnswered : 0;
    PreviousExamPoints = Eval ? Eval->GetProgress().FinalExamPointsEarned : 0.0f;
    PreviousExamMaxPoints = Eval ? Eval->GetProgress().FinalExamMaxPoints : 0.0f;
    MilestoneStartPortfolioViews = Eval ? Eval->GetProgress().PortfolioViews : 0;
    MilestoneStartBuyExecuted = 0;
    MilestoneStartSellExecuted = 0;
    if (Eval)
    {
        for (const FInvestoryInvestmentRecord& Trade : Eval->GetInvestmentRecords())
        {
            if (!Trade.bSuccess) continue;
            if (Trade.Side == EInvestoryOrderSide::Buy) ++MilestoneStartBuyExecuted;
            else if (Trade.Side == EInvestoryOrderSide::Sell) ++MilestoneStartSellExecuted;
        }
    }
}

void UInvestoryEndlessComponent::GetMilestone(int32 Tier, FName& OutId, FText& OutTitle, FText& OutObjective) const
{
    // Eight concurrent, repeatable tasks. Tier is a display order, not a prerequisite.
    // There are no milestone failure penalties and NO lap gate.
    switch (Tier)
    {
    case 1:
        OutId = TEXT("Foundation"); OutTitle = LOCTEXT("M1", "เริ่มต้นอย่างมั่นคง");
        OutObjective = LOCTEXT("D1", "ชำระค่าครองชีพสำเร็จอย่างน้อย 1 ครั้ง มีเงินสด ≥17,000 บาท และไม่เคยค้างค่าครองชีพ"); return;
    case 2:
        OutId = TEXT("Wellbeing"); OutTitle = LOCTEXT("M2", "ชีวิตที่สมดุล");
        OutObjective = LOCTEXT("D2", "ทอยสำเร็จอย่างน้อย 1 ครั้ง โดยมี Happiness ≥40 และไม่เคยฝืนเล่นขณะ Burnout"); return;
    case 3:
        OutId = TEXT("Learning"); OutTitle = LOCTEXT("M3", "สะสมความรู้");
        OutObjective = LOCTEXT("D3", "เพิ่ม Knowledge อย่างน้อย 5 คะแนนจากเริ่มเกม (หรือหากคะแนนเต็มใกล้ 100 ให้ผ่านกิจกรรมเรียนรู้)"); return;
    case 4:
        OutId = TEXT("FirstTrade"); OutTitle = LOCTEXT("M4", "ก้าวแรกของนักลงทุน");
        OutObjective = LOCTEXT("D4", "ซื้อหุ้นสำเร็จอย่างน้อย 1 ครั้ง พร้อมเหลือเงินสด ≥4,000 บาท"); return;
    case 5:
        OutId = TEXT("Liquidity"); OutTitle = LOCTEXT("M5", "ผู้รักษาสภาพคล่อง");
        OutObjective = LOCTEXT("D5", "ชำระค่าครองชีพสำเร็จสะสม 2 ครั้ง ไม่มีบิลค้าง และมีเงินสด ≥5,000 บาท"); return;
    case 6:
        OutId = TEXT("AnalysisPractice"); OutTitle = LOCTEXT("M6", "นักวิเคราะห์ความเสี่ยง");
        OutObjective = LOCTEXT("D6", "ทำแบบฝึกวิเคราะห์ต่างข้อกันอย่างน้อย 3 ข้อ และตอบถูกไม่ต่ำกว่า 2 ใน 3"); return;
    case 7:
        OutId = TEXT("InvestUnderstand"); OutTitle = LOCTEXT("M7", "ลงทุนอย่างเข้าใจ");
        OutObjective = LOCTEXT("D7", "ซื้อและขายหุ้นสำเร็จอย่างละ 1 ครั้ง พร้อมเปิดดูพอร์ตอย่างน้อย 1 ครั้ง"); return;
    case 8:
        OutId = TEXT("BalancedLife"); OutTitle = LOCTEXT("M8", "นักวางแผนชีวิต");
        OutObjective = LOCTEXT("D8", "มีเงินสด ≥5,000 บาท, Happiness ≥50, Knowledge ≥30 และเคยซื้อหุ้นสำเร็จ"); return;
    default: break;
    }

    OutId = NAME_None;
    OutTitle = FText::GetEmpty();
    OutObjective = FText::GetEmpty();
}

bool UInvestoryEndlessComponent::SubmitAnalysisPracticeAnswer(UDataTable* QuestionTable,
    FName QuestionId, int32 SelectedOption, bool& bOutCorrect, FText& OutExplanation)
{
    bOutCorrect = false;
    OutExplanation = FText::GetEmpty();
    if ((GetOwner() && !GetOwner()->HasAuthority()) ||
        !QuestionTable || QuestionId.IsNone() || bRetired ||
        SelectedOption < 1 || SelectedOption > 4)
        return false;

    const FInvestoryAnalysisPracticeRow* Row = QuestionTable->FindRow<FInvestoryAnalysisPracticeRow>(
        QuestionId, TEXT("INVESTORY Analysis Practice"));
    if (!Row || Row->CorrectOption < 1 || Row->CorrectOption > 4) return false;

    bOutCorrect = SelectedOption == Row->CorrectOption;
    OutExplanation = Row->Explanation;
    bool* PriorAnswer = AnalysisPracticeAnswers.Find(QuestionId);
    if (PriorAnswer)
    {
        // Revisit an incorrect answer after reading its feedback. Never farm extra credit.
        if (*PriorAnswer || !bOutCorrect) return false;
        *PriorAnswer = true;
    }
    else
    {
        AnalysisPracticeAnswers.Add(QuestionId, bOutCorrect);
    }
    FInvestoryAnalysisPracticeRecord Record;
    Record.QuestionId = QuestionId;
    Record.bCorrect = bOutCorrect;
    Record.bCorrection = PriorAnswer != nullptr;
    Record.LapAtAnswer = LastCompletedLap;
    AnalysisPracticeHistory.Add(Record);
    if (bOutCorrect) ++AnalysisPracticeCorrect;
    return true;
}

FText UInvestoryEndlessComponent::GetRecoveryGuidance() const
{
    if (!bRecoveryMissionPending) return FText::GetEmpty();
    return LOCTEXT("RecoveryGuide", "ยังไม่ผ่านเป้าหมายเดิม ไม่มีการหักเงินหรือความสุขเพิ่ม ลองกันเงินสด พักผ่อน หรือฝึกวิเคราะห์ในหน้า Knowledge & Learning แล้วลองอีกครั้ง");
}

void UInvestoryEndlessComponent::MarkContinuingAfterLap()
{
    if (LastCompletedLap >= FreeRestExpiryLap && FreeRestExpiryLap > 0)
    {
        FreeRestCredits = 0;
        FreeRestExpiryLap = 0;
    }
    if (LastCompletedLap >= LivingDiscountExpiryLap && LivingDiscountExpiryLap > 0)
    {
        bHasLivingExpenseDiscount = false;
        LivingExpenseDiscountCredits = 0;
        LivingDiscountExpiryLap = 0;
    }
    bAtLapBoundary = false;
}

FText UInvestoryEndlessComponent::GetNextMilestoneDescription() const
{
    return FText::Format(
        LOCTEXT("ConcurrentGoals", "Milestone เปิดพร้อมกันทั้ง 8 ภารกิจ: สำเร็จแล้ว {0}/8 (ไม่ต้องรอครบรอบ)"),
        FText::AsNumber(CompletedMilestoneIds.Num()));
}

EInvestoryEndlessEconomyPhase UInvestoryEndlessComponent::GetCurrentEconomyPhase() const
{
    // Rotate condition every two completed laps, never increase multipliers forever.
    switch ((LastCompletedLap / 2) % 4)
    {
    case 1: return EInvestoryEndlessEconomyPhase::RisingCosts;
    case 2: return EInvestoryEndlessEconomyPhase::Slowdown;
    case 3: return EInvestoryEndlessEconomyPhase::Recovery;
    default: return EInvestoryEndlessEconomyPhase::Stable;
    }
}

FText UInvestoryEndlessComponent::GetCurrentEconomyPhaseDescription() const
{
    switch (GetCurrentEconomyPhase())
    {
    case EInvestoryEndlessEconomyPhase::RisingCosts:
        return LOCTEXT("InflationCycle", "ค่าครองชีพตึงตัว: เหตุการณ์เสียเงินส่งผลเพิ่มขึ้นเล็กน้อย");
    case EInvestoryEndlessEconomyPhase::Slowdown:
        return LOCTEXT("SlowCycle", "เศรษฐกิจชะลอตัว: เงินรางวัลลดลงและผลเสียสูงขึ้นเล็กน้อย");
    case EInvestoryEndlessEconomyPhase::Recovery:
        return LOCTEXT("RecoverCycle", "เศรษฐกิจฟื้นตัว: เงินรางวัลเพิ่มขึ้นเล็กน้อยและผลเสียลดลง");
    default:
        return LOCTEXT("StableCycle", "เศรษฐกิจปกติ: ผลของเหตุการณ์อยู่ในระดับพื้นฐาน");
    }
}

FString UInvestoryEndlessComponent::GradeForScore(float Score) const
{
    if (Score >= 85.0f) return TEXT("A");
    if (Score >= 70.0f) return TEXT("B");
    if (Score >= 55.0f) return TEXT("C");
    if (Score >= 40.0f) return TEXT("D");
    return TEXT("F");
}

FInvestoryEndlessLapReport UInvestoryEndlessComponent::CompleteBoardLap(int32 CompletedLaps, float PortfolioMarketValue)
{
    FInvestoryEndlessLapReport Report;
    if (bRetired || CompletedLaps <= LastCompletedLap || CompletedLaps <= 0)
    {
        return Report; // Duplicate BP callbacks never give free salary or multiple rewards.
    }

    AActor* Owner = GetOwner();
    UInvestoryStatusComponent* Status = Owner ? Owner->FindComponentByClass<UInvestoryStatusComponent>() : nullptr;
    UInvestoryEvaluationComponent* Eval = Owner ? Owner->FindComponentByClass<UInvestoryEvaluationComponent>() : nullptr;
    UInvestoryTurnFlowComponent* Flow = Owner ? Owner->FindComponentByClass<UInvestoryTurnFlowComponent>() : nullptr;
    if (!Status || !Eval)
    {
        return Report;
    }

    // Disallow skipped lap numbers to prevent rewards caused by inconsistent BP lap counters.
    if (CompletedLaps != LastCompletedLap + 1)
    {
        return Report;
    }

    const FInvestoryPlayerProgress& P = Eval->GetProgress();
    const int32 NewTrades = FMath::Max(0, P.OrdersExecuted - PreviousOrdersExecuted);
    const int32 NewPortfolioViews = FMath::Max(0, P.PortfolioViews - PreviousPortfolioViews);
    const int32 NewUnpaid = FMath::Max(0, P.LivingExpenseUnpaidCount - PreviousUnpaidExpenses);
    const int32 NewForced = FMath::Max(0, P.ForceThroughBurnoutCount - PreviousForcedBurnouts);
    const int32 NewKnowledge = FMath::Max(0, Status->Knowledge - PreviousKnowledge);
    const int32 NewScamAnswers = FMath::Max(0, P.ScamAnswered - PreviousScamAnswered);
    const int32 NewScamGood = FMath::Max(0, P.ScamGood - PreviousScamGood);
    const int32 NewScamBest = FMath::Max(0, P.ScamBest - PreviousScamBest);
    const int32 NewPaid = FMath::Max(0, P.LivingExpensePaidCount - PreviousLivingExpensesPaid);
    int32 TotalBuyExecuted = 0;
    int32 TotalSellExecuted = 0;
    for (const FInvestoryInvestmentRecord& Trade : Eval->GetInvestmentRecords())
    {
        if (!Trade.bSuccess) continue;
        if (Trade.Side == EInvestoryOrderSide::Buy) ++TotalBuyExecuted;
        else if (Trade.Side == EInvestoryOrderSide::Sell) ++TotalSellExecuted;
    }
    const int32 NewAnalysisCorrect = FMath::Max(0, AnalysisPracticeCorrect - PreviousAnalysisCorrect);
    const int32 NewExamAnswers = FMath::Max(0, P.FinalExamAnswered - PreviousExamAnswered);
    const float NewExamEarned = FMath::Max(0.0f, P.FinalExamPointsEarned - PreviousExamPoints);
    const float NewExamMax = FMath::Max(0.0f, P.FinalExamMaxPoints - PreviousExamMaxPoints);
    const float Cash = FMath::Max(0.0f, Status->Money);
    const float Portfolio = FMath::Max(0.0f, PortfolioMarketValue);
    const float NetWorth = Cash + Portfolio;

    Report.bNewLap = true;
    Report.CompletedLap = CompletedLaps;
    RefreshConcurrentMilestones();
    Report.MilestoneTier = CompletedMilestoneIds.Num();
    Report.AnalysisAttemptsTotal = AnalysisPracticeAnswers.Num();
    Report.AnalysisCorrectTotal = AnalysisPracticeCorrect;
    Report.CashBeforeIncome = Cash;
    Report.PortfolioValue = Portfolio;
    Report.NetWorth = NetWorth;
    Report.Happiness = Status->Happiness;
    Report.Knowledge = Status->Knowledge;
    Report.KnowledgeGainedThisLap = NewKnowledge;
    Report.OrdersExecutedThisLap = NewTrades;
    Report.UnpaidExpensesThisLap = NewUnpaid;
    Report.ScamAnswersThisLap = NewScamAnswers;
    Report.ExamAnswersThisLap = NewExamAnswers;
    Report.MilestoneId = TEXT("ParallelMilestones");
    Report.MilestoneTitle = LOCTEXT("ConcurrentTitle", "Milestone ทั้ง 8 ภารกิจ");
    Report.MilestoneObjective = LOCTEXT("ConcurrentObjective", "สะสมความคืบหน้าและรับรางวัลทันทีเมื่อครบเงื่อนไข");
    Report.bMilestonePassed = CompletedMilestoneIds.Num() >= 8;
    Report.MilestonesClearedTotal = MilestonesCleared;

    // Separate per-lap scores: avoid cumulative nine-once investment achievements reaching 100 forever.
    // Financial: cash buffer (60%), wealth trend (40%), unpaid-expense penalty.
    Report.FinancialScore = FMath::Clamp(
        60.0f * FMath::Clamp(Cash / 5000.0f, 0.0f, 1.0f) +
        40.0f * FMath::Clamp((NetWorth - PreviousNetWorth + 1000.0f) / 2000.0f, 0.0f, 1.0f) -
        20.0f * NewUnpaid, 0.0f, 100.0f);
    // Knowledge: primary growth/status score + optional quality of Scam/Quiz outcomes this lap.
    // Skip absent topics rather than punishing a player for dice rolls that never hit the topic.
    const float GrowthTarget = Status->MaxKnowledgeGainPerLap <= 0 ? 4.f :
        FMath::Min(float(Status->MaxKnowledgeGainPerLap), PreviousKnowledge >= 90 ? 1.f : (PreviousKnowledge >= 70 ? 2.f : 4.f));
    const float GrowthKnowledgeScore = FMath::Clamp(
        70.0f * FMath::Clamp(static_cast<float>(Status->Knowledge) / 70.0f, 0.0f, 1.0f) +
        30.0f * FMath::Clamp(static_cast<float>(NewKnowledge) / GrowthTarget, 0.0f, 1.0f), 0.0f, 100.0f);
    float KnowledgeWeighted = GrowthKnowledgeScore * 0.50f;
    float KnowledgeWeightSum = 0.50f;
    if (NewScamAnswers > 0)
    {
        const float ScamQuality = FMath::Clamp(
            (NewScamBest + NewScamGood * 0.6f) * 100.0f / static_cast<float>(NewScamAnswers), 0.0f, 100.0f);
        KnowledgeWeighted += 0.20f * ScamQuality;
        KnowledgeWeightSum += 0.20f;
    }
    if (NewExamMax > KINDA_SMALL_NUMBER && NewExamAnswers > 0)
    {
        KnowledgeWeighted += 0.30f * FMath::Clamp(NewExamEarned * 100.0f / NewExamMax, 0.0f, 100.0f);
        KnowledgeWeightSum += 0.30f;
    }
    Report.KnowledgeScore = FMath::Clamp(KnowledgeWeighted / KnowledgeWeightSum, 0.0f, 100.0f);
    Report.WellbeingScore = FMath::Clamp(
        70.0f * FMath::Clamp(static_cast<float>(Status->Happiness) / 70.0f, 0.0f, 1.0f) +
        30.0f * FMath::Clamp(1.0f - 0.50f * NewForced, 0.0f, 1.0f), 0.0f, 100.0f);
    Report.InvestmentScore = FMath::Clamp(
        70.0f * FMath::Clamp(static_cast<float>(NewTrades) / 2.0f, 0.0f, 1.0f) +
        (NewPortfolioViews > 0 ? 30.0f : 0.0f), 0.0f, 100.0f);
    Report.RoundScore = FMath::Clamp(
        Report.FinancialScore * 0.25f + Report.KnowledgeScore * 0.30f +
        Report.WellbeingScore * 0.20f + Report.InvestmentScore * 0.25f, 0.0f, 100.0f);

    float RollingTotal = Report.RoundScore;
    int32 RollingCount = 1;
    for (int32 Index = LapHistory.Num() - 1; Index >= 0 && RollingCount < 3; --Index)
    {
        RollingTotal += LapHistory[Index].RoundScore;
        ++RollingCount;
    }
    Report.RollingThreeRoundScore = RollingTotal / static_cast<float>(RollingCount);
    Report.RoundGrade = GradeForScore(Report.RoundScore);

    // Milestones are evaluated independently by RefreshConcurrentMilestones(),
    // not here. Completing a lap only records grades, pays regular income and offers retirement.
    Report.bRecoverySuggested = false;
    Report.Consequence = LOCTEXT("ConcurrentStatus", "Milestone ทั้ง 8 ภารกิจทำได้พร้อมกันและรับรางวัลทันที");
    Report.MilestonesClearedTotal = MilestonesCleared;

    // Assess goal BEFORE salary, then give the recurring budget at the start of the next lap.
    // Preserve support near starting wealth. Include shares so moving cash to
    // the portfolio does not restore the higher allowance.
    const float WealthFactor = FMath::Clamp((NetWorth - 20000.f) / 10000.f, 0.f, 1.f);
    Report.LapIncomeGranted = FMath::RoundToFloat(FMath::Max(0.f, IncomePerCompletedLap) * (1.f - WealthFactor + 0.65f * FMath::Clamp((18000.f-NetWorth) / 5000.f, 0.f, 1.f)));
    if (Report.LapIncomeGranted > 0.0f)
    {
        Status->ChangeMoney(Report.LapIncomeGranted);
    }

    LastCompletedLap = CompletedLaps;
    bAtLapBoundary = true;
    PreviousNetWorth = NetWorth;
    PreviousKnowledge = Status->Knowledge;
    PreviousOrdersExecuted = P.OrdersExecuted;
    PreviousPortfolioViews = P.PortfolioViews;
    PreviousUnpaidExpenses = P.LivingExpenseUnpaidCount;
    PreviousLivingExpensesPaid = P.LivingExpensePaidCount;
    PreviousAnalysisAttempts = AnalysisPracticeAnswers.Num();
    PreviousAnalysisCorrect = AnalysisPracticeCorrect;
    PreviousForcedBurnouts = P.ForceThroughBurnoutCount;
    PreviousScamAnswered = P.ScamAnswered;
    PreviousScamGood = P.ScamGood;
    PreviousScamBest = P.ScamBest;
    PreviousExamAnswered = P.FinalExamAnswered;
    PreviousExamPoints = P.FinalExamPointsEarned;
    PreviousExamMaxPoints = P.FinalExamMaxPoints;
    Status->ResetKnowledgeGainForNewLap();
    Eval->SetTurnContext(Flow ? Flow->GetTurnNumber() : P.CurrentTurn, CompletedLaps + 1);
    LapHistory.Add(Report);
    if (bAutoExportLapReports)
    {
        FString IgnoredPath;
        ExportLapReportsCsv(IgnoredPath);
    }
    OnEndlessLapCompleted.Broadcast(Report);
    return Report;
}

FInvestoryEndlessFinalReport UInvestoryEndlessComponent::GetCumulativeReport() const
{
    FInvestoryEndlessFinalReport R;
    R.TotalLaps = LastCompletedLap;
    R.MilestonesCleared = MilestonesCleared;
    R.CumulativeGrade = TEXT("F");
    float Sum = 0.f;
    for (const FInvestoryEndlessLapReport& Lap : LapHistory)
    {
        Sum += Lap.RoundScore;
        R.BestScore = FMath::Max(R.BestScore, Lap.RoundScore);
    }
    if (!LapHistory.IsEmpty())
    {
        R.AverageScore = Sum / LapHistory.Num();
        R.LastThreeAverage = LapHistory.Last().RollingThreeRoundScore;
        R.CumulativeGrade = GradeForScore(R.AverageScore);
    }
    if (const AActor* Owner = GetOwner())
    {
        if (const UInvestoryStatusComponent* Status = Owner->FindComponentByClass<UInvestoryStatusComponent>())
            R.CurrentCash = FMath::Max(0.f, Status->Money);
        if (const UInvestoryInvestmentComponent* Inv = Owner->FindComponentByClass<UInvestoryInvestmentComponent>())
            R.CurrentPortfolioValue = Inv->GetTotalPortfolioMarketValue();
    }
    R.CurrentNetWorth = R.CurrentCash + R.CurrentPortfolioValue;
    return R;
}

bool UInvestoryEndlessComponent::TryRetireAfterLap(FInvestoryEndlessFinalReport& OutReport)
{
    OutReport = GetCumulativeReport();
    if (bRetired || !bAtLapBoundary || LastCompletedLap <= 0) return false;
    bRetired = true;
    return true;
}

float UInvestoryEndlessComponent::ConsumeLivingExpenseDiscount()
{
    if (!HasLivingExpenseDiscount()) return 0.0f;
    if (LivingExpenseDiscountCredits > 0) --LivingExpenseDiscountCredits;
    bHasLivingExpenseDiscount = LivingExpenseDiscountCredits > 0;
    if (!bHasLivingExpenseDiscount) LivingDiscountExpiryLap = 0;
    return FMath::Min(200.0f, FMath::Max(0.0f, LivingExpenseDiscountAmount));
}

bool UInvestoryEndlessComponent::ConsumeFreeRestCredit()
{
    if (GetFreeRestCredits() <= 0) return false;
    --FreeRestCredits;
    if (FreeRestCredits <= 0) FreeRestExpiryLap = 0;
    return true;
}

int32 UInvestoryEndlessComponent::ConsumeSetbackOnSuccessfulRoll(int32 CurrentHappiness)
{
    // Legacy Blueprint call is intentionally harmless under no-penalty Final rules.
    if (RemainingSetbackRolls <= 0) return 0;
    RemainingSetbackRolls = 0;
    return 0;
}

bool UInvestoryEndlessComponent::ExportLapReportsCsv(FString& OutPath) const
{
    OutPath.Reset();
    const AActor* Owner = GetOwner();
    const UInvestoryEvaluationComponent* Eval = Owner ? Owner->FindComponentByClass<UInvestoryEvaluationComponent>() : nullptr;
    FString Session = Eval ? Eval->GetProgress().SessionId : TEXT("Local");
    Session = FPaths::MakeValidFileName(Session);
    if (Session.IsEmpty()) Session = TEXT("Local");
    const FString Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("InvestoryEvaluation"), Session);
    if (!IFileManager::Get().MakeDirectory(*Folder, true)) return false;
    OutPath = FPaths::Combine(Folder, TEXT("endless_laps.csv"));

    FString Csv = TEXT("lap,tier,milestone,passed,recovery,cash_before_income,portfolio,net_worth,income,happiness,knowledge,knowledge_gained,trades,unpaid,scam_answers,exam_answers,financial_score,knowledge_score,wellbeing_score,investment_score,round_score,rolling_3_round_score,grade,milestones_cleared_total,analysis_attempts_total,analysis_correct_total,reward_id\n");
    for (const FInvestoryEndlessLapReport& R : LapHistory)
    {
        Csv += FString::Printf(TEXT("%d,%d,%s,%d,%d,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s,%d,%d,%d,%s\n"),
            R.CompletedLap, R.MilestoneTier, *R.MilestoneId.ToString(), R.bMilestonePassed ? 1 : 0, R.bRecoverySuggested ? 1 : 0,
            R.CashBeforeIncome, R.PortfolioValue, R.NetWorth, R.LapIncomeGranted, R.Happiness, R.Knowledge,
            R.KnowledgeGainedThisLap, R.OrdersExecutedThisLap, R.UnpaidExpensesThisLap,
            R.ScamAnswersThisLap, R.ExamAnswersThisLap,
            R.FinancialScore, R.KnowledgeScore, R.WellbeingScore, R.InvestmentScore,
            R.RoundScore, R.RollingThreeRoundScore, *R.RoundGrade,
            R.MilestonesClearedTotal, R.AnalysisAttemptsTotal, R.AnalysisCorrectTotal, *R.RewardId.ToString());
    }
    const bool bLapSaved = FFileHelper::SaveStringToFile(
        Csv, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FString AnalysisCsv = TEXT("question_id,correct,correction,lap_at_answer\n");
    for (const FInvestoryAnalysisPracticeRecord& A : AnalysisPracticeHistory)
    {
        AnalysisCsv += FString::Printf(TEXT("%s,%d,%d,%d\n"),
            *A.QuestionId.ToString(), A.bCorrect ? 1 : 0, A.bCorrection ? 1 : 0, A.LapAtAnswer);
    }
    const bool bAnalysisSaved = FFileHelper::SaveStringToFile(
        AnalysisCsv, *FPaths::Combine(Folder, TEXT("analysis_practice.csv")),
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    return bLapSaved && bAnalysisSaved;
}


void UInvestoryEndlessComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    RefreshConcurrentMilestones();
}

TArray<FInvestoryMilestoneView> UInvestoryEndlessComponent::GetMilestoneCatalog() const
{
    TArray<FInvestoryMilestoneView> Items;
    const AActor* Owner = GetOwner();
    const UInvestoryStatusComponent* Status = Owner ? Owner->FindComponentByClass<UInvestoryStatusComponent>() : nullptr;
    const UInvestoryEvaluationComponent* Eval = Owner ? Owner->FindComponentByClass<UInvestoryEvaluationComponent>() : nullptr;
    const AInvestoryCharacterBase* Player = Cast<AInvestoryCharacterBase>(Owner);
    // GetProgress() returns by value; keep a local snapshot rather than taking
    // the address of the temporary return value (MSVC C2102).
    const FInvestoryPlayerProgress ProgressSnapshot = Eval ? Eval->GetProgress() : FInvestoryPlayerProgress{};
    const FInvestoryPlayerProgress* P = Eval ? &ProgressSnapshot : nullptr;
    const float Cash = Status ? Status->Money : 0.f;
    const int32 Hap = Status ? Status->Happiness : 0;
    const int32 Knowledge = Status ? Status->Knowledge : 0;
    const int32 Paid = P ? P->LivingExpensePaidCount : 0;
    const int32 SafeDecisions = P ? P->ScamGood + P->ScamBest : 0;
    const int32 Views = P ? P->PortfolioViews : 0;
    const int32 Rolls = Player ? Player->RollCount : 0;
    const int32 AnalysisAttempts = AnalysisPracticeAnswers.Num();
    const int32 AnalysisCorrect = AnalysisPracticeCorrect;
    int32 Buys = 0, Sells = 0;
    if (Eval)
    {
        for (const FInvestoryInvestmentRecord& Trade : Eval->GetInvestmentRecords())
        {
            if (!Trade.bSuccess) continue;
            if (Trade.Side == EInvestoryOrderSide::Buy) ++Buys;
            if (Trade.Side == EInvestoryOrderSide::Sell) ++Sells;
        }
    }

    for (int32 Tier = 1; Tier <= 8; ++Tier)
    {
        FInvestoryMilestoneView V;
        V.DisplayOrder = Tier;
        GetMilestone(Tier, V.Id, V.Title, V.Objective);
        const int32 Done = FMath::Max(0, MilestoneCompletionCounts.FindRef(V.Id));
        const int32 L = FMath::Min(Done, 100000); // bounded arithmetic, not a reward cap
        V.CompletionCount = Done;
        V.CurrentLevel = Done + 1;
        V.bCompleted = Done > 0; // historical badge; Progress describes NEXT level
        V.Progress = 0;
        V.Target = 1;
        // Scaling is per goal. Never increase the payout amount.
        switch (Tier)
        {
        case 1:
        {
            const int32 NeededPaid = 1 + L;
            const float NeededCash = 17000.f + 8000.f * L;
            V.Target = 2;
            V.Progress = (Paid >= NeededPaid ? 1 : 0) + (Cash >= NeededCash ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("ชำระค่าครองชีพสะสมอย่างน้อย %d ครั้ง และมีเงินสดอย่างน้อย %.0f บาท"), NeededPaid, NeededCash));
            V.RewardId = TEXT("LivingDiscount");
            V.RewardDescription = LOCTEXT("RepeatReward1", "คูปองลดค่าครองชีพ 200 บาท (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 2:
        {
            const int32 NeedRolls = 4 + L * 8;
            const int32 NeedHap = FMath::Min(75, 40 + 5 * L);
            V.Target = 2;
            V.Progress = (Rolls >= NeedRolls ? 1 : 0) + (Hap >= NeedHap ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("ทอยสะสมอย่างน้อย %d ครั้ง และมี Happiness อย่างน้อย %d"), NeedRolls, NeedHap));
            V.RewardId = TEXT("FreeRest");
            V.RewardDescription = LOCTEXT("RepeatReward2", "คูปองพักฟรี 1 ครั้ง (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 3:
        {
            const int32 Start = FMath::Clamp(MilestoneStartKnowledge,0,100);
            const int32 GrowthLevels = (FMath::Max(0,95-Start)+4)/5;
            if (L < GrowthLevels)
            {
                V.Target = FMath::Min(95, Start + 5*(L+1));
                V.Progress = Knowledge;
                V.Objective = FText::FromString(FString::Printf(TEXT("สะสมความรู้ให้ถึง %d คะแนน"),V.Target));
            }
            else
            {
                const int32 Needed = 2*(L-GrowthLevels+1);
                V.Target = 2;
                V.Progress = (Knowledge >= 95 ? 1 : 0) + (AnalysisCorrect + SafeDecisions >= Needed ? 1 : 0);
                V.Objective = FText::FromString(FString::Printf(TEXT("ความรู้ 95 ขึ้นไป และสะสมคำตอบถูกจากแบบฝึกหรือรับมือมิจฉาชีพได้ดีรวม %d ข้อ"),Needed));
            }
            V.RewardId = TEXT("LivingDiscount");
            V.RewardDescription = LOCTEXT("RepeatReward3", "คูปองลดค่าครองชีพ 200 บาท (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 4:
        {
            const int32 NeededBuys = 1 + 2*L;
            const float NeededCash = FMath::Min(12000.f, 4000.f + 2000.f * L);
            V.Target = 2;
            V.Progress = (Buys >= NeededBuys ? 1 : 0) + (Cash >= NeededCash ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("ซื้อหุ้นสำเร็จสะสม %d ครั้ง และเหลือเงินสดอย่างน้อย %.0f บาท"), NeededBuys, NeededCash));
            V.RewardId = TEXT("FreeRest");
            V.RewardDescription = LOCTEXT("RepeatReward4", "คูปองพักฟรี 1 ครั้ง (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 5:
        {
            const int32 NeededPaid = 2 + 2 * L;
            const float NeededCash = FMath::Min(15000.f, 5000.f + 2500.f * L);
            V.Target = 2;
            V.Progress = (Paid >= NeededPaid ? 1 : 0) + (Cash >= NeededCash ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("ชำระค่าครองชีพสะสม %d ครั้ง และเงินสดอย่างน้อย %.0f บาท"), NeededPaid, NeededCash));
            V.RewardId = TEXT("LivingDiscount");
            V.RewardDescription = LOCTEXT("RepeatReward5", "คูปองลดค่าครองชีพ 200 บาท (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 6:
        {
            const int32 NeedAttempts = 3 + L * 3;
            const int32 NeedCorrect = 2 + L * 2;
            const bool bPracticePass = AnalysisAttempts >= NeedAttempts &&
                AnalysisCorrect >= NeedCorrect && AnalysisCorrect * 3 >= AnalysisAttempts * 2;
            // A second path stays open even when the practice pool runs out.
            V.Target = NeedAttempts;
            V.Progress = bPracticePass ? V.Target : FMath::Max(SafeDecisions,
                FMath::Min(AnalysisCorrect, V.Target - 1));
            if (NeedAttempts <= 12)
                V.Objective = FText::FromString(FString::Printf(TEXT("ทำแบบฝึก %d ข้อขึ้นไป ถูกอย่างน้อย 2 ใน 3 หรือรับมือมิจฉาชีพได้ดีสะสม %d ครั้ง"),NeedAttempts,NeedAttempts));
            else
                V.Objective = FText::FromString(FString::Printf(TEXT("รับมือมิจฉาชีพระดับดีหรือดีที่สุดสะสม %d ครั้ง"),NeedAttempts));
            // Deep analysis is permanently unlocked the first time; repeat levels always award the same consumable.
            V.RewardId = TEXT("LivingDiscount");
            V.RewardDescription = LOCTEXT("RepeatReward6", "คูปองลดค่าครองชีพ 200 บาท (และปลดล็อกบทวิเคราะห์ข่าวเมื่อผ่านครั้งแรก)");
            break;
        }
        case 7:
        {
            const int32 NeedTrades = 1 + 2*L;
            V.Target = 3;
            V.Progress = (Buys >= NeedTrades ? 1 : 0) + (Sells >= NeedTrades ? 1 : 0) + (Views >= NeedTrades || SafeDecisions >= 2*NeedTrades ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("ซื้อและขายอย่างละ %d ครั้ง พร้อมดูพอร์ต %d ครั้ง หรือรับมือมิจฉาชีพได้ดี %d ครั้งแทนการดูพอร์ต"), NeedTrades, NeedTrades, 2*NeedTrades));
            V.RewardId = TEXT("LivingDiscount");
            V.RewardDescription = LOCTEXT("RepeatReward7", "คูปองลดค่าครองชีพ 200 บาท (หนึ่งใบต่อครั้ง)");
            break;
        }
        case 8:
        {
            const float NeedCash = FMath::Min(20000.f, 5000.f + 5000.f * L);
            const int32 NeedHap = FMath::Min(75, 40 + 3 * L);
            const int32 NeedKnowledge = FMath::Min(90, 30 + 5 * L);
            const int32 NeedBuys = 1 + L;
            V.Target = 4;
            V.Progress = (Cash >= NeedCash ? 1 : 0) + (Hap >= NeedHap ? 1 : 0) +
                (Knowledge >= NeedKnowledge ? 1 : 0) + (Buys >= NeedBuys ? 1 : 0);
            V.Objective = FText::FromString(FString::Printf(TEXT("มีเงินสดอย่างน้อย %.0f บาท, Happiness %d, Knowledge %d และซื้อหุ้นสำเร็จสะสม %d ครั้ง"), NeedCash, NeedHap, NeedKnowledge, NeedBuys));
            V.RewardId = TEXT("FreeRest");
            V.RewardDescription = LOCTEXT("RepeatReward8", "คูปองพักฟรี 1 ครั้ง (หนึ่งใบต่อครั้ง)");
            break;
        }
        default: break;
        }
        V.Progress = FMath::Clamp(V.Progress, 0, V.Target);
        V.ProgressText = FText::FromString(FString::Printf(TEXT("%d/%d"), V.Progress, V.Target));
        Items.Add(V);
    }
    return Items;
}

void UInvestoryEndlessComponent::RefreshConcurrentMilestones()
{
    AActor* Owner = GetOwner();
    if (!Owner || !Owner->HasAuthority() || bRetired) return;
    UInvestoryStatusComponent* Status = Owner->FindComponentByClass<UInvestoryStatusComponent>();
    UInvestoryEvaluationComponent* Eval = Owner->FindComponentByClass<UInvestoryEvaluationComponent>();
    AInvestoryCharacterBase* Player = Cast<AInvestoryCharacterBase>(Owner);
    if (!Status || !Eval || Eval->GetProgress().SessionId.IsEmpty() || !Player) return;

    const TArray<FInvestoryMilestoneView> Goals = GetMilestoneCatalog();
    bool bAnyUnlocked = false;
    for (const FInvestoryMilestoneView& V : Goals)
    {
        if (V.Progress < V.Target || V.Id.IsNone()) continue;
        // Prevent an already satisfied condition from paying again on each 0.25s Tick.
        // Each level can be earned only once per successful roll; completed count is stored in SaveGame.
        const int32 CurrentRoll = Player->RollCount;
        if (const int32* LastRoll = MilestoneLastRewardRoll.Find(V.Id))
        {
            if (*LastRoll == CurrentRoll) continue;
        }
        MilestoneLastRewardRoll.Add(V.Id, CurrentRoll);
        MilestoneCompletionCounts.FindOrAdd(V.Id) += 1;
        CompletedMilestoneIds.AddUnique(V.Id);
        ++MilestonesCleared; // Cumulative successful milestone levels, not unique IDs.
        bAnyUnlocked = true;

        if (V.RewardId == TEXT("FreeRest"))
        {
            FreeRestCredits = FMath::Min(GetFreeRestCredits() + 1, 10000);
            FreeRestExpiryLap = LastCompletedLap + 2;
        }
        else if (V.RewardId == TEXT("LivingDiscount"))
        {
            LivingExpenseDiscountCredits = FMath::Min((HasLivingExpenseDiscount() ? LivingExpenseDiscountCredits : 0) + 1, 10000);
            bHasLivingExpenseDiscount = true;
            LivingDiscountExpiryLap = LastCompletedLap + 2;
        }
        if (V.Id == TEXT("AnalysisPractice")) bHasDeepNewsAnalysisUnlock = true;
        OnMilestoneUnlocked.Broadcast(V.Id, V.RewardId);
    }

    if (!bAnyUnlocked) return;
    CurrentMilestoneTier = CompletedMilestoneIds.Num() + 1; // Legacy display-only field.
    if (UInvestoryAchievementComponent* Ach = Owner->FindComponentByClass<UInvestoryAchievementComponent>())
        Ach->EvaluateLiveMilestoneProgress(Eval->GetProgress(), MilestonesCleared);
}

#undef LOCTEXT_NAMESPACE
