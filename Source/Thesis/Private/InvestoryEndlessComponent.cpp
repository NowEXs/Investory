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
    LapHistory.Reset();

    const AActor* Owner = GetOwner();
    const UInvestoryStatusComponent* Status = Owner ? Owner->FindComponentByClass<UInvestoryStatusComponent>() : nullptr;
    const UInvestoryEvaluationComponent* Eval = Owner ? Owner->FindComponentByClass<UInvestoryEvaluationComponent>() : nullptr;
    PreviousKnowledge = Status ? Status->Knowledge : 10;
    PreviousNetWorth = Status ? Status->Money : 20000.0f;
    PreviousOrdersExecuted = Eval ? Eval->GetProgress().OrdersExecuted : 0;
    PreviousPortfolioViews = Eval ? Eval->GetProgress().PortfolioViews : 0;
    PreviousUnpaidExpenses = Eval ? Eval->GetProgress().LivingExpenseUnpaidCount : 0;
    PreviousForcedBurnouts = Eval ? Eval->GetProgress().ForceThroughBurnoutCount : 0;
    PreviousScamAnswered = Eval ? Eval->GetProgress().ScamAnswered : 0;
    PreviousScamGood = Eval ? Eval->GetProgress().ScamGood : 0;
    PreviousScamBest = Eval ? Eval->GetProgress().ScamBest : 0;
    PreviousExamAnswered = Eval ? Eval->GetProgress().FinalExamAnswered : 0;
    PreviousExamPoints = Eval ? Eval->GetProgress().FinalExamPointsEarned : 0.0f;
    PreviousExamMaxPoints = Eval ? Eval->GetProgress().FinalExamMaxPoints : 0.0f;
}

void UInvestoryEndlessComponent::GetMilestone(int32 Tier, FName& OutId, FText& OutTitle, FText& OutObjective) const
{
    if (bRecoveryMissionPending)
    {
        OutId = TEXT("Recovery");
        OutTitle = LOCTEXT("MRecovery", "ภารกิจฟื้นฟูความสุข");
        OutObjective = LOCTEXT("DRecovery", "ฟื้นความสุขให้ได้อย่างน้อย 40 เพื่อกลับไปทำภารกิจหลัก");
        return;
    }
    // Tier advances only on success, not simply by completing a lap.
    // After clearing tier 8 it cycles through tiers 5-8 without unbounded escalation.
    const int32 Stage = FMath::Clamp(Tier, 1, 8);
    switch (Stage)
    {
    case 1:
        OutId = TEXT("Foundation"); OutTitle = LOCTEXT("M1", "วางรากฐานการเงิน");
        OutObjective = LOCTEXT("D1", "ทรัพย์สินรวมอย่างน้อย 18,000 บาท และไม่ค้างค่าครองชีพในรอบนี้"); break;
    case 2:
        OutId = TEXT("Wellbeing"); OutTitle = LOCTEXT("M2", "รักษาสมดุลชีวิต");
        OutObjective = LOCTEXT("D2", "ความสุขอย่างน้อย 40 และไม่ฝืนเล่นขณะ Burnout ในรอบนี้"); break;
    case 3:
        OutId = TEXT("Learning"); OutTitle = LOCTEXT("M3", "พัฒนาความรู้");
        OutObjective = LOCTEXT("D3", "เพิ่มความรู้อย่างน้อย 3 คะแนนในรอบนี้"); break;
    case 4:
        OutId = TEXT("FirstTrade"); OutTitle = LOCTEXT("M4", "ลงทุนอย่างมีเงินสำรอง");
        OutObjective = LOCTEXT("D4", "ซื้อหรือขายหุ้นสำเร็จอย่างน้อย 1 ครั้ง และมีเงินสด 3,000 บาทขึ้นไป"); break;
    case 5:
        OutId = TEXT("Liquidity"); OutTitle = LOCTEXT("M5", "รักษาสภาพคล่อง");
        OutObjective = LOCTEXT("D5", "มีเงินสด 5,000 บาทขึ้นไปและชำระค่าครองชีพได้ครบในรอบนี้"); break;
    case 6:
        OutId = TEXT("MarketPractice"); OutTitle = LOCTEXT("M6", "ฝึกติดตามการลงทุน");
        OutObjective = LOCTEXT("D6", "ซื้อขายสำเร็จหรือเปิดดูพอร์ตอย่างน้อยหนึ่งครั้งในรอบนี้"); break;
    case 7:
        OutId = TEXT("Resilience"); OutTitle = LOCTEXT("M7", "รับมือความกดดัน");
        OutObjective = LOCTEXT("D7", "ความสุขอย่างน้อย 45 และไม่ฝืนเล่นขณะ Burnout ในรอบนี้"); break;
    default:
        OutId = TEXT("BalancedLife"); OutTitle = LOCTEXT("M8", "วางแผนชีวิตอย่างสมดุล");
        OutObjective = LOCTEXT("D8", "มีเงินสด 5,000 บาท ความสุข 45 และความรู้ 15 คะแนนขึ้นไป"); break;
    }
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
    const int32 NewExamAnswers = FMath::Max(0, P.FinalExamAnswered - PreviousExamAnswered);
    const float NewExamEarned = FMath::Max(0.0f, P.FinalExamPointsEarned - PreviousExamPoints);
    const float NewExamMax = FMath::Max(0.0f, P.FinalExamMaxPoints - PreviousExamMaxPoints);
    const float Cash = FMath::Max(0.0f, Status->Money);
    const float Portfolio = FMath::Max(0.0f, PortfolioMarketValue);
    const float NetWorth = Cash + Portfolio;

    Report.bNewLap = true;
    Report.CompletedLap = CompletedLaps;
    Report.MilestoneTier = CurrentMilestoneTier;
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

    if (Report.MilestoneId == FName(TEXT("Foundation")))
        Report.bMilestonePassed = NetWorth >= 18000.0f && NewUnpaid == 0;
    else if (Report.MilestoneId == FName(TEXT("Wellbeing")))
        Report.bMilestonePassed = Status->Happiness >= 40 && NewForced == 0;
    else if (Report.MilestoneId == FName(TEXT("Learning")))
        Report.bMilestonePassed = NewKnowledge >= 3 ||
            (Status->Knowledge >= 70 && (NewScamBest > 0 || NewExamEarned > KINDA_SMALL_NUMBER));
    else if (Report.MilestoneId == FName(TEXT("FirstTrade")))
        Report.bMilestonePassed = NewTrades >= 1 && Cash >= 3000.0f;
    else if (Report.MilestoneId == FName(TEXT("Liquidity")))
        Report.bMilestonePassed = Cash >= 5000.0f && NewUnpaid == 0;
    else if (Report.MilestoneId == FName(TEXT("MarketPractice")))
        Report.bMilestonePassed = NewTrades >= 1 || NewPortfolioViews >= 1;
    else if (Report.MilestoneId == FName(TEXT("Resilience")))
        Report.bMilestonePassed = Status->Happiness >= 45 && NewForced == 0;
    else if (Report.MilestoneId == FName(TEXT("Recovery")))
        Report.bMilestonePassed = Status->Happiness >= 40;
    else
        Report.bMilestonePassed = Cash >= 5000.0f && Status->Happiness >= 45 && Status->Knowledge >= 15;

    if (Report.bMilestonePassed)
    {
        RemainingSetbackRolls = 0;
        if (bRecoveryMissionPending)
        {
            bRecoveryMissionPending = false; // Resume the previously blocked tier next lap.
        }
        else
        {
            ++MilestonesCleared;
            CurrentMilestoneTier = CurrentMilestoneTier >= 8 ? 5 : CurrentMilestoneTier + 1;
        }
        if (CompletedLaps % 2 == 0)
        {
            FreeRestCredits = FMath::Min(1, FreeRestCredits + 1); // No hoarding across endless laps.
            Report.Consequence = LOCTEXT("FreeRest", "สำเร็จ: รับสิทธิ์พักฟรี 1 ครั้ง (สะสมได้ไม่เกิน 1)");
        }
        else
        {
            bHasLivingExpenseDiscount = true;
            Report.Consequence = FText::Format(LOCTEXT("LivingDiscount", "สำเร็จ: ลดค่าครองชีพครั้งถัดไป {0} บาท"),
                FText::AsNumber(LivingExpenseDiscountAmount));
        }
    }
    else if (bRecoveryMissionPending || Status->Happiness < MinimumHappinessForSetback)
    {
        RemainingSetbackRolls = 0;
        bRecoveryMissionPending = true;
        Report.bRecoverySuggested = true;
        Report.Consequence = LOCTEXT("Recovery", "ไม่ผ่าน: รอบถัดไปเป็นภารกิจฟื้นฟูความสุข ไม่มีบทลงโทษซ้ำ");
    }
    else
    {
        RemainingSetbackRolls = FMath::Max(0, SetbackRollCount); // Reset, never stack.
        Report.Consequence = LOCTEXT("Setback", "ไม่ผ่าน: เสียความสุขเพิ่ม 1 ต่อการทอย 2 ครั้งถัดไป (ไม่สะสม)");
    }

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
    if (!bHasLivingExpenseDiscount) return 0.0f;
    bHasLivingExpenseDiscount = false;
    return FMath::Max(0.0f, LivingExpenseDiscountAmount);
}

bool UInvestoryEndlessComponent::ConsumeFreeRestCredit()
{
    if (FreeRestCredits <= 0) return false;
    --FreeRestCredits;
    return true;
}

int32 UInvestoryEndlessComponent::ConsumeSetbackOnSuccessfulRoll(int32 CurrentHappiness)
{
    if (RemainingSetbackRolls <= 0) return 0;
    --RemainingSetbackRolls;
    return CurrentHappiness >= MinimumHappinessForSetback ? FMath::Max(0, ExtraHappinessPerSetbackRoll) : 0;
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

    FString Csv = TEXT("lap,tier,milestone,passed,recovery,cash_before_income,portfolio,net_worth,income,happiness,knowledge,knowledge_gained,trades,unpaid,scam_answers,exam_answers,financial_score,knowledge_score,wellbeing_score,investment_score,round_score,rolling_3_round_score,grade\n");
    for (const FInvestoryEndlessLapReport& R : LapHistory)
    {
        Csv += FString::Printf(TEXT("%d,%d,%s,%d,%d,%.2f,%.2f,%.2f,%.2f,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s\n"),
            R.CompletedLap, R.MilestoneTier, *R.MilestoneId.ToString(), R.bMilestonePassed ? 1 : 0, R.bRecoverySuggested ? 1 : 0,
            R.CashBeforeIncome, R.PortfolioValue, R.NetWorth, R.LapIncomeGranted, R.Happiness, R.Knowledge,
            R.KnowledgeGainedThisLap, R.OrdersExecutedThisLap, R.UnpaidExpensesThisLap,
            R.ScamAnswersThisLap, R.ExamAnswersThisLap,
            R.FinancialScore, R.KnowledgeScore, R.WellbeingScore, R.InvestmentScore,
            R.RoundScore, R.RollingThreeRoundScore, *R.RoundGrade);
    }
    return FFileHelper::SaveStringToFile(Csv, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

#undef LOCTEXT_NAMESPACE
