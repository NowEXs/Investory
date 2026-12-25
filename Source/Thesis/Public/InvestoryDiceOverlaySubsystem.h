#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "InvestoryDiceOverlaySubsystem.generated.h"

class UUserWidget;
class UButton;
class UWidget;
class ULocalPlayer;
class UGameViewportSubsystem;
class UTimelineComponent;

/** Presentation only. No RNG, turn progression or changes to the pawn. */
UCLASS()
class THESIS_API UInvestoryDiceOverlaySubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    UInvestoryDiceOverlaySubsystem();
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual void Deinitialize() override;

private:
    UPROPERTY() TSubclassOf<UUserWidget> HudType;
    UPROPERTY() TSubclassOf<UUserWidget> ResultType;
    UPROPERTY() TSubclassOf<AActor> VisualType;
    TWeakObjectPtr<UButton> RollButton;
    TWeakObjectPtr<UTimelineComponent> Spin;
    bool bWasSpinning = false;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> ResultWidget;
    TWeakObjectPtr<UUserWidget> DiceHud;
    TWeakObjectPtr<AActor> DiceActor;
    TWeakObjectPtr<UTimelineComponent> Landing;
    FScriptDelegate Listener;
    double NextScan = 0.0;
    double HideAt = 0.0;
    double RevealAt = 0.0;
    double NextPopupCheck = 0.0;
    int32 PendingPips = 0;
    bool bSuppressed = false;
    TWeakObjectPtr<UGameViewportSubsystem> ViewportEvents;
    void WidgetAdded(UWidget* Widget, ULocalPlayer* LocalPlayer);
    bool HasPopup() const;
    void CancelResult();
    void BeginSpin(double Now);
    bool bWasLanding = false;
    bool bShownDuringLanding = false;

    void Scan();
    void BindRollButton(UButton* NewButton);
    UFUNCTION() void RollPressed();
    void Observe(AActor* Visual);
    void Unbind();
    void ShowResult(int32 Pips);
    void HideResult();
    UFUNCTION() void DiceLanded();
    UFUNCTION() void DiceLandedWithValue(int32 Result);
};
