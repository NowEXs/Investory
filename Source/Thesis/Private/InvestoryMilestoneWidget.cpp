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

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Styling/SlateTypes.h"

#define LOCTEXT_NAMESPACE "InvestoryMilestoneUI"

namespace
{
const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(65,42,39));
const FLinearColor Teal = FLinearColor::FromSRGBColor(FColor(12,102,83));
const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(92,74,66));
const FLinearColor Yellow = FLinearColor::FromSRGBColor(FColor(245,152,40));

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

    // Coordinates use the original artwork. Scale the entire tree, including hit boxes.
    UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
    Fit->SetStretch(EStretch::ScaleToFit);
    Fit->SetStretchDirection(EStretchDirection::DownOnly);
    auto* FitSlot = Root->AddChildToOverlay(Fit);
    FitSlot->SetHorizontalAlignment(HAlign_Fill);
    FitSlot->SetVerticalAlignment(VAlign_Fill);
    FitSlot->SetPadding(FMargin(12.f));
    auto* Frame = WidgetTree->ConstructWidget<USizeBox>();
    Frame->SetWidthOverride(1448.f);
    Frame->SetHeightOverride(1086.f);
    auto* FitChild = CastChecked<UScaleBoxSlot>(Fit->AddChild(Frame));
    FitChild->SetHorizontalAlignment(HAlign_Center);
    FitChild->SetVerticalAlignment(VAlign_Center);
    auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
    Frame->AddChild(Canvas);
    auto Place = [Canvas](UWidget* Child, float X, float Y, float W, float H)
    {
        auto* Cell = Canvas->AddChildToCanvas(Child);
        Cell->SetPosition(FVector2D(X,Y));
        Cell->SetSize(FVector2D(W,H));
    };
    auto* Art = FImageUtils::ImportFileAsTexture2D(
        FPaths::Combine(FPaths::ProjectContentDir(), TEXT("InvestoryArt/Milestone.png")));
    if (Art)
    {
        auto* Image = WidgetTree->ConstructWidget<UImage>();
        Image->SetBrushFromTexture(Art, false);
        Image->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Image,0,0,1448,1086);
    }
    else
    {
        Place(MakeBlock(WidgetTree,FLinearColor(1.f,.91f,.76f)),80,80,1288,945);
    }
    auto Label = [this](const TCHAR* Value, int32 Size)
    {
        auto* T = MakeText(WidgetTree,UIFont,FText::FromString(Value),Size,Ink,false);
        T->SetJustification(ETextJustify::Center);
        return T;
    };
    auto Button = [this](UTextBlock* T)
    {
        auto* B = WidgetTree->ConstructWidget<UButton>();
        FButtonStyle Style;
        Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
        Style.Hovered = Style.Normal;
        Style.Pressed = Style.Normal;
        B->SetStyle(Style);
        B->AddChild(T);
        return B;
    };
    Place(Label(TEXT("เป้าหมายและความสำเร็จ"),35),288,111,590,82);
    HeaderCount = Label(TEXT(""),21);
    Place(HeaderCount,877,126,296,60);
    TotalProgress = WidgetTree->ConstructWidget<UProgressBar>();
    TotalProgress->SetFillColorAndOpacity(Teal);
    Place(TotalProgress,904,189,242,13);
    auto* Close = Button(Label(TEXT("X"),36));
    Close->OnClicked.AddDynamic(this,&UInvestoryMilestoneWidget::ClosePanel);
    Place(Close,1204,102,130,122);
    MilestoneTabLabel = Label(TEXT("เป้าหมาย"),24);
    AchievementTabLabel = Label(TEXT("ความสำเร็จถาวร"),24);
    MilestoneTabButton = Button(MilestoneTabLabel);
    AchievementTabButton = Button(AchievementTabLabel);
    MilestoneTabButton->OnClicked.AddDynamic(this,&UInvestoryMilestoneWidget::ShowMilestones);
    AchievementTabButton->OnClicked.AddDynamic(this,&UInvestoryMilestoneWidget::ShowAchievements);
    Place(MilestoneTabButton,176,264,416,79);
    Place(AchievementTabButton,608,264,414,79);
    // Replace the painted scrollbar with a page position indicator.
    auto* Track = WidgetTree->ConstructWidget<UProgressBar>();
    Track->SetBarFillType(EProgressBarFillType::TopToBottom);
    Track->SetFillColorAndOpacity(Teal);
    Place(Track,1272,370,32,502);
    PageTrack = Track;
    Rows = WidgetTree->ConstructWidget<UVerticalBox>();
    Place(Rows,160,380,1100,492);
    auto* Back = Button(Label(TEXT("<"),28));
    auto* Forward = Button(Label(TEXT(">"),28));
    Back->OnClicked.AddDynamic(this,&UInvestoryMilestoneWidget::PreviousPage);
    Forward->OnClicked.AddDynamic(this,&UInvestoryMilestoneWidget::NextPage);
    PageLabel = Label(TEXT(""),20);
    Place(Back,1030,268,61,73);
    Place(PageLabel,1092,280,125,60);
    Place(Forward,1218,268,65,73);
    Toast = Label(TEXT(""),19);
    Place(Toast,222,934,966,65);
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

void UInvestoryMilestoneWidget::PreviousPage()
{
    PageIndex = (PageIndex + PageCount - 1) % PageCount;
    RefreshEntries();
}

void UInvestoryMilestoneWidget::NextPage()
{
    PageIndex = (PageIndex + 1) % PageCount;
    RefreshEntries();
}

void UInvestoryMilestoneWidget::ShowMilestones()
{
    bAchievementsTab = false;
    PageIndex = 0;
    MilestoneTabButton->SetRenderOpacity(1.f);
    AchievementTabButton->SetRenderOpacity(.58f);
    Toast->SetText(LOCTEXT("Levels","ทำพร้อมกันได้ทุกข้อ ผ่านแล้วขึ้นระดับใหม่และรับรางวัลเท่าเดิม"));
    LastRowsKey.Reset();
    RefreshEntries();
}

void UInvestoryMilestoneWidget::ShowAchievements()
{
    bAchievementsTab = true;
    PageIndex = 0;
    AchievementTabButton->SetRenderOpacity(1.f);
    MilestoneTabButton->SetRenderOpacity(.58f);
    Toast->SetText(LOCTEXT("Forever","ปลดล็อกครั้งเดียว เก็บสะสมข้ามเกม"));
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
        ? LOCTEXT("AchievementsSummary", "ปลดล็อก {0} / {1}")
        : LOCTEXT("MilestonesSummary", "เคยผ่าน {0} / {1}");
    HeaderCount->SetText(FText::Format(SummaryFormat,
        FText::AsNumber(Complete), FText::AsNumber(Total)));
    if (TotalProgress) TotalProgress->SetPercent(Total > 0 ? float(Complete) / float(Total) : 0.f);
    if (MilestoneTabLabel) MilestoneTabLabel->SetText(FText::FromString(
        FString::Printf(TEXT("เป้าหมาย (%d)"), bAchievementsTab ? 8 : Total)));
    if (AchievementTabLabel) AchievementTabLabel->SetText(FText::FromString(
        FString::Printf(TEXT("ความสำเร็จถาวร (%d)"), bAchievementsTab ? Total : 12)));

    PageCount = FMath::Max(1,(Total+2)/3);
    PageIndex = FMath::Clamp(PageIndex,0,PageCount-1);
    FString Key = FString::Printf(TEXT("%d:%d:%d"), bAchievementsTab ? 1 : 0, Complete, Total);
    for (const FRowData& R : Data)
    {
        Key += FString::Printf(TEXT("|%d:%d:%d:%s:%s:%s"), R.Progress, R.Target,
            R.CompletionCount, *R.Title.ToString(), *R.Description.ToString(), *R.Reward.ToString());
    }
    Key += FString::Printf(TEXT("#%d"), PageIndex);
    if (Key == LastRowsKey) return;
    LastRowsKey = Key;
    PageTrack->SetPercent(float(PageIndex+1)/float(PageCount));
    PageLabel->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"),PageIndex+1,PageCount)));
    Rows->ClearChildren();

    for (int32 Index = PageIndex*3; Index < FMath::Min(Total,PageIndex*3+3); ++Index)
    {
        const FRowData& R = Data[Index];
        auto* Box = WidgetTree->ConstructWidget<USizeBox>();
        Box->SetHeightOverride(166.f);
        Rows->AddChildToVerticalBox(Box);
        auto* Entry = WidgetTree->ConstructWidget<UCanvasPanel>();
        Box->AddChild(Entry);
        auto Cell = [this,Entry](UWidget* W, float X, float Y, float Width, float Height)
        {
            auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
            Scale->SetStretch(EStretch::ScaleToFit);
            Scale->SetStretchDirection(EStretchDirection::DownOnly);
            auto* Inner = CastChecked<UScaleBoxSlot>(Scale->AddChild(W));
            Inner->SetHorizontalAlignment(HAlign_Left);
            Inner->SetVerticalAlignment(VAlign_Center);
            auto* C = Entry->AddChildToCanvas(Scale);
            C->SetPosition(FVector2D(X,Y));
            C->SetSize(FVector2D(Width,Height));
        };
        Cell(MakeText(WidgetTree,UIFont,R.Title,23,Ink,false),25,5,807,47);
        const FText State = bAchievementsTab
            ? (R.bDone ? LOCTEXT("Done","ปลดล็อกแล้ว") : LOCTEXT("Locked","ยังไม่ปลดล็อก"))
            : FText::Format(LOCTEXT("Times","ผ่านแล้ว {0} ครั้ง"),FText::AsNumber(R.CompletionCount));
        Cell(MakeText(WidgetTree,UIFont,State,18,Teal,false),864,6,210,45);
        Cell(MakeText(WidgetTree,UIFont,R.Description,18,Muted,false),25,48,1048,45);
        Cell(MakeText(WidgetTree,UIFont,R.Reward,16,Teal,false),25,92,660,43);
        const int32 Value = bAchievementsTab && R.bDone ? R.Target : FMath::Clamp(R.Progress,0,R.Target);
        auto* Bar = WidgetTree->ConstructWidget<UProgressBar>();
        Bar->SetPercent(float(Value)/float(R.Target));
        Bar->SetFillColorAndOpacity(Value == R.Target ? Teal : Yellow);
        auto* BarSlot = Entry->AddChildToCanvas(Bar);
        BarSlot->SetPosition(FVector2D(700,106));
        BarSlot->SetSize(FVector2D(237,17));
        Cell(MakeText(WidgetTree,UIFont,FText::FromString(FString::Printf(TEXT("%d / %d"),Value,R.Target)),17,Ink,false),953,91,127,45);
    }
}

#undef LOCTEXT_NAMESPACE
