#include "GLSPlayerController.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GLSCharacter.h"
#include "GLSData.h"
#include "GLSGameMode.h"
#include "GLSLootContainer.h"
#include "GLSSaveGame.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SWeakWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace GLS;

// --- Slate helpers ---------------------------------------------------------------------------------
namespace
{
	const FLinearColor ColText = FLinearColor::FromSRGBColor(FColor(0xe9, 0xe6, 0xda));
	const FLinearColor ColMuted = FLinearColor::FromSRGBColor(FColor(0x9a, 0x9d, 0x90));
	const FLinearColor ColTeal = FLinearColor::FromSRGBColor(FColor(0x4d, 0xe0, 0xc2));
	const FLinearColor ColGold = FLinearColor::FromSRGBColor(FColor(0xff, 0xc9, 0x40));
	const FLinearColor ColRed = FLinearColor::FromSRGBColor(FColor(0xe0, 0x5a, 0x3c));
	const FLinearColor ColCard(0.006f, 0.008f, 0.006f, 0.96f);
	const FLinearColor ColTile(0.018f, 0.022f, 0.017f, 1.f);
	const FLinearColor ColBtn(0.06f, 0.075f, 0.055f, 1.f);
	const FLinearColor ColGo(0.05f, 0.45f, 0.35f, 1.f);

	FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	const FSlateBrush* White()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	TSharedRef<SWidget> Txt(const FString& Str, int32 Size, const FLinearColor& C, bool bBold = false, bool bWrap = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Str)).Font(Font(Size, bBold)).ColorAndOpacity(FSlateColor(C)).AutoWrapText(bWrap);
	}

	TSharedRef<SWidget> Btn(const FString& Label, TFunction<void()> OnClick, bool bEnabled = true, const FLinearColor& Col = ColBtn, int32 Size = 12)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(Col)
			.ContentPadding(FMargin(12.f, 6.f))
			.HAlign(HAlign_Center)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				Txt(Label, Size, FLinearColor::White, true)
			];
	}

	TSharedRef<SWidget> Card(TSharedRef<SWidget> Content, float Pad = 22.f)
	{
		return SNew(SBorder).BorderImage(White()).BorderBackgroundColor(ColCard).Padding(FMargin(Pad))[Content];
	}

	/** Dims the whole screen and centers a fixed-size card on it. */
	TSharedRef<SWidget> Screen(TSharedRef<SWidget> Content, float W, float H)
	{
		return SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(W).HeightOverride(H)[Card(Content)]
			];
	}

	/** A panel pinned to the right edge that lets clicks elsewhere reach the game. */
	TSharedRef<SWidget> SidePanel(TSharedRef<SWidget> Content)
	{
		return SNew(SBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.f, 0.f, 18.f, 0.f))
			[
				SNew(SBox).WidthOverride(330.f).MaxDesiredHeight(620.f)[Card(Content, 14.f)]
			];
	}

	FString ItemName(FName Id)
	{
		const FItemDef* D = Item(Id);
		return D ? D->Name : Id.ToString();
	}

	FLinearColor ItemColor(FName Id)
	{
		const FItemDef* D = Item(Id);
		return RarityColor(D ? D->Rarity : 0);
	}
}

// --- Lifecycle -------------------------------------------------------------------------------------

AGLSGameMode* AGLSPlayerController::GM() const
{
	return GetWorld() ? Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
}

AGLSCharacter* AGLSPlayerController::Raider() const
{
	return Cast<AGLSCharacter>(GetPawn());
}

void AGLSPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;

	SAssignNew(Root, SBox).Visibility(EVisibility::SelfHitTestInvisible);
	RootHolder = SNew(SWeakWidget).PossiblyNullContent(Root);
	if (UGameViewportClient* VC = GetWorld()->GetGameViewport())
	{
		VC->AddViewportWidgetContent(RootHolder.ToSharedRef(), 10);
	}
}

void AGLSPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (RootHolder.IsValid())
	{
		if (UGameViewportClient* VC = GetWorld()->GetGameViewport())
		{
			VC->RemoveViewportWidgetContent(RootHolder.ToSharedRef());
		}
	}
	Root.Reset();
	RootHolder.Reset();
	Super::EndPlay(Reason);
}

void AGLSPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	AGLSGameMode* G = GM();
	if (!G || !Root.IsValid()) return;

	// Camera: the raider in a raid, the fly-over camera otherwise.
	AActor* WantView = G->Phase == EGLSPhase::Raid ? static_cast<AActor*>(GetPawn()) : static_cast<AActor*>(G->GetMenuCamera());
	if (WantView && GetViewTarget() != WantView) SetViewTarget(WantView);

	if (G->IsRaidLive()) HandleRaidInput(Dt);

	const AGLSCharacter* R = Raider();
	const AGLSLootContainer* Loot = G->OpenLoot.Get();
	const int32 BagNum = R ? R->Bag.Num() : 0;
	const int32 LootNum = Loot ? Loot->Items.Num() * 100 + Loot->Revealed : -1;
	if (BuiltVersion != G->UiVersion || BuiltBag != BagNum || BuiltLootCount != LootNum)
	{
		BuiltVersion = G->UiVersion;
		BuiltBag = BagNum;
		BuiltLootCount = LootNum;
		RebuildUI();
	}
	ApplyInputMode();
}

void AGLSPlayerController::HandleRaidInput(float Dt)
{
	AGLSGameMode* G = GM();
	AGLSCharacter* R = Raider();
	if (!G || !R) return;

	const bool bPanel = G->OpenLoot.IsValid() || G->bInventoryOpen;

	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::P))
	{
		if (G->OpenLoot.IsValid()) G->CloseLoot();
		else if (G->bInventoryOpen) G->ToggleInventory();
		else G->SetPaused(true);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::E)) G->Interact();
	if (WasInputKeyJustPressed(EKeys::F)) G->TakeAll();
	if (WasInputKeyJustPressed(EKeys::Tab) || WasInputKeyJustPressed(EKeys::I)) G->ToggleInventory();
	if (WasInputKeyJustPressed(EKeys::R)) R->Reload();
	if (WasInputKeyJustPressed(EKeys::H)) R->Heal();
	if (WasInputKeyJustPressed(EKeys::T)) R->ToggleTorch();

	// Mouse look, slowed while zoomed.
	if (!bPanel)
	{
		float DX = 0.f, DY = 0.f;
		GetInputMouseDelta(DX, DY);
		const float Zoom = R->Camera ? R->Camera->FieldOfView / 90.f : 1.f;
		FRotator Rot = GetControlRotation();
		Rot.Yaw += DX * 2.5f * MouseSensitivity * Zoom;
		Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + DY * 2.5f * MouseSensitivity * Zoom, -85.f, 85.f);
		Rot.Roll = 0.f;
		SetControlRotation(Rot);
	}

	FGLSInput In;
	In.Forward = (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down) ? 1.f : 0.f);
	In.Right = (IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	In.bFire = IsInputKeyDown(EKeys::LeftMouseButton);
	In.bAim = IsInputKeyDown(EKeys::RightMouseButton);
	In.bSprint = IsInputKeyDown(EKeys::LeftShift);
	In.bJump = IsInputKeyDown(EKeys::SpaceBar);
	In.bBlocked = bPanel;
	R->TickRaid(Dt, In);
}

void AGLSPlayerController::ApplyInputMode()
{
	AGLSGameMode* G = GM();
	if (!G) return;
	FString Key;
	if (G->Phase != EGLSPhase::Raid || G->bPaused) Key = TEXT("ui");
	else if (G->OpenLoot.IsValid() || G->bInventoryOpen) Key = TEXT("both");
	else Key = TEXT("game");
	if (Key == InputModeKey) return;
	InputModeKey = Key;

	if (Key == TEXT("game"))
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
	}
	else if (Key == TEXT("both"))
	{
		FInputModeGameAndUI M;
		M.SetHideCursorDuringCapture(false);
		M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(M);
		bShowMouseCursor = true;
	}
	else
	{
		FInputModeUIOnly M;
		M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(M);
		bShowMouseCursor = true;
	}
}

void AGLSPlayerController::RebuildUI()
{
	AGLSGameMode* G = GM();
	if (!G || !Root.IsValid()) return;
	switch (G->Phase)
	{
	case EGLSPhase::Hideout: Root->SetContent(BuildHideout()); return;
	case EGLSPhase::Summary: Root->SetContent(BuildSummary()); return;
	default: break;
	}
	if (G->bPaused) Root->SetContent(BuildPause());
	else if (G->OpenLoot.IsValid()) Root->SetContent(BuildLootPanel());
	else if (G->bInventoryOpen) Root->SetContent(BuildInventoryPanel());
	else Root->SetContent(SNullWidget::NullWidget);
}

// --- Screens ---------------------------------------------------------------------------------------

TSharedRef<SWidget> AGLSPlayerController::BuildHideout()
{
	AGLSGameMode* G = GM();
	UGLSSaveGame* Sv = G ? G->Save() : nullptr;
	if (!Sv) return SNullWidget::NullWidget;

	// Stash, most valuable first.
	TArray<int32> Order;
	for (int32 i = 0; i < Sv->Stash.Num(); ++i) Order.Add(i);
	Order.Sort([Sv](int32 A, int32 B)
	{
		const FItemDef* DA = Item(Sv->Stash[A]);
		const FItemDef* DB = Item(Sv->Stash[B]);
		return (DA ? DA->Value : 0) > (DB ? DB->Value : 0);
	});
	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(4.f));
	for (int32 n = 0; n < Order.Num(); ++n)
	{
		const int32 Idx = Order[n];
		const FName Id = Sv->Stash[Idx];
		const FItemDef* D = Item(Id);
		Grid->AddSlot(n % 3, n / 3)
		[
			SNew(SBorder).BorderImage(White()).BorderBackgroundColor(ColTile).Padding(FMargin(8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(3.f)[SNew(SBorder).BorderImage(White()).BorderBackgroundColor(ItemColor(Id))]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Txt(ItemName(Id), 11, ItemColor(Id), true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 6.f)[Txt(Fmt(D ? D->Value : 0) + TEXT(" cr"), 10, ColMuted)]
				+ SVerticalBox::Slot().AutoHeight()[Btn(TEXT("Sell"), [this, Idx]() { if (AGLSGameMode* M = GM()) M->SellItem(Idx); })]
			]
		];
	}

	int32 LootValue = 0;
	for (FName Id : Sv->Stash)
	{
		const FItemDef* D = Item(Id);
		if (D && !D->bGun && !D->Heal && !IsAttachment(Id)) LootValue += D->Value;
	}

	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Txt(TEXT("Loadout"), 15, ColText, true)];
	for (FName GunId : G->LoadoutGuns())
	{
		const FGunDef* GD = Gun(GunId);
		const bool bSel = Sv->Equipped == GunId;
		const FString Info = GunId == TEXT("pistol") ? TEXT("Free, never lost") : FString::Printf(TEXT("%d dmg · %d rds"), FMath::RoundToInt(GD->Damage), GD->Mag);
		Right->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			Btn(FString::Printf(TEXT("%s%s   (%s)"), bSel ? TEXT("> ") : TEXT(""), *GD->Name, *Info),
				[this, GunId]() { if (AGLSGameMode* M = GM()) M->Equip(GunId); }, true, bSel ? ColGo : ColBtn)
		];
	}
	TArray<FName> Meds = G->MedsToBring();
	TArray<FString> MedNames;
	for (FName M : Meds) MedNames.Add(ItemName(M));
	Right->AddSlot().AutoHeight().Padding(0.f, 8.f)
	[
		Txt(Meds.Num() ? TEXT("Bringing ") + FString::Join(MedNames, TEXT(", ")) + TEXT(" from your stash.") : TEXT("No meds in stash. Buy some below. Attachments you find (lights, red dots, suppressors, drum mags) go on your gun automatically."), 11, ColMuted, false, true)
	];
	Right->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 14.f)
	[
		Btn(TEXT("Deploy to the zone"), [this]() { if (AGLSGameMode* M = GM()) M->Deploy(); }, true, ColGo, 15)
	];
	Right->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Txt(TEXT("Trader"), 15, ColText, true)];
	for (const FShopEntry& E : Shop())
	{
		const FName Id = E.Id;
		Right->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Txt(ItemName(Id), 12, ItemColor(Id), true)]
				+ SVerticalBox::Slot().AutoHeight()[Txt(E.Desc, 10, ColMuted)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Btn(Fmt(E.Price) + TEXT(" cr"), [this, Id]() { if (AGLSGameMode* M = GM()) M->Buy(Id); }, Sv->Credits >= E.Price)
			]
		];
	}
	Right->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
	[
		Btn(G->ResetClicks > 0 ? TEXT("Click again to wipe progress") : TEXT("Reset progress"),
			[this]() { if (AGLSGameMode* M = GM()) M->ResetProgress(); }, true, G->ResetClicks > 0 ? ColRed : ColBtn, 10)
	];

	const FString Stats = FString::Printf(TEXT("Raids %d     Extracted %d     Kills %d     Best haul %s cr"),
		Sv->Raids, Sv->Extracts, Sv->Kills, *Fmt(Sv->BestHaul));

	TSharedRef<SWidget> Content =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Txt(TEXT("Hideout"), 26, ColText, true)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Txt(Fmt(Sv->Credits) + TEXT(" cr"), 20, ColGold, true)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 14.f)[Txt(Stats, 11, ColMuted)]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(.58f).Padding(0.f, 0.f, 18.f, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						Txt(FString::Printf(TEXT("Stash  (%d items · %s cr)"), Sv->Stash.Num(), *Fmt(ValueOf(Sv->Stash))), 15, ColText, true)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						LootValue > 0
							? Btn(FString::Printf(TEXT("Sell all loot (%s cr)"), *Fmt(LootValue)), [this]() { if (AGLSGameMode* M = GM()) M->SellAllLoot(); })
							: SNullWidget::NullWidget
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					Sv->Stash.Num()
						? StaticCastSharedRef<SWidget>(SNew(SScrollBox) + SScrollBox::Slot()[Grid])
						: Txt(TEXT("Empty. Everything you extract lands here."), 12, ColMuted)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(.42f)
			[
				SNew(SScrollBox) + SScrollBox::Slot()[Right]
			]
		];
	return Screen(Content, 1040.f, 700.f);
}

TSharedRef<SWidget> AGLSPlayerController::BuildSummary()
{
	AGLSGameMode* G = GM();
	if (!G) return SNullWidget::NullWidget;
	const bool bOk = G->LastEnd == TEXT("ext");
	const FString Title = bOk ? TEXT("Extracted") : G->LastEnd == TEXT("dead") ? TEXT("Killed in action") : G->LastEnd == TEXT("mia") ? TEXT("Missing in action") : TEXT("Raid abandoned");
	const FString Lead = bOk ? TEXT("Everything you carried is now in your stash.")
		: G->LastEnd == TEXT("mia") ? TEXT("The exits closed before you got out. Your gear is gone.")
		: TEXT("Your weapon and backpack stay in the zone.");
	const FString Body = FString::Printf(TEXT("%s %d kill%s, %s in the zone."), *Lead, G->LastKills, G->LastKills == 1 ? TEXT("") : TEXT("s"), *FmtTime(G->LastTimeInZone));
	const FString Big = bOk ? FString::Printf(TEXT("%s%s cr"), G->LastNet >= 0 ? TEXT("+") : TEXT(""), *Fmt(G->LastNet)) : FString::Printf(TEXT("-%s cr"), *Fmt(G->LastNet));
	const FLinearColor Col = bOk ? ColTeal : ColRed;

	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (FName Id : G->LastCarried)
	{
		const FItemDef* D = Item(Id);
		List->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[Txt(ItemName(Id), 12, ItemColor(Id))]
			+ SHorizontalBox::Slot().AutoWidth()[Txt(Fmt(D ? D->Value : 0) + TEXT(" cr"), 12, ColMuted)]
		];
	}
	if (G->LastCarried.Num() == 0) List->AddSlot().AutoHeight()[Txt(TEXT("You carried nothing out."), 12, ColMuted)];

	TSharedRef<SWidget> Content =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Txt(Title, 26, Col, true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)[Txt(Body, 12, ColText, false, true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Txt(Big, 34, Col, true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[Txt(bOk ? TEXT("Net haul after the gear you brought in") : TEXT("Value of gear and loot lost"), 11, ColMuted)]
		+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
		[
			Btn(TEXT("Back to hideout"), [this]() { if (AGLSGameMode* M = GM()) M->GoHome(); }, true, ColGo, 15)
		];
	return Screen(Content, 560.f, 560.f);
}

TSharedRef<SWidget> AGLSPlayerController::BuildPause()
{
	AGLSGameMode* G = GM();
	TSharedRef<SWidget> Content =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Txt(TEXT("Paused"), 26, ColText, true)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 18.f)
		[
			Txt(FString::Printf(TEXT("%s left on the raid clock."), *FmtTime(G ? G->TimeLeft : 0.f)), 12, ColMuted)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			Btn(TEXT("Resume"), [this]() { if (AGLSGameMode* M = GM()) M->SetPaused(false); }, true, ColGo, 14)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Btn(TEXT("Abandon raid"), [this]() { if (AGLSGameMode* M = GM()) M->EndRaid(TEXT("quit")); }, true, ColBtn, 14)
		];
	return Screen(Content, 380.f, 250.f);
}

TSharedRef<SWidget> AGLSPlayerController::BuildLootPanel()
{
	AGLSGameMode* G = GM();
	AGLSLootContainer* C = G ? G->OpenLoot.Get() : nullptr;
	AGLSCharacter* R = Raider();
	if (!C || !R) return SNullWidget::NullWidget;

	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight()[Txt(C->DisplayName(), 16, ColText, true)];
	Box->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)
	[
		Txt(C->Revealed < C->Items.Num() ? TEXT("Searching...") : C->Items.Num() ? TEXT("Click an item to take it") : TEXT("Empty"), 10, ColMuted)
	];
	for (int32 i = 0; i < C->Items.Num(); ++i)
	{
		if (i < C->Revealed)
		{
			const FName Id = C->Items[i];
			const FItemDef* D = Item(Id);
			const FString Extra = D && D->Ammo ? FString::Printf(TEXT("+%d rounds"), D->Ammo) : Fmt(D ? D->Value : 0) + TEXT(" cr");
			Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SButton).IsFocusable(false).ButtonColorAndOpacity(ColTile).ContentPadding(FMargin(8.f, 5.f))
				.OnClicked_Lambda([this, i]() { if (AGLSGameMode* M = GM()) M->TakeItem(i); return FReply::Handled(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[Txt(ItemName(Id), 12, ItemColor(Id), true)]
					+ SHorizontalBox::Slot().AutoWidth()[Txt(Extra, 11, ColMuted)]
				]
			];
		}
		else
		{
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[Txt(TEXT("???"), 12, ColMuted)];
		}
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)
	[
		Btn(TEXT("Take all  (F)"), [this]() { if (AGLSGameMode* M = GM()) M->TakeAll(); }, C->Revealed > 0, ColGo)
	];
	Box->AddSlot().AutoHeight()
	[
		Txt(FString::Printf(TEXT("Backpack %d/%d · E to close"), R->Bag.Num(), BagSize), 10, ColMuted)
	];
	return SidePanel(SNew(SScrollBox) + SScrollBox::Slot()[Box]);
}

TSharedRef<SWidget> AGLSPlayerController::BuildInventoryPanel()
{
	AGLSCharacter* R = Raider();
	if (!R) return SNullWidget::NullWidget;

	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight()[Txt(FString::Printf(TEXT("Backpack %d/%d"), R->Bag.Num(), BagSize), 16, ColText, true)];
	Box->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)
	[
		Txt(FString::Printf(TEXT("%s cr carried · %s · %d spare rounds"), *Fmt(ValueOf(R->Bag)), *Gun(R->GunId)->Name, R->Reserve), 10, ColMuted, false, true)
	];
	for (int32 i = 0; i < R->Bag.Num(); ++i)
	{
		const FName Id = R->Bag[i];
		const FItemDef* D = Item(Id);
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SBorder).BorderImage(White()).BorderBackgroundColor(ColTile).Padding(FMargin(8.f, 4.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Txt(ItemName(Id), 12, ItemColor(Id), true)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
				[
					D && D->Heal ? Btn(TEXT("Use"), [this, i]() { if (AGLSGameMode* M = GM()) M->UseItem(i); }, true, ColGo, 10) : SNullWidget::NullWidget
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					Btn(TEXT("Drop"), [this, i]() { if (AGLSGameMode* M = GM()) M->DropItem(i); }, true, ColBtn, 10)
				]
			]
		];
	}
	if (R->Bag.Num() == 0) Box->AddSlot().AutoHeight()[Txt(TEXT("Empty. Search crates, cabinets and safes."), 11, ColMuted, false, true)];
	Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[Txt(R->Bag.Contains(TEXT("light")) ? TEXT("Tab to close · H to heal · T weapon light") : TEXT("Tab to close · H to heal"), 10, ColMuted)];
	return SidePanel(SNew(SScrollBox) + SScrollBox::Slot()[Box]);
}
