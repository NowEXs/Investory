#include "InvestoryAchievementComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryEndlessComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"

#define LOCTEXT_NAMESPACE "InvestoryAchievements"

UInvestoryAchievementComponent::UInvestoryAchievementComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UInvestoryAchievementComponent::BeginPlay()
{
    Super::BeginPlay();
    LoadPermanentAchievements();
}

bool UInvestoryAchievementComponent::HasAchievement(FName Id) const
{
    return UnlockedAchievementIds.Contains(Id);
}

bool UInvestoryAchievementComponent::LoadPermanentAchievements()
{
    if (ProfileSlot.IsEmpty()) return false;
    if (!UGameplayStatics::DoesSaveGameExist(ProfileSlot, 0))
    {
        UnlockedAchievementIds.Reset();
        SessionCursors.Reset();
        TotalExpensesPaid = TotalExamCorrect = TotalScamBest = TotalMilestonesCleared = 0;
        TotalAnalysisCorrect = TotalBalancedLaps = 0;
        HighestSessionLap = BestRecoveryPaidLapStreak = 0;
        UniqueBoughtStocks.Reset();
        SeenInvestmentConcepts.Reset();
        return true;
    }
    const UInvestoryProfileSaveGame* Save = Cast<UInvestoryProfileSaveGame>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
    if (!Save || (Save->Version != 1 && Save->Version != 2)) return false;
    UnlockedAchievementIds = Save->UnlockedAchievementIds;
    SessionCursors.Reset();
    TotalExpensesPaid = TotalExamCorrect = TotalScamBest = TotalMilestonesCleared = 0;
    TotalAnalysisCorrect = TotalBalancedLaps = 0;
    HighestSessionLap = BestRecoveryPaidLapStreak = 0;
    UniqueBoughtStocks.Reset();
    SeenInvestmentConcepts.Reset();
    if (Save->Version >= 2)
    {
        SessionCursors = Save->SessionCursors;
        TotalExpensesPaid = Save->TotalExpensesPaid;
        TotalExamCorrect = Save->TotalExamCorrect;
        TotalScamBest = Save->TotalScamBest;
        TotalMilestonesCleared = Save->TotalMilestonesCleared;
        TotalAnalysisCorrect = Save->TotalAnalysisCorrect;
        TotalBalancedLaps = Save->TotalBalancedLaps;
        HighestSessionLap = Save->HighestSessionLap;
        BestRecoveryPaidLapStreak = Save->BestRecoveryPaidLapStreak;
        UniqueBoughtStocks = Save->UniqueBoughtStocks;
        SeenInvestmentConcepts = Save->SeenInvestmentConcepts;
    }
    // Preserve legacy badges without pretending their easier requirements equal the new achievements.
    if (HasAchievement(TEXT("Endless10")) && !HasAchievement(TEXT("EndlessExplorer")))
    {
        UnlockedAchievementIds.Add(TEXT("EndlessExplorer"));
    }
    return true;
}

bool UInvestoryAchievementComponent::SavePermanentAchievements() const
{
    if (ProfileSlot.IsEmpty()) return false;
    UInvestoryProfileSaveGame* Save = Cast<UInvestoryProfileSaveGame>(
        UGameplayStatics::CreateSaveGameObject(UInvestoryProfileSaveGame::StaticClass()));
    if (!Save) return false;
    Save->Version = 2;
    Save->UnlockedAchievementIds = UnlockedAchievementIds;
    Save->SessionCursors = SessionCursors;
    Save->TotalExpensesPaid = TotalExpensesPaid;
    Save->TotalExamCorrect = TotalExamCorrect;
    Save->TotalScamBest = TotalScamBest;
    Save->TotalMilestonesCleared = TotalMilestonesCleared;
    Save->TotalAnalysisCorrect = TotalAnalysisCorrect;
    Save->TotalBalancedLaps = TotalBalancedLaps;
    Save->HighestSessionLap = HighestSessionLap;
    Save->BestRecoveryPaidLapStreak = BestRecoveryPaidLapStreak;
    Save->UniqueBoughtStocks = UniqueBoughtStocks;
    Save->SeenInvestmentConcepts = SeenInvestmentConcepts;
    return UGameplayStatics::SaveGameToSlot(Save, ProfileSlot, 0);
}

bool UInvestoryAchievementComponent::UnlockOnce(FName Id)
{
    if (Id.IsNone() || HasAchievement(Id)) return false;
    UnlockedAchievementIds.Add(Id);
    OnAchievementUnlocked.Broadcast(Id);
    return true;
}

void UInvestoryAchievementComponent::EvaluateCompletedLap(const FInvestoryEndlessLapReport& R, const FInvestoryPlayerProgress& P)
{
    if (!R.bNewLap || R.CompletedLap <= 0 || P.SessionId.IsEmpty()) return;

    FInvestoryAchievementRunCursor& Cursor = SessionCursors.FindOrAdd(P.SessionId);
    if (R.CompletedLap <= Cursor.LastLap) return; // Duplicate callbacks / old run saves.

    const int32 NewPaid = FMath::Max(0, P.LivingExpensePaidCount - Cursor.LivingExpensesPaid);
    const int32 NewUnpaid = FMath::Max(0, P.LivingExpenseUnpaidCount - Cursor.LivingExpensesUnpaid);
    const int32 NewExamCorrect = FMath::Max(0, P.FinalExamCorrect - Cursor.ExamCorrect);
    const int32 NewScamBest = FMath::Max(0, P.ScamBest - Cursor.ScamBest);
    const int32 NewMilestones = FMath::Max(0, R.MilestonesClearedTotal - Cursor.MilestonesCleared);
    const int32 NewAnalysisCorrect = FMath::Max(0, R.AnalysisCorrectTotal - Cursor.AnalysisCorrect);

    TotalExpensesPaid += NewPaid;
    TotalExamCorrect += NewExamCorrect;
    TotalScamBest += NewScamBest;
    TotalMilestonesCleared += NewMilestones;
    TotalAnalysisCorrect += NewAnalysisCorrect;

    if (NewUnpaid > 0)
    {
        Cursor.bEverUnpaid = true;
        Cursor.RecoveryPaidLapStreak = 0;
    }
    else if (Cursor.bEverUnpaid && NewPaid > 0)
    {
        ++Cursor.RecoveryPaidLapStreak;
    }

    HighestSessionLap = FMath::Max(HighestSessionLap, R.CompletedLap);
    BestRecoveryPaidLapStreak = FMath::Max(BestRecoveryPaidLapStreak, Cursor.RecoveryPaidLapStreak);

    if (R.FinancialScore >= 60.f && R.KnowledgeScore >= 60.f && R.WellbeingScore >= 60.f)
    {
        ++TotalBalancedLaps;
    }

    if (const AActor* Owner = GetOwner())
    {
        if (const UInvestoryEvaluationComponent* Eval = Owner->FindComponentByClass<UInvestoryEvaluationComponent>())
        {
            for (const FInvestoryInvestmentRecord& Trade : Eval->GetInvestmentRecords())
            {
                if (Trade.bSuccess && Trade.Side == EInvestoryOrderSide::Buy && !Trade.StockId.IsNone())
                {
                    UniqueBoughtStocks.AddUnique(Trade.StockId);
                }
            }
        }
    }

    auto Experience = [this](bool bCondition, const TCHAR* Id)
    {
        if (bCondition) SeenInvestmentConcepts.AddUnique(FName(Id));
    };
    Experience(P.bExperiencedFee, TEXT("Fee"));
    Experience(P.bExperiencedPendingPriceChange, TEXT("PriceChange"));
    Experience(P.bExperiencedAverageCost, TEXT("AverageCost"));
    Experience(P.bExperiencedUnrealizedPL, TEXT("UnrealizedPL"));
    Experience(P.bExperiencedBreakEven, TEXT("BreakEven"));
    Experience(P.bExperiencedRealizedPL, TEXT("RealizedPL"));
    Experience(P.bTradedAfterNews, TEXT("AfterNews"));
    Experience(P.bHasBoughtStock, TEXT("Buy"));
    Experience(P.bHasSoldStock, TEXT("Sell"));

    Cursor.LastLap = R.CompletedLap;
    Cursor.LivingExpensesPaid = FMath::Max(Cursor.LivingExpensesPaid, P.LivingExpensePaidCount);
    Cursor.LivingExpensesUnpaid = FMath::Max(Cursor.LivingExpensesUnpaid, P.LivingExpenseUnpaidCount);
    Cursor.ExamCorrect = FMath::Max(Cursor.ExamCorrect, P.FinalExamCorrect);
    Cursor.ScamBest = FMath::Max(Cursor.ScamBest, P.ScamBest);
    Cursor.MilestonesCleared = FMath::Max(Cursor.MilestonesCleared, R.MilestonesClearedTotal);
    Cursor.AnalysisCorrect = FMath::Max(Cursor.AnalysisCorrect, R.AnalysisCorrectTotal);

    if (NewPaid > 0 && NewUnpaid == 0) UnlockOnce(TEXT("FirstSavings"));
    if (TotalExpensesPaid >= 20) UnlockOnce(TEXT("FinancialDiscipline"));
    if (Cursor.bEverUnpaid && Cursor.RecoveryPaidLapStreak >= 3) UnlockOnce(TEXT("RecoveryExpert"));
    if (P.bHasBoughtStock) UnlockOnce(TEXT("FirstInvestor"));
    if (UniqueBoughtStocks.Num() >= 5) UnlockOnce(TEXT("DiversifiedInvestor"));
    if (SeenInvestmentConcepts.Num() >= 9) UnlockOnce(TEXT("InvestmentExplorer"));
    if (TotalExamCorrect >= 10) UnlockOnce(TEXT("KnowledgeSeeker"));
    if (TotalAnalysisCorrect >= 10) UnlockOnce(TEXT("InformedDecision"));
    if (TotalScamBest >= 3) UnlockOnce(TEXT("ScamAwareness"));
    if (R.CompletedLap >= 10) UnlockOnce(TEXT("EndlessExplorer"));
    if (TotalMilestonesCleared >= 10) UnlockOnce(TEXT("MilestoneMaster"));
    if (TotalBalancedLaps >= 5) UnlockOnce(TEXT("BalancedLife"));

    // Persist counters even if no new badge unlocked this lap.
    SavePermanentAchievements();
}

void UInvestoryAchievementComponent::EvaluateLiveMilestoneProgress(
    const FInvestoryPlayerProgress& P, int32 MilestonesClearedThisRun)
{
    if (P.SessionId.IsEmpty() || MilestonesClearedThisRun < 0) return;
    FInvestoryAchievementRunCursor& Cursor = SessionCursors.FindOrAdd(P.SessionId);
    const int32 Delta = FMath::Max(0, MilestonesClearedThisRun - Cursor.MilestonesCleared);
    if (Delta <= 0) return;
    TotalMilestonesCleared += Delta;
    Cursor.MilestonesCleared = FMath::Max(Cursor.MilestonesCleared, MilestonesClearedThisRun);
    if (TotalMilestonesCleared >= 10) UnlockOnce(TEXT("MilestoneMaster"));
    SavePermanentAchievements();
}

TArray<FInvestoryAchievementView> UInvestoryAchievementComponent::GetAchievementCatalog() const
{
    TArray<FInvestoryAchievementView> Items;
    auto Add = [this, &Items](FName Id, FName Category, const FText& Title, const FText& Requirement, int32 Progress, int32 Target)
    {
        FInvestoryAchievementView V;
        V.Id = Id; V.Category = Category; V.Title = Title; V.Requirement = Requirement;
        V.bUnlocked = HasAchievement(Id); V.Target = Target; V.Progress = FMath::Clamp(Progress, 0, Target);
        Items.Add(V);
    };
    Add(TEXT("FirstSavings"), TEXT("Finance"), LOCTEXT("A01", "ออมอย่างมีวินัย"), LOCTEXT("D01", "ชำระค่าครองชีพได้สำเร็จอย่างน้อยหนึ่งครั้งโดยไม่ค้างในรอบนั้น"), TotalExpensesPaid, 1);
    Add(TEXT("FinancialDiscipline"), TEXT("Finance"), LOCTEXT("A02", "วินัยทางการเงิน"), LOCTEXT("D02", "ชำระค่าครองชีพสำเร็จสะสม 20 ครั้ง"), TotalExpensesPaid, 20);
    Add(TEXT("RecoveryExpert"), TEXT("Finance"), LOCTEXT("A03", "ล้มแล้วลุก"), LOCTEXT("D03", "หลังเคยชำระค่าครองชีพไม่สำเร็จ ฟื้นตัวและชำระได้ 3 รอบที่มีบิลติดต่อกันโดยไม่ค้าง"), BestRecoveryPaidLapStreak, 3);
    Add(TEXT("FirstInvestor"), TEXT("Investment"), LOCTEXT("A04", "นักลงทุนมือใหม่"), LOCTEXT("D04", "ซื้อหุ้นสำเร็จครั้งแรก"), HasAchievement(TEXT("FirstInvestor")) ? 1 : 0, 1);
    Add(TEXT("DiversifiedInvestor"), TEXT("Investment"), LOCTEXT("A05", "สำรวจตลาด"), LOCTEXT("D05", "เคยซื้อหุ้นสำเร็จครบ 5 กลุ่ม โดยไม่ต้องถือพร้อมกัน"), UniqueBoughtStocks.Num(), 5);
    Add(TEXT("InvestmentExplorer"), TEXT("Investment"), LOCTEXT("A06", "นักลงทุนรอบรู้"), LOCTEXT("D06", "สัมผัสประสบการณ์ลงทุน 9 รูปแบบสะสม"), SeenInvestmentConcepts.Num(), 9);
    Add(TEXT("KnowledgeSeeker"), TEXT("Knowledge"), LOCTEXT("A07", "ใฝ่เรียนรู้"), LOCTEXT("D07", "ตอบแบบทดสอบความรู้ถูกสะสม 10 ข้อ"), TotalExamCorrect, 10);
    Add(TEXT("InformedDecision"), TEXT("Knowledge"), LOCTEXT("A08", "คิดก่อนตัดสินใจ"), LOCTEXT("D08", "ตอบแบบฝึกวิเคราะห์ถูกสะสม 10 ข้อ"), TotalAnalysisCorrect, 10);
    Add(TEXT("ScamAwareness"), TEXT("Knowledge"), LOCTEXT("A09", "รู้ทันมิจฉาชีพ"), LOCTEXT("D09", "ตอบสถานการณ์ Scam ระดับ Best สะสม 3 ครั้ง"), TotalScamBest, 3);
    Add(TEXT("EndlessExplorer"), TEXT("Journey"), LOCTEXT("A10", "นักเดินทางไร้จุดจบ"), LOCTEXT("D10", "เล่นต่อเนื่องครบ 10 รอบภายในหนึ่ง Session"), HighestSessionLap, 10);
    Add(TEXT("MilestoneMaster"), TEXT("Journey"), LOCTEXT("A11", "ผู้พิชิตเป้าหมาย"), LOCTEXT("D11", "ผ่าน Milestone สะสม 10 ครั้ง"), TotalMilestonesCleared, 10);
    Add(TEXT("BalancedLife"), TEXT("Journey"), LOCTEXT("A12", "ชีวิตที่สมดุล"), LOCTEXT("D12", "จบ 5 รอบที่มีคะแนนการเงิน ความรู้ และสุขภาวะอย่างน้อย 60 ทุกด้าน"), TotalBalancedLaps, 5);
    return Items;
}

#undef LOCTEXT_NAMESPACE
