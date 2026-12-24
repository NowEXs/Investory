#include "InvestoryStatusComponent.h"

UInvestoryStatusComponent::UInvestoryStatusComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UInvestoryStatusComponent::InitializeStatus(float NewMoney, int32 NewHappiness, int32 NewKnowledge)
{
    Money = FMath::Max(0.0f, NewMoney);
    Happiness = FMath::Clamp(NewHappiness, 0, 100);
    Knowledge = FMath::Clamp(NewKnowledge, 0, 100);
    KnowledgeGainedThisLap = 0;
    BroadcastStatus();
}

void UInvestoryStatusComponent::ChangeMoney(float Amount)
{
    Money = FMath::Max(0.0f, Money + Amount);
    BroadcastStatus();
}

void UInvestoryStatusComponent::ChangeHappiness(int32 Amount)
{
    int32 Applied = Amount;
    if (Amount > 0)
    {
        const int32 NormalPart = FMath::Clamp(HappinessSoftCap - Happiness, 0, Amount);
        const int32 Excess = Amount - NormalPart;
        Applied = NormalPart + (Excess > 0 ? FMath::Max(1, FMath::RoundToInt(Excess * 0.5f)) : 0);
    }
    Happiness = FMath::Clamp(Happiness + Applied, 0, 100);
    BroadcastStatus();
}

void UInvestoryStatusComponent::ChangeKnowledge(int32 Amount)
{
    int32 Applied = Amount;
    if (Amount > 0 && MaxKnowledgeGainPerLap > 0)
    {
        // Use the pre-gain level so splitting a bonus into smaller calls cannot raise the cap.
        const int32 Baseline = Knowledge - KnowledgeGainedThisLap;
        const int32 Budget = FMath::Min(MaxKnowledgeGainPerLap, Baseline >= 90 ? 1 : (Baseline >= 70 ? 2 : MaxKnowledgeGainPerLap));
        Applied = FMath::Min(Amount, FMath::Max(0, Budget - KnowledgeGainedThisLap));
        KnowledgeGainedThisLap += Applied;
    }
    Knowledge = FMath::Clamp(Knowledge + Applied, 0, 100);
    BroadcastStatus();
}

void UInvestoryStatusComponent::ResetKnowledgeGainForNewLap()
{
    KnowledgeGainedThisLap = 0;
}

bool UInvestoryStatusComponent::IsFinancialStress() const
{
    return Money < FinancialStressThreshold;
}

bool UInvestoryStatusComponent::IsBurnout() const
{
    return Happiness <= BurnoutThreshold;
}

EInvestoryKnowledgeTier UInvestoryStatusComponent::GetKnowledgeTier() const
{
    if (Knowledge >= InsightKnowledgeThreshold)
    {
        return EInvestoryKnowledgeTier::Insight;
    }

    if (Knowledge >= InformedKnowledgeThreshold)
    {
        return EInvestoryKnowledgeTier::Informed;
    }

    return EInvestoryKnowledgeTier::Beginner;
}

float UInvestoryStatusComponent::GetSpendableMoney(float ReservedMoney) const
{
    return FMath::Max(0.0f, Money - FMath::Max(0.0f, ReservedMoney));
}

void UInvestoryStatusComponent::BroadcastStatus()
{
    OnStatusChanged.Broadcast(Money, Happiness, Knowledge);
}
