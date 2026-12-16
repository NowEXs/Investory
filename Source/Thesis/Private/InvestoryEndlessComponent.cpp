#include "InvestoryEndlessComponent.h"
#include "InvestoryStatusComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryInvestmentComponent.h"
#include "InvestoryTurnFlowComponent.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#define LOCTEXT_NAMESPACE "InvestoryEndless"

UInvestoryEndlessComponent::UInvestoryEndlessComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UInvestoryEndlessComponent::ResetEndlessRun()
{
    LastCompletedLap = 0;
    bRetired = false;
    bAtLapBoundary = false;
    CurrentMilestoneTier = 1;
    MilestonesCleared = 0;
    bRecoveryMissionPending = false;
    FreeRestCredits = 0;
    bHasLivingExpenseDiscount = false;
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
    // Eight one-time ladder levels, followed by an endless rotating challenge pool.
    // Each tier only advances when it passes. There are NO fail penalties.
    switch (Tier)
    {
    case 1:
        OutId = TEXT("Foundation"); OutTitle = LOCTEXT("M1", "เริ่มต้นอย่างมั่นคง");
        OutObjective = LOCTEXT("D1", "มีเงินสดอย่างน้อย 17,000 บาท และไม่ค้างค่าครองชีพในรอบนี้"); return;
    case 2:
        OutId = TEXT("Wellbeing"); OutTitle = LOCTEXT("M2", "ชีวิตที่สมดุล");
        OutObjective = LOCTEXT("D2", "Happiness อย่างน้อย 40 และไม่ฝืนเล่นขณะ Burnout ในรอบนี้"); return;
    case 3:
        OutId = TEXT("Learning"); OutTitle = LOCTEXT("M3", "สะสมความรู้");
        OutObjective = LOCTEXT("D3", "Knowledge เพิ่มสุทธิ 5 คะแนนจากเริ่มภารกิจ หรือถ้า Knowledge 95 ขึ้นไปให้ผ่านกิจกรรมเรียนรู้ที่สำเร็จ"); return;
    case 4:
        OutId = TEXT("FirstTrade"); OutTitle = LOCTEXT("M4", "ก้าวแรกของนักลงทุน");
        OutObjective = LOCTEXT("D4", "ซื้อหุ้นสำเร็จหลังเริ่ม Milestone และมีเงินสดอย่างน้อย 4,000 บาท"); return;
    case 5:
        OutId = TEXT("Liquidity"); OutTitle = LOCTEXT("M5", "ผู้รักษาสภาพคล่อง");
        OutObjective = LOCTEXT("D5", "เงินสดอย่างน้อย 5,000 บาท ไม่ค้างค่าครองชีพ 2 รอบติด และชำระบิลอย่างน้อย 1 ครั้ง"); return;
    case 6:
        OutId = TEXT("AnalysisPractice"); OutTitle = LOCTEXT("M6", "นักวิเคราะห์ความเสี่ยง");
        OutObjective = LOCTEXT("D6", "ทำแบบฝึกวิเคราะห์ต่างข้อกันอย่างน้อย 3 ข้อ และตอบถูกไม่ต่ำกว่า 2 ใน 3"); return;
    case 7:
        OutId = TEXT("InvestUnderstand"); OutTitle = LOCTEXT("M7", "ลงทุนอย่างเข้าใจ");
        OutObjective = LOCTEXT("D7", "ซื้อและขายหุ้นสำเร็จอย่างละ 1 ครั้ง และเปิดดูพอร์ต หลังเริ่ม Milestone นี้"); return;
    case 8:
        OutId = TEXT("BalancedLife"); OutTitle = LOCTEXT("M8", "นักวางแผนชีวิต");
        OutObjective = LOCTEXT("D8", "ทำคะแนนรวมอย่างน้อย 70 ได้ 2 ครั้งใน 3 รอบล่าสุด"); return;
    default: break;
    }

    switch ((FMath::Max(9, Tier) - 9) % 4)
    {
    case 0:
        OutId = TEXT("ChallengeLiquidity"); OutTitle = LOCTEXT("C1", "Challenge: สำรองเงิน");
        OutObjective = LOCTEXT("CD1", "จบรอบด้วยเงินสดอย่างน้อย 5,000 บาท โดยไม่ค้างค่าครองชีพ"); break;
    case 1:
        OutId = TEXT("ChallengeWellbeing"); OutTitle = LOCTEXT("C2", "Challenge: สุขภาวะ");
        OutObjective = LOCTEXT("CD2", "จบรอบด้วย Happiness อย่างน้อย 45 โดยไม่ฝืน Burnout"); break;
    case 2:
        OutId = TEXT("ChallengeKnowledge"); OutTitle = LOCTEXT("C3", "Challenge: เรียนรู้ต่อเนื่อง");
        OutObjective = LOCTEXT("CD3", "เพิ่ม Knowledge อย่างน้อย 1 คะแนน หรือทำแบบฝึกวิเคราะห์ถูก 1 ข้อในรอบนี้"); break;
    default:
        OutId = TEXT("ChallengeInvest"); OutTitle = LOCTEXT("C4", "Challenge: ทบทวนพอร์ต");
        OutObjective = LOCTEXT("CD4", "เปิดดูพอร์ตหรือทำรายการหุ้นสำเร็จอย่างน้อย 1 ครั้งในรอบนี้"); break;
    }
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
        LivingDiscountExpiryLap = 0;
    }
    bAtLapBoundary = false;
}

FText UInvestoryEndlessComponent::GetNextMilestoneDescription() const
{
    FName Id;
    FText Title, Description;
    GetMilestone(CurrentMilestoneTier, Id, Title, Description);
    return FText::Format(LOCTEXT("NextGoal", "{0}: {1}"), Title, Description);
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
    Report.MilestoneTier = CurrentMilestoneTier;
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
    GetMilestone(CurrentMilestoneTier, Report.MilestoneId, Report.MilestoneTitle, Report.MilestoneObjective);

    // Separate per-lap scores: avoid cumulative nine-once investment achievements reaching 100 forever.
    // Financial: cash buffer (60%), wealth trend (40%), unpaid-expense penalty.
    Report.FinancialScore = FMath::Clamp(
        60.0f * FMath::Clamp(Cash / 5000.0f, 0.0f, 1.0f) +
        40.0f * FMath::Clamp((NetWorth - PreviousNetWorth + 1000.0f) / 2000.0f, 0.0f, 1.0f) -
        20.0f * NewUnpaid, 0.0f, 100.0f);
    // Knowledge: primary growth/status score + optional quality of Scam/Quiz outcomes this lap.
    // Skip absent topics rather than punishing a player for dice rolls that never hit the topic.
    const float GrowthKnowledgeScore = FMath::Clamp(
        70.0f * FMath::Clamp(static_cast<float>(Status->Knowledge) / 70.0f, 0.0f, 1.0f) +
        30.0f * FMath::Clamp(static_cast<float>(NewKnowledge) / 4.0f, 0.0f, 1.0f), 0.0f, 100.0f);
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

    if (Report.MilestoneId == TEXT("Foundation"))
        Report.bMilestonePassed = Cash >= 17000.0f && NewUnpaid == 0;
    else if (Report.MilestoneId == TEXT("Wellbeing"))
        Report.bMilestonePassed = Status->Happiness >= 40 && NewForced == 0;
    else if (Report.MilestoneId == TEXT("Learning"))
        Report.bMilestonePassed = Status->Knowledge - MilestoneStartKnowledge >= 5 ||
            (Status->Knowledge >= 95 && (NewScamBest > 0 || NewExamEarned > KINDA_SMALL_NUMBER || NewAnalysisCorrect > 0));
    else if (Report.MilestoneId == TEXT("FirstTrade"))
        Report.bMilestonePassed = TotalBuyExecuted > MilestoneStartBuyExecuted && Cash >= 4000.0f;
    else if (Report.MilestoneId == TEXT("Liquidity"))
    {
        LiquidityGoodLaps = NewUnpaid == 0 ? LiquidityGoodLaps + 1 : 0;
        if (NewUnpaid > 0) bLiquidityPaidAtLeastOnce = false;
        else if (NewPaid > 0) bLiquidityPaidAtLeastOnce = true;
        Report.bMilestonePassed = Cash >= 5000.0f && LiquidityGoodLaps >= 2 && bLiquidityPaidAtLeastOnce;
    }
    else if (Report.MilestoneId == TEXT("AnalysisPractice"))
    {
        // Earlier practice is valid learning, and corrected wrong answers can recover progress.
        const int32 Attempts = AnalysisPracticeAnswers.Num();
        const int32 Correct = AnalysisPracticeCorrect;
        Report.bMilestonePassed = Attempts >= 3 && (Correct * 3 >= Attempts * 2);
    }
    else if (Report.MilestoneId == TEXT("InvestUnderstand"))
        Report.bMilestonePassed = TotalBuyExecuted > MilestoneStartBuyExecuted &&
            TotalSellExecuted > MilestoneStartSellExecuted && P.PortfolioViews > MilestoneStartPortfolioViews;
    else if (Report.MilestoneId == TEXT("BalancedLife"))
    {
        int32 HighScores = Report.RoundScore >= 70.0f ? 1 : 0;
        for (int32 Index = LapHistory.Num() - 1, Count = 0; Index >= 0 && Count < 2; --Index, ++Count)
            if (LapHistory[Index].RoundScore >= 70.0f) ++HighScores;
        Report.bMilestonePassed = HighScores >= 2;
    }
    else if (Report.MilestoneId == TEXT("ChallengeLiquidity"))
        Report.bMilestonePassed = Cash >= 5000.0f && NewUnpaid == 0;
    else if (Report.MilestoneId == TEXT("ChallengeWellbeing"))
        Report.bMilestonePassed = Status->Happiness >= 45 && NewForced == 0;
    else if (Report.MilestoneId == TEXT("ChallengeKnowledge"))
        Report.bMilestonePassed = NewKnowledge >= 1 || NewAnalysisCorrect >= 1;
    else if (Report.MilestoneId == TEXT("ChallengeInvest"))
        Report.bMilestonePassed = NewTrades >= 1 || NewPortfolioViews >= 1;

    // Never subtract money/happiness for missing an educational milestone.
    RemainingSetbackRolls = 0;
    if (Report.bMilestonePassed)
    {
        ConsecutiveMilestoneFailures = 0;
        bRecoveryMissionPending = false;
        ++MilestonesCleared;
        const int32 RewardTier = CurrentMilestoneTier;
        ++CurrentMilestoneTier; // After 8, rotate the advanced challenge pool indefinitely.
        MilestoneStartKnowledge = Status->Knowledge;
        MilestoneStartBuyExecuted = TotalBuyExecuted;
        MilestoneStartSellExecuted = TotalSellExecuted;
        MilestoneStartPortfolioViews = P.PortfolioViews;
        MilestoneStartAnalysisAttempts = AnalysisPracticeAnswers.Num();
        MilestoneStartAnalysisCorrect = AnalysisPracticeCorrect;
        LiquidityGoodLaps = 0;
        bLiquidityPaidAtLeastOnce = false;

        // Only available reward mechanisms are used. Max economic value: 200 THB.
        if (RewardTier == 6)
        {
            bHasDeepNewsAnalysisUnlock = true;
            Report.RewardId = TEXT("DeepNewsAnalysis");
            Report.Consequence = LOCTEXT("DeepAnalysisReward", "ผ่าน Milestone: ปลดล็อกบทวิเคราะห์ข่าวเชิงลึก (ต้องเชื่อม UI)");
        }
        else if (RewardTier == 2 || RewardTier == 3 || RewardTier == 8 || RewardTier % 2 == 0)
        {
            FreeRestCredits = 1;
            FreeRestExpiryLap = CompletedLaps + 2;
            Report.RewardId = TEXT("FreeRest");
            Report.Consequence = LOCTEXT("FreeRest", "ผ่าน Milestone: ได้คูปองพักฟรี 1 ครั้ง มีอายุ 2 รอบและไม่สะสมซ้อน");
        }
        else
        {
            bHasLivingExpenseDiscount = true;
            LivingDiscountExpiryLap = CompletedLaps + 2;
            Report.RewardId = TEXT("LivingDiscount");
            Report.Consequence = FText::Format(LOCTEXT("LivingDiscount", "ผ่าน Milestone: ลดค่าครองชีพครั้งถัดไป {0} บาท (ใช้ภายใน 2 รอบ)"),
                FText::AsNumber(FMath::Min(200.0f, FMath::Max(0.0f, LivingExpenseDiscountAmount))));
        }
    }
    else
    {
        ++ConsecutiveMilestoneFailures;
        bRecoveryMissionPending = ConsecutiveMilestoneFailures >= 2;
        Report.bRecoverySuggested = bRecoveryMissionPending;
        Report.Consequence = bRecoveryMissionPending
            ? LOCTEXT("RecoveryHelp", "ยังไม่ผ่าน: ลองทำภารกิจเดิมอีกครั้ง พร้อมคำแนะนำฟื้นตัว ไม่มีบทลงโทษ")
            : LOCTEXT("TryAgain", "ยังไม่ผ่าน: ลองเปลี่ยนแผนแล้วทำภารกิจเดิมอีกครั้ง ไม่มีบทลงโทษ");
    }
    Report.MilestonesClearedTotal = MilestonesCleared;

    // Assess goal BEFORE salary, then give the recurring budget at the start of the next lap.
    Report.LapIncomeGranted = FMath::Max(0.0f, IncomePerCompletedLap);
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
    bHasLivingExpenseDiscount = false;
    LivingDiscountExpiryLap = 0;
    return FMath::Min(200.0f, FMath::Max(0.0f, LivingExpenseDiscountAmount));
}

bool UInvestoryEndlessComponent::ConsumeFreeRestCredit()
{
    if (GetFreeRestCredits() <= 0) return false;
    --FreeRestCredits;
    FreeRestExpiryLap = 0;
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

#undef LOCTEXT_NAMESPACE
