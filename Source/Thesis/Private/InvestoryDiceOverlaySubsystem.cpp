#include "InvestoryDiceOverlaySubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/TimelineComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace InvestoryDiceUI
{
    constexpr double RevealDelay = 0.50;
    constexpr double DisplayTime = 0.80;

    static bool IsPopup(const UWidget* Widget)
    {
        if (!IsValid(Widget)) return false;
        static const TSet<FName> PopupClasses = {
            TEXT("WBP_Event_C"), TEXT("WBP_FixEevent_C"), TEXT("WBP_FInishTile_C"),
            TEXT("WBP_Scam_C"), TEXT("WBP_Shop_C"), TEXT("WBP_Invest_C"),
            TEXT("WBP_News_C"), TEXT("WBP_BigNews_C"), TEXT("WBP_YearRound_C"),
            TEXT("WBP_InvestmentReminder_C"), TEXT("WBP_OrderResult_C"),
            TEXT("WBP_Result_C"), TEXT("WBP_Portfolio_C"), TEXT("WBP_Burnout_C"),
            TEXT("WBP_ExamStatus_C"), TEXT("WBP_BookText_C"), TEXT("ConfirmPopup_C"),
            TEXT("InvestoryMilestoneWidget")
        };
        return PopupClasses.Contains(Widget->GetClass()->GetFName());
    }

    static FMulticastInlineDelegateProperty* FinishedProperty(AActor* Visual)
    {
        return Visual ? FindFProperty<FMulticastInlineDelegateProperty>(
            Visual->GetClass(), TEXT("OnDiceAnimationFinished")) : nullptr;
    }
}

UInvestoryDiceOverlaySubsystem::UInvestoryDiceOverlaySubsystem()
{
    static ConstructorHelpers::FClassFinder<UUserWidget> H(TEXT("/Game/Asset/Blueprints/WBP_Dice"));
    static ConstructorHelpers::FClassFinder<UUserWidget> R(TEXT("/Game/Asset/Blueprints/WBP_DiceResult"));
    static ConstructorHelpers::FClassFinder<AActor> D(TEXT("/Game/Asset/Blueprints/BP_DiceVisual"));
    HudType = H.Class;
    ResultType = R.Class;
    VisualType = D.Class;
}

TStatId UInvestoryDiceOverlaySubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UInvestoryDiceOverlaySubsystem, STATGROUP_Tickables);
}

void UInvestoryDiceOverlaySubsystem::BindRollButton(UButton* NewButton)
{
    if (NewButton == RollButton.Get()) return;
    if (auto* Previous = RollButton.Get())
        Previous->OnPressed.RemoveDynamic(this, &UInvestoryDiceOverlaySubsystem::RollPressed);
    RollButton = NewButton;
    if (NewButton)
        NewButton->OnPressed.AddUniqueDynamic(this, &UInvestoryDiceOverlaySubsystem::RollPressed);
}

void UInvestoryDiceOverlaySubsystem::RollPressed()
{
    // Dismiss immediately, even on a long press or if gameplay rejects the roll.
    // Only an actual animation can re-arm the landing callback.
    CancelResult();
    if (!Spin.IsValid() && !Landing.IsValid()) bSuppressed = false;
    NextScan = 0.0;
}

void UInvestoryDiceOverlaySubsystem::CancelResult()
{
    bSuppressed = true;
    RevealAt = 0.0;
    PendingPips = 0;
    HideResult();
}

void UInvestoryDiceOverlaySubsystem::BeginSpin(double Now)
{
    HideResult();
    bSuppressed = false;
    bShownDuringLanding = false;
    PendingPips = 0;
    RevealAt = Now + InvestoryDiceUI::RevealDelay;
    NextPopupCheck = Now;
}

void UInvestoryDiceOverlaySubsystem::WidgetAdded(UWidget* Widget, ULocalPlayer* LocalPlayer)
{
    if (!Widget || Widget->GetWorld() != GetWorld() || !InvestoryDiceUI::IsPopup(Widget)) return;
    if (Widget->IsVisible())
    {
        // Do not mutate the viewport's widget list from inside its add notification.
        if (ResultWidget) ResultWidget->SetVisibility(ESlateVisibility::Collapsed);
        bSuppressed = true;
        RevealAt = 0.0;
        PendingPips = 0;
    }
}

bool UInvestoryDiceOverlaySubsystem::HasPopup() const
{
    TArray<UUserWidget*> VisibleRoots;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, VisibleRoots, UUserWidget::StaticClass(), true);
    for (const auto* Root : VisibleRoots)
        if (Root && Root->IsVisible() && InvestoryDiceUI::IsPopup(Root)) return true;
    return false;
}

void UInvestoryDiceOverlaySubsystem::Scan()
{
    if (!HudType) return;
    if (!DiceHud.IsValid() || !DiceHud->IsInViewport())
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, HudType, true);
        if (Widgets.IsEmpty()) UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, HudType, false);
        for (auto* Hud : Widgets)
        {
            if (!IsValid(Hud) || Hud->GetWorld() != GetWorld()) continue;

            DiceHud = Hud;
            break;
        }
    }
    if (auto* ActiveHud = DiceHud.Get())
        BindRollButton(Cast<UButton>(ActiveHud->GetWidgetFromName(TEXT("Button_0"))));
    else
        BindRollButton(nullptr);
    if (!VisualType) return;
    AActor* Preferred = nullptr;
    if (auto* Hud = DiceHud.Get())
    {
        if (auto* Ref = FindFProperty<FObjectPropertyBase>(Hud->GetClass(), TEXT("DiceVisualRef")))
            Preferred = Cast<AActor>(Ref->GetObjectPropertyValue_InContainer(Hud));
    }
    if (!IsValid(Preferred) || !Preferred->IsA(VisualType.Get()) || Preferred->GetWorld()!=GetWorld())
    {
        if (DiceActor.IsValid()) return;
        Preferred = UGameplayStatics::GetActorOfClass(this, VisualType);
    }
    if (IsValid(Preferred) && DiceActor.Get() != Preferred) Observe(Preferred);
}

void UInvestoryDiceOverlaySubsystem::Observe(AActor* Visual)
{
    Unbind();
    CancelResult();
    DiceActor = Visual;
    bSuppressed = false;
    TInlineComponentArray<UTimelineComponent*> Tracks;
    Visual->GetComponents(Tracks);
    for (auto* Track : Tracks)
    {
        if (!Track) continue;
        if (Track->GetName().StartsWith(TEXT("TL_DiceLand"))) Landing = Track;
        if (Track->GetName().StartsWith(TEXT("TL_DiceSpin"))) Spin = Track;
    }

    // Generated timeline component names can differ from their Blueprint member names.
    auto TimelineMember = [Visual](FName Key) -> UTimelineComponent*
    {
        if (auto* Field = FindFProperty<FObjectPropertyBase>(Visual->GetClass(), Key))
            return Cast<UTimelineComponent>(Field->GetObjectPropertyValue_InContainer(Visual));
        return nullptr;
    };
    if (!Spin.IsValid()) Spin = TimelineMember(TEXT("TL_DiceSpin"));
    if (!Landing.IsValid()) Landing = TimelineMember(TEXT("TL_DiceLand"));

    if (auto* Event = InvestoryDiceUI::FinishedProperty(Visual))
    {
        if (Event->SignatureFunction)
        {
            const FName Empty = GET_FUNCTION_NAME_CHECKED(UInvestoryDiceOverlaySubsystem,DiceLanded);
            const FName WithValue = GET_FUNCTION_NAME_CHECKED(UInvestoryDiceOverlaySubsystem,DiceLandedWithValue);
            if (Event->SignatureFunction->IsSignatureCompatibleWith(FindFunctionChecked(WithValue)))
                Listener.BindUFunction(this, WithValue);
            else if (Event->SignatureFunction->IsSignatureCompatibleWith(FindFunctionChecked(Empty)))
                Listener.BindUFunction(this, Empty);
            if (Listener.IsBound())
                Event->ContainerPtrToValuePtr<FMulticastScriptDelegate>(Visual)->AddUnique(Listener);
        }
    }
    if (!Listener.IsBound() && !Landing.IsValid())
        UE_LOG(LogTemp, Warning, TEXT("INVESTORY: no compatible dice completion signal."));
}

void UInvestoryDiceOverlaySubsystem::Unbind()
{
    if (Listener.IsBound())
    {
        if (auto* Event = InvestoryDiceUI::FinishedProperty(DiceActor.Get()))
            Event->ContainerPtrToValuePtr<FMulticastScriptDelegate>(DiceActor.Get())->Remove(Listener);
        Listener.Unbind();
    }
    Spin.Reset();
    bWasSpinning = false;
    Landing.Reset();
    DiceActor.Reset();
    bWasLanding = bShownDuringLanding = false;
}

void UInvestoryDiceOverlaySubsystem::DiceLanded()
{
    if (auto* Visual = DiceActor.Get())
    {
        if (auto* Number = FindFProperty<FIntProperty>(Visual->GetClass(), TEXT("DiceResult")))
            ShowResult(Number->GetPropertyValue_InContainer(Visual));
        else if (auto* Byte = FindFProperty<FByteProperty>(Visual->GetClass(), TEXT("DiceResult")))
            ShowResult(Byte->GetPropertyValue_InContainer(Visual));
    }
}

void UInvestoryDiceOverlaySubsystem::DiceLandedWithValue(int32 Result)
{
    ShowResult(Result);
}

void UInvestoryDiceOverlaySubsystem::ShowResult(int32 Pips)
{
    if (Pips < 1 || Pips > 6 || !ResultType || !GetWorld()) return;
    if (!Spin.IsValid() && !Landing.IsValid() && !bSuppressed && RevealAt <= 0.0)
    {
        // No timing track available. Only the actual completion signal can reveal a value.
        BeginSpin(FPlatformTime::Seconds() - InvestoryDiceUI::RevealDelay);
    }
    if (bSuppressed || bShownDuringLanding || RevealAt <= 0.0) return;
    const double Now = FPlatformTime::Seconds();
    if (Now < RevealAt)
    {
        PendingPips = Pips;
        return;
    }
    if (Now >= RevealAt + InvestoryDiceUI::DisplayTime || HasPopup())
    {
        CancelResult();
        return;
    }
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (DiceHud.IsValid() && DiceHud->GetOwningPlayer()) PC = DiceHud->GetOwningPlayer();
    if (!PC || !PC->IsLocalController()) return;
    if (ResultWidget && ResultWidget->GetOwningPlayer() != PC)
    {
        HideResult();
        ResultWidget = nullptr;
    }
    if (!ResultWidget) ResultWidget = CreateWidget<UUserWidget>(PC,ResultType);
    if (!ResultWidget) return;
    auto* Number = Cast<UTextBlock>(ResultWidget->GetWidgetFromName(TEXT("TXT_DiceNumber")));
    if (!Number)
    {
        UE_LOG(LogTemp, Warning, TEXT("INVESTORY: missing TXT_DiceNumber, skipping result."));
        return;
    }
    if (!ResultWidget->IsInViewport()) ResultWidget->AddToViewport(80);
    ResultWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
    Number->SetText(FText::AsNumber(Pips));
    HideAt = RevealAt + InvestoryDiceUI::DisplayTime;
    RevealAt = 0.0;
    PendingPips = 0;
    bShownDuringLanding = true;
}

void UInvestoryDiceOverlaySubsystem::HideResult()
{
    HideAt = 0.0;
    if (ResultWidget && ResultWidget->IsInViewport())
    {
        ResultWidget->SetVisibility(ESlateVisibility::Collapsed);
        ResultWidget->RemoveFromParent();
    }
}

void UInvestoryDiceOverlaySubsystem::Tick(float DeltaTime)
{
    if (!GetWorld() || !GetWorld()->IsGameWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    const double Now = FPlatformTime::Seconds();
    if (!ViewportEvents.IsValid())
    {
        if (auto* Events = UGameViewportSubsystem::Get(GetWorld()))
        {
            ViewportEvents = Events;
            Events->OnWidgetAdded.AddUObject(this, &UInvestoryDiceOverlaySubsystem::WidgetAdded);
        }
    }
    if (HideAt > 0.0 && (Now >= HideAt || bSuppressed)) HideResult();
    if (Now >= NextScan)
    {
        Scan();
        NextScan = Now + (DiceActor.IsValid() && DiceHud.IsValid() ? .5 : .05);
    }
    const bool bSpinning = Spin.IsValid() && Spin->IsPlaying();
    const bool bLanding = Landing.IsValid() && Landing->IsPlaying();
    if (bSpinning && !bWasSpinning) BeginSpin(Now);
    // If only the landing track exists, use it as the start signal.
    else if (!Spin.IsValid() && bLanding && !bWasLanding) BeginSpin(Now);
    bWasSpinning = bSpinning;
    bWasLanding = bLanding;

    if (bSuppressed || (RevealAt <= 0.0 && HideAt <= 0.0)) return;
    // Covers a root already in the viewport changing from Hidden to Visible.
    if (Now >= NextPopupCheck)
    {
        NextPopupCheck = Now + .05;
        if (HasPopup()) { CancelResult(); return; }
    }
    if (RevealAt > 0.0 && Now >= RevealAt)
    {
        if (Now >= RevealAt + InvestoryDiceUI::DisplayTime) { CancelResult(); return; }
        if (PendingPips > 0) ShowResult(PendingPips);
        else DiceLanded(); // Read the actual DiceResult, without waiting for the end of TL_DiceLand.
    }
}

void UInvestoryDiceOverlaySubsystem::Deinitialize()
{
    if (auto* Events = ViewportEvents.Get()) Events->OnWidgetAdded.RemoveAll(this);
    ViewportEvents.Reset();
    BindRollButton(nullptr);
    Unbind();
    HideResult();
    ResultWidget = nullptr;
    DiceHud.Reset();
    Super::Deinitialize();
}
