#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/SaveGame.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryEvaluationComponent.h"
#include "InvestoryAchievementComponent.generated.h"

USTRUCT(BlueprintType)
struct FInvestoryAchievementView
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FName Id = NAME_None;
    UPROPERTY(BlueprintReadOnly) FText Title;
    UPROPERTY(BlueprintReadOnly) FText Requirement;
    UPROPERTY(BlueprintReadOnly) bool bUnlocked = false;
};

UCLASS()
class THESIS_API UInvestoryProfileSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 1;
    UPROPERTY() TArray<FName> UnlockedAchievementIds;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInvestoryAchievementUnlocked, FName, AchievementId);

/** Permanent, offline badge achievements separate from per-run Milestones. */
UCLASS(ClassGroup=(Investory), meta=(BlueprintSpawnableComponent))
class THESIS_API UInvestoryAchievementComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UInvestoryAchievementComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Investory|Achievements|Save")
    FString ProfileSlot = TEXT("Investory_Profile_0");
    UPROPERTY(BlueprintAssignable, Category="Investory|Achievements")
    FOnInvestoryAchievementUnlocked OnAchievementUnlocked;
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements") bool LoadPermanentAchievements();
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements") bool SavePermanentAchievements() const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") bool HasAchievement(FName Id) const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") TArray<FInvestoryAchievementView> GetAchievementCatalog() const;
    UFUNCTION(BlueprintPure, Category="Investory|Achievements") TArray<FName> GetUnlockedAchievementIds() const { return UnlockedAchievementIds; }
    /** Call only for bNewLap reports; badges are independent of milestone coupons. */
    UFUNCTION(BlueprintCallable, Category="Investory|Achievements") void EvaluateCompletedLap(const FInvestoryEndlessLapReport& Report, const FInvestoryPlayerProgress& Progress);
protected:
    virtual void BeginPlay() override;
private:
    UPROPERTY() TArray<FName> UnlockedAchievementIds;
    void UnlockOnce(FName Id);
};
