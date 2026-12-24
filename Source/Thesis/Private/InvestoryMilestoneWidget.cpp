#include "InvestoryMilestoneWidget.h"
#include "InvestoryEndlessComponent.h"
#include "InvestoryAchievementComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Styling/SlateColor.h"
#include "Engine/Font.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "InvestoryMilestoneUI"

namespace
{
const FLinearColor Ink(0.14f, 0.22f, 0.30f, 1.f);
const FLinearColor Teal(0.09f, 0.49f, 0.39f, 1.f);
const FLinearColor TealLight(0.79f, 0.93f, 0.84f, 1.f);
const FLinearColor Sky(0.26f, 0.59f, 0.78f, 1.f);
const FLinearColor Yellow(1.00f, 0.79f, 0.36f, 1.f);
const FLinearColor Cream(0.99f, 0.97f, 0.91f, 1.f);
const FLinearColor Muted(0.40f, 0.47f, 0.52f, 1.f);
const FLinearColor White(1.f, 1.f, 1.f, 1.f);

UTextBlock* MakeText(UWidgetTree* Tree, UFont* FontAsset, const FText& Text,
                     int32 Size, const FLinearColor& Color, bool bWrap = true)
{
    UTextBlock* Widget = Tree->ConstructWidget<UTextBlock>();
    Widget->SetText(Text);
    FSlateFontInfo Font = Widget->GetFont();
    if (FontAsset)
    {
        Font.FontObject = FontAsset;
        Font.TypefaceFontName = NAME_None;
    }
    Font.Size = Size;
    Widget->SetFont(Font);
    Widget->SetColorAndOpacity(FSlateColor(Color));
    Widget->SetAutoWrapText(bWrap);
    return Widget;
}

UBorder* MakeBlock(UWidgetTree* Tree, const FLinearColor& Color,
                   const FMargin& Padding = FMargin(0.f))
{
    UBorder* Block = Tree->ConstructWidget<UBorder>();
    Block->SetBrushColor(Color);
    Block->SetPadding(Padding);
    return Block;
}

UBorder* MakeTag(UWidgetTree* Tree, UFont* FontAsset, const FText& Text,
                 const FLinearColor& Background, const FLinearColor& Foreground)
{
    UBorder* Tag = MakeBlock(Tree, Background, FMargin(12.f, 5.f));
    Tag->SetContent(MakeText(Tree, FontAsset, Text, 14, Foreground));
    return Tag;
}

void AddGap(UWidgetTree* Tree, UVerticalBox* Parent, float Height)
{
    USizeBox* Gap = Tree->ConstructWidget<USizeBox>();
    Gap->SetHeightOverride(Height);
    Parent->AddChildToVerticalBox(Gap);
}
}

UInvestoryMilestoneWidget::UInvestoryMilestoneWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    static ConstructorHelpers::FObjectFinder<UFont> FontFinder(
        TEXT("/Game/Asset/Fonts/Mitr-Medium_Font.Mitr-Medium_Font"));
    if (FontFinder.Succeeded()) UIFont = FontFinder.Object;
}

void UInvestoryMilestoneWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (!WidgetTree)
    {
        WidgetTree = NewObject<UWidgetTree>(this, TEXT("InvestoryMilestoneTree"));
    }
    if (WidgetTree->RootWidget) return;

    UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("MilestoneRoot"));
    WidgetTree->RootWidget = Root;

    // Blur remains cosmetic; milestone state and game rules are never modified by this widget.
    UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
    Blur->SetBlurStrength(4.f);
    UOverlaySlot* BlurSlot = Root->AddChildToOverlay(Blur);
    BlurSlot->SetHorizontalAlignment(HAlign_Fill);
    BlurSlot->SetVerticalAlignment(VAlign_Fill);

    UBorder* Dim = MakeBlock(WidgetTree, FLinearColor(0.05f, 0.08f, 0.13f, 0.61f));
    UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
    DimSlot->SetHorizontalAlignment(HAlign_Fill);
    DimSlot->SetVerticalAlignment(VAlign_Fill);

    // 900 x 590 fits inside the game's 1280 x 720 reference resolution.
    USizeBox* FrameSize = WidgetTree->ConstructWidget<USizeBox>();
    FrameSize->SetWidthOverride(900.f);
    FrameSize->SetHeightOverride(590.f);
    UOverlaySlot* CenterSlot = Root->AddChildToOverlay(FrameSize);
    CenterSlot->SetHorizontalAlignment(HAlign_Center);
    CenterSlot->SetVerticalAlignment(VAlign_Center);

    // Two layers form a bold, board-game-style outline without extra assets.
    UBorder* Outer = MakeBlock(WidgetTree, Ink, FMargin(4.f));
    FrameSize->AddChild(Outer);
    UBorder* Card = MakeBlock(WidgetTree, Cream, FMargin(17.f));
    Outer->SetContent(Card);

    UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>();
    Card->SetContent(Main);

    // Header: mint brand strip, title/subtitle and compact exit control.
    UBorder* HeaderBand = MakeBlock(WidgetTree, TealLight, FMargin(16.f, 11.f));
    Main->AddChildToVerticalBox(HeaderBand);
    UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
    HeaderBand->SetContent(Header);

    UVerticalBox* TitleStack = WidgetTree->ConstructWidget<UVerticalBox>();
    UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(TitleStack);
    TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    TitleStack->AddChildToVerticalBox(MakeText(WidgetTree, UIFont,
        LOCTEXT("PanelTitle", "เป้าหมายและความสำเร็จ"), 27, Ink));
    HeaderSubtitle = MakeText(WidgetTree, UIFont,
        LOCTEXT("PanelSubtitle", "ภารกิจทั้งหมดทำพร้อมกันได้  |  สำเร็จทันทีเมื่อครบเงื่อนไข"), 14, Teal);
    TitleStack->AddChildToVerticalBox(HeaderSubtitle);

    UButton* Close = WidgetTree->ConstructWidget<UButton>();
    Close->SetBackgroundColor(FLinearColor(0.89f, 0.55f, 0.57f, 1.f));
    Close->AddChild(MakeText(WidgetTree, UIFont, FText::FromString(TEXT("  X  ")), 19, White, false));
    Close->OnClicked.AddDynamic(this, &UInvestoryMilestoneWidget::ClosePanel);
    UHorizontalBoxSlot* CloseSlot = Header->AddChildToHorizontalBox(Close);
    CloseSlot->SetVerticalAlignment(VAlign_Top);

    AddGap(WidgetTree, Main, 12.f);

    // Always-visible overall completion summary.
    UBorder* SummaryPanel = MakeBlock(WidgetTree, White, FMargin(16.f, 11.f));
    Main->AddChildToVerticalBox(SummaryPanel);
    UVerticalBox* SummaryContent = WidgetTree->ConstructWidget<UVerticalBox>();
    SummaryPanel->SetContent(SummaryContent);
    HeaderCount = MakeText(WidgetTree, UIFont,
        LOCTEXT("HeaderLoading", "กำลังโหลดข้อมูลเป้าหมาย..."), 18, Ink);
    SummaryContent->AddChildToVerticalBox(HeaderCount);
    AddGap(WidgetTree, SummaryContent, 7.f);
    USizeBox* OverallTrack = WidgetTree->ConstructWidget<USizeBox>();
    OverallTrack->SetHeightOverride(11.f);
    SummaryContent->AddChildToVerticalBox(OverallTrack);
    TotalProgress = WidgetTree->ConstructWidget<UProgressBar>();
    TotalProgress->SetFillColorAndOpacity(Teal);
    TotalProgress->SetPercent(0.f);
    OverallTrack->AddChild(TotalProgress);

    AddGap(WidgetTree, Main, 10.f);

    UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
    Main->AddChildToVerticalBox(Tabs);
    MilestoneTabButton = WidgetTree->ConstructWidget<UButton>();
    MilestoneTabLabel = MakeText(WidgetTree, UIFont,
        LOCTEXT("TabMilestones", "เป้าหมาย (8)"), 17, White, false);
    MilestoneTabButton->AddChild(MilestoneTabLabel);
    MilestoneTabButton->OnClicked.AddDynamic(this, &UInvestoryMilestoneWidget::ShowMilestones);
    UHorizontalBoxSlot* MilestoneSlot = Tabs->AddChildToHorizontalBox(MilestoneTabButton);
    MilestoneSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

    AchievementTabButton = WidgetTree->ConstructWidget<UButton>();
    AchievementTabLabel = MakeText(WidgetTree, UIFont,
        LOCTEXT("TabAchievements", "ความสำเร็จถาวร (12)"), 17, Ink, false);
    AchievementTabButton->AddChild(AchievementTabLabel);
    AchievementTabButton->OnClicked.AddDynamic(this, &UInvestoryMilestoneWidget::ShowAchievements);
    UHorizontalBoxSlot* AchievementSlot = Tabs->AddChildToHorizontalBox(AchievementTabButton);
    AchievementSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    AchievementSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));

    AddGap(WidgetTree, Main, 10.f);

    UBorder* ListArea = MakeBlock(WidgetTree, FLinearColor(0.96f, 0.94f, 0.88f, 1.f), FMargin(10.f));
    UVerticalBoxSlot* ListSlot = Main->AddChildToVerticalBox(ListArea);
    ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
    ListArea->SetContent(Scroll);
    Rows = WidgetTree->ConstructWidget<UVerticalBox>();
    Scroll->AddChild(Rows);

    AddGap(WidgetTree, Main, 9.f);
    UBorder* FooterBand = MakeBlock(WidgetTree, TealLight, FMargin(11.f, 7.f));
    Main->AddChildToVerticalBox(FooterBand);
    Toast = MakeText(WidgetTree, UIFont,
        LOCTEXT("NoPenalty", "ทุกเป้าหมายทำพร้อมกันได้  •  ไม่ผ่านไม่มีบทลงโทษ  •  รางวัลรับครั้งเดียว"),
        13, Teal);
    FooterBand->SetContent(Toast);

    ShowMilestones();
}

void UInvestoryMilestoneWidget::SetInvestorySources(
    UInvestoryEndlessComponent* InEndless, UInvestoryAchievementComponent* InAchievements)
{
    if (Endless) Endless->OnMilestoneUnlocked.RemoveDynamic(this, &UInvestoryMilestoneWidget::OnMilestoneUnlocked);
    if (Achievements) Achievements->OnAchievementUnlocked.RemoveDynamic(this, &UInvestoryMilestoneWidget::OnAchievementUnlocked);
    Endless = InEndless;
    Achievements = InAchievements;
    if (Endless) Endless->OnMilestoneUnlocked.AddUniqueDynamic(this, &UInvestoryMilestoneWidget::OnMilestoneUnlocked);
    if (Achievements) Achievements->OnAchievementUnlocked.AddUniqueDynamic(this, &UInvestoryMilestoneWidget::OnAchievementUnlocked);
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::NativeDestruct()
{
    if (Endless) Endless->OnMilestoneUnlocked.RemoveDynamic(this, &UInvestoryMilestoneWidget::OnMilestoneUnlocked);
    if (Achievements) Achievements->OnAchievementUnlocked.RemoveDynamic(this, &UInvestoryMilestoneWidget::OnAchievementUnlocked);
    Super::NativeDestruct();
}

void UInvestoryMilestoneWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    RefreshTimer += InDeltaTime;
    if (RefreshTimer >= 0.5f)
    {
        RefreshTimer = 0.f;
        RefreshEntries(); // Presentation only: does not award or alter any milestone.
    }
}

void UInvestoryMilestoneWidget::ShowMilestones()
{
    bAchievementsTab = false;
    if (MilestoneTabButton) MilestoneTabButton->SetBackgroundColor(Teal);
    if (AchievementTabButton) AchievementTabButton->SetBackgroundColor(FLinearColor(0.92f, 0.89f, 0.80f, 1.f));
    if (MilestoneTabLabel) MilestoneTabLabel->SetColorAndOpacity(FSlateColor(White));
    if (AchievementTabLabel) AchievementTabLabel->SetColorAndOpacity(FSlateColor(Ink));
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::ShowAchievements()
{
    bAchievementsTab = true;
    if (MilestoneTabButton) MilestoneTabButton->SetBackgroundColor(FLinearColor(0.92f, 0.89f, 0.80f, 1.f));
    if (AchievementTabButton) AchievementTabButton->SetBackgroundColor(Sky);
    if (MilestoneTabLabel) MilestoneTabLabel->SetColorAndOpacity(FSlateColor(Ink));
    if (AchievementTabLabel) AchievementTabLabel->SetColorAndOpacity(FSlateColor(White));
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::ClosePanel()
{
    RemoveFromParent();
}

void UInvestoryMilestoneWidget::OnMilestoneUnlocked(FName MilestoneId, FName RewardId)
{
    if (Toast)
    {
        Toast->SetText(FText::Format(
            LOCTEXT("MilestoneToast", "ทำเป้าหมายสำเร็จ: {0}  |  ได้รับรางวัลแล้ว"),
            FText::FromName(MilestoneId)));
    }
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::OnAchievementUnlocked(FName AchievementId)
{
    if (Toast)
    {
        Toast->SetText(FText::Format(
            LOCTEXT("AchievementToast", "ปลดล็อกความสำเร็จถาวร: {0}"),
            FText::FromName(AchievementId)));
    }
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::RefreshEntries()
{
    if (!Rows || !HeaderCount || !WidgetTree) return;

    struct FRowData
    {
        FText Title;
        FText Description;
        FText Reward;
        int32 Progress = 0;
        int32 Target = 1;
        bool bDone = false;
        int32 CompletionCount = 0;
    };
    TArray<FRowData> Data;
    int32 Complete = 0;

    if (!bAchievementsTab && Endless)
    {
        for (const FInvestoryMilestoneView& V : Endless->GetMilestoneCatalog())
        {
            FRowData R;
            R.Title = V.Title;
            R.Description = V.Objective;
            R.Reward = V.RewardDescription;
            R.Progress = V.Progress;
            R.Target = FMath::Max(1, V.Target);
            R.bDone = V.CompletionCount > 0;
            R.CompletionCount = V.CompletionCount;
            R.Title = FText::FromString(FString::Printf(TEXT("%s  |  ระดับ %d"), *V.Title.ToString(), V.CurrentLevel));
            Data.Add(R);
            if (R.bDone) ++Complete;
        }
    }
    else if (bAchievementsTab && Achievements)
    {
        for (const FInvestoryAchievementView& V : Achievements->GetAchievementCatalog())
        {
            FRowData R;
            R.Title = V.Title;
            R.Description = V.Requirement;
            R.Reward = LOCTEXT("PermanentBadge", "เก็บสะสมถาวรในโปรไฟล์ผู้เล่น");
            R.Progress = V.Progress;
            R.Target = FMath::Max(1, V.Target);
            R.bDone = V.bUnlocked;
            Data.Add(R);
            if (R.bDone) ++Complete;
        }
    }

    const int32 Total = Data.Num();
    // FText::Format supports runtime-selected localized templates. FString::Printf
    // requires a compile-time literal format in UE 5.7 and fails with a ternary.
    const FText SummaryFormat = bAchievementsTab
        ? LOCTEXT("AchievementsSummary", "ปลดล็อกแล้ว {0} / {1} ความสำเร็จ")
        : LOCTEXT("MilestonesSummary", "เคยสำเร็จ {0} / {1} เป้าหมาย • แต่ละเป้าหมายทำซ้ำและเลื่อนระดับได้");
    HeaderCount->SetText(FText::Format(SummaryFormat,
        FText::AsNumber(Complete), FText::AsNumber(Total)));
    if (TotalProgress) TotalProgress->SetPercent(Total > 0 ? float(Complete) / float(Total) : 0.f);
    if (MilestoneTabLabel) MilestoneTabLabel->SetText(FText::FromString(
        FString::Printf(TEXT("เป้าหมาย (%d)"), bAchievementsTab ? 8 : Total)));
    if (AchievementTabLabel) AchievementTabLabel->SetText(FText::FromString(
        FString::Printf(TEXT("ความสำเร็จถาวร (%d)"), bAchievementsTab ? Total : 12)));

    FString Key = FString::Printf(TEXT("%d:%d:%d"), bAchievementsTab ? 1 : 0, Complete, Total);
    for (const FRowData& R : Data)
    {
        Key += FString::Printf(TEXT("|%d:%d:%d:%s:%s:%s"), R.Progress, R.Target,
            R.CompletionCount, *R.Title.ToString(), *R.Description.ToString(), *R.Reward.ToString());
    }
    if (Key == LastRowsKey) return;
    LastRowsKey = Key;
    Rows->ClearChildren();

    for (int32 Index = 0; Index < Data.Num(); ++Index)
    {
        const FRowData& R = Data[Index];
        UBorder* TileOutline = MakeBlock(WidgetTree,
            R.bDone ? Teal : FLinearColor(0.86f, 0.80f, 0.67f, 1.f), FMargin(2.f));
        UVerticalBoxSlot* TileSlot = Rows->AddChildToVerticalBox(TileOutline);
        TileSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 9.f));
        UBorder* Tile = MakeBlock(WidgetTree,
            R.bDone ? FLinearColor(0.91f, 0.98f, 0.92f, 1.f) : White,
            FMargin(14.f, 11.f));
        TileOutline->SetContent(Tile);
        UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
        Tile->SetContent(Content);

        UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>();
        Content->AddChildToVerticalBox(Top);
        UBorder* NumberTag = MakeTag(WidgetTree, UIFont,
            FText::FromString(FString::Printf(TEXT("%02d"), Index + 1)),
            R.bDone ? Teal : Yellow, R.bDone ? White : Ink);
        Top->AddChildToHorizontalBox(NumberTag);
        UTextBlock* Title = MakeText(WidgetTree, UIFont, R.Title, 19, Ink);
        UHorizontalBoxSlot* NameSlot = Top->AddChildToHorizontalBox(Title);
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        NameSlot->SetPadding(FMargin(12.f, 3.f, 8.f, 0.f));
        UBorder* Status = MakeTag(WidgetTree, UIFont,
            R.bDone ? FText::FromString(FString::Printf(TEXT("ผ่านแล้ว %d ครั้ง"), R.CompletionCount)) : LOCTEXT("InProgress", "กำลังทำ"),
            R.bDone ? TealLight : FLinearColor(1.f, 0.92f, 0.72f, 1.f),
            R.bDone ? Teal : Ink);
        Top->AddChildToHorizontalBox(Status);

        UVerticalBoxSlot* DescSlot = Content->AddChildToVerticalBox(
            MakeText(WidgetTree, UIFont, R.Description, 15, Muted));
        DescSlot->SetPadding(FMargin(2.f, 8.f, 2.f, 9.f));

        UHorizontalBox* ProgressHeader = WidgetTree->ConstructWidget<UHorizontalBox>();
        Content->AddChildToVerticalBox(ProgressHeader);
        UTextBlock* ProgressLabel = MakeText(WidgetTree, UIFont,
            LOCTEXT("ProgressLabel", "ความคืบหน้า"), 13, Muted);
        UHorizontalBoxSlot* ProgressLabelSlot = ProgressHeader->AddChildToHorizontalBox(ProgressLabel);
        ProgressLabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        UTextBlock* ProgressCount = MakeText(WidgetTree, UIFont,
            FText::FromString(FString::Printf(TEXT("%d / %d"),
                FMath::Clamp(R.Progress, 0, R.Target), R.Target)),
            13, R.bDone ? Teal : Ink, false);
        ProgressHeader->AddChildToHorizontalBox(ProgressCount);

        AddGap(WidgetTree, Content, 4.f);
        USizeBox* TrackBox = WidgetTree->ConstructWidget<USizeBox>();
        TrackBox->SetHeightOverride(12.f);
        Content->AddChildToVerticalBox(TrackBox);
        UProgressBar* Progress = WidgetTree->ConstructWidget<UProgressBar>();
        Progress->SetPercent(FMath::Clamp(float(R.Progress) / float(R.Target), 0.f, 1.f));
        Progress->SetFillColorAndOpacity(R.bDone ? Teal : Yellow);
        TrackBox->AddChild(Progress);

        AddGap(WidgetTree, Content, 9.f);
        UBorder* RewardBand = MakeBlock(WidgetTree,
            R.bDone ? TealLight : FLinearColor(0.94f, 0.96f, 0.97f, 1.f),
            FMargin(10.f, 5.f));
        Content->AddChildToVerticalBox(RewardBand);
        const FText RewardText = FText::Format(
            bAchievementsTab ? LOCTEXT("PermanentReward", "รางวัลสะสม: {0}")
                             : LOCTEXT("MilestoneReward", "รางวัลภารกิจ: {0}"), R.Reward);
        RewardBand->SetContent(MakeText(WidgetTree, UIFont, RewardText, 14,
            R.bDone ? Teal : Ink));
    }
}

#undef LOCTEXT_NAMESPACE
