#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "InvestoryAnalysisPracticeData.generated.h"

/** CSV/DataTable row used by the separate Analysis Practice mode (not a ninth board tile). */
USTRUCT(BlueprintType)
struct FInvestoryAnalysisPracticeRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FName Topic = NAME_None;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Scenario;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Question;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Option1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Option2;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Option3;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Option4;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis", meta=(ClampMin="1", ClampMax="4")) int32 CorrectOption = 1;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Investory|Analysis") FText Explanation;
};
