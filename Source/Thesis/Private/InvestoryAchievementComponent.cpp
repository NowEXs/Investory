#include "InvestoryAchievementComponent.h"
#include "Kismet/GameplayStatics.h"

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
        return true; // Brand-new profile.
    }
    const UInvestoryProfileSaveGame* Save = Cast<UInvestoryProfileSaveGame>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
    if (!Save || Save->Version != 1) return false;
    UnlockedAchievementIds = Save->UnlockedAchievementIds;
    return true;
}
bool UInvestoryAchievementComponent::SavePermanentAchievements() const
{
    if (ProfileSlot.IsEmpty()) return false;
    UInvestoryProfileSaveGame* Save = Cast<UInvestoryProfileSaveGame>(UGameplayStatics::CreateSaveGameObject(UInvestoryProfileSaveGame::StaticClass()));
    if (!Save) return false;
    Save->UnlockedAchievementIds = UnlockedAchievementIds;
    return UGameplayStatics::SaveGameToSlot(Save, ProfileSlot, 0);
}
void UInvestoryAchievementComponent::UnlockOnce(FName Id)
{
    if (Id.IsNone() || HasAchievement(Id)) return;
    UnlockedAchievementIds.Add(Id);
    SavePermanentAchievements();
    OnAchievementUnlocked.Broadcast(Id);
}
void UInvestoryAchievementComponent::EvaluateCompletedLap(const FInvestoryEndlessLapReport& R, const FInvestoryPlayerProgress& P)
{
    if (!R.bNewLap || R.CompletedLap <= 0) return;
    UnlockOnce(FName(TEXT("FirstLap")));
    if (R.CompletedLap >= 10) UnlockOnce(FName(TEXT("Endless10")));
    if (R.CompletedLap >= 20) UnlockOnce(FName(TEXT("Endless20")));
    if (P.OrdersExecuted >= 1) UnlockOnce(FName(TEXT("FirstTrade")));
    if (P.ScamBest >= 1) UnlockOnce(FName(TEXT("ScamAware")));
    if (P.UniqueLearningConceptsExposed >= 5) UnlockOnce(FName(TEXT("CuriousLearner")));
    if (R.CompletedLap >= 3 && P.LivingExpenseUnpaidCount == 0) UnlockOnce(FName(TEXT("BudgetKeeper")));
    if (R.bMilestonePassed) UnlockOnce(FName(TEXT("FirstMilestone")));
}
TArray<FInvestoryAchievementView> UInvestoryAchievementComponent::GetAchievementCatalog() const
{
    TArray<FInvestoryAchievementView> Result;
    auto Add = [this, &Result](FName Id, const FText& Name, const FText& Requirement)
    {
        FInvestoryAchievementView V; V.Id = Id; V.Title = Name;
        V.Requirement = Requirement; V.bUnlocked = HasAchievement(Id); Result.Add(V);
    };
    Add(FName(TEXT("FirstLap")), LOCTEXT("A1", "เริ่มต้นการเดินทาง"), LOCTEXT("D1", "เดินครบกระดานหนึ่งรอบ"));
    Add(FName(TEXT("FirstMilestone")), LOCTEXT("A2", "ก้าวแรกสู่เป้าหมาย"), LOCTEXT("D2", "ผ่าน Milestone ครั้งแรก"));
    Add(FName(TEXT("FirstTrade")), LOCTEXT("A3", "นักลงทุนมือใหม่"), LOCTEXT("D3", "ซื้อหรือขายหุ้นสำเร็จหนึ่งครั้ง"));
    Add(FName(TEXT("ScamAware")), LOCTEXT("A4", "รู้ทันกลโกง"), LOCTEXT("D4", "เลือกคำตอบระดับ Best ในสถานการณ์ Scam"));
    Add(FName(TEXT("CuriousLearner")), LOCTEXT("A5", "นักเรียนรู้"), LOCTEXT("D5", "พบแนวคิดการเรียนรู้ที่แตกต่างกัน 5 แนวคิด"));
    Add(FName(TEXT("BudgetKeeper")), LOCTEXT("A6", "รักษาสภาพคล่อง"), LOCTEXT("D6", "เล่นครบ 3 รอบและไม่เคยชำระค่าครองชีพไม่สำเร็จ"));
    Add(FName(TEXT("Endless10")), LOCTEXT("A7", "นักเดินทางต่อเนื่อง"), LOCTEXT("D7", "เล่นต่อเนื่องครบ 10 รอบ"));
    Add(FName(TEXT("Endless20")), LOCTEXT("A8", "ชีวิตไม่มีที่สิ้นสุด"), LOCTEXT("D8", "เล่นต่อเนื่องครบ 20 รอบ"));
    return Result;
}
#undef LOCTEXT_NAMESPACE
