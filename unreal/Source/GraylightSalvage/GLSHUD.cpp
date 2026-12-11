#include "GLSHUD.h"

#include "Camera/CameraComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "GLSCharacter.h"
#include "GLSData.h"
#include "GLSExtractZone.h"
#include "GLSGameMode.h"
#include "GLSLevelBuilder.h"
#include "GLSLootContainer.h"

using namespace GLS;

namespace
{
	const FLinearColor Teal = FLinearColor::FromSRGBColor(FColor(0x4d, 0xe0, 0xc2));
	const FLinearColor TextCol = FLinearColor::FromSRGBColor(FColor(0xe9, 0xe6, 0xda));
	const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(0x9a, 0x9d, 0x90));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(0xe0, 0x4a, 0x30));
	const FLinearColor Panel(0.f, 0.f, 0.f, 0.55f);
}

void AGLSHUD::TextAt(const FString& Text, float X, float Y, const FLinearColor& Col, UFont* Font, float Scale, float AlignX)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.7f), X - W * AlignX + 1.f, Y + 1.f, Font, Scale);
	DrawText(Text, Col, X - W * AlignX, Y, Font, Scale);
}

void AGLSHUD::DrawHUD()
{
	Super::DrawHUD();
	AGLSGameMode* G = GetWorld() ? Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
	AGLSCharacter* R = G ? G->GetRaider() : nullptr;
	if (!G || !R || G->Phase != EGLSPhase::Raid || !R->bInRaid || !Canvas) return;

	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float Ui = FMath::Max(.6f, H / 1080.f);
	const float CX = W / 2, CY = H / 2;
	UFont* Big = GEngine->GetLargeFont();
	UFont* Med = GEngine->GetMediumFont();
	const FGunDef* Gd = Gun(R->GunId);

	// Damage / low health vignette.
	const float LowA = (1.f - R->Hp / 100.f) * .55f + (R->HurtT > 0.f ? R->HurtT * .35f : 0.f);
	if (LowA > .02f)
	{
		const FLinearColor V(.6f, .03f, .03f, LowA * .55f);
		const float E = H * .1f;
		DrawRect(V, 0, 0, W, E);
		DrawRect(V, 0, H - E, W, E);
		DrawRect(V, 0, E, E, H - 2 * E);
		DrawRect(V, W - E, E, E, H - 2 * E);
		DrawRect(FLinearColor(.6f, .03f, .03f, LowA * .12f), 0, 0, W, H);
	}

	// Crosshair, or the DMR scope.
	if (R->IsAiming() && R->GunId == TEXT("dmr") && R->Camera->FieldOfView < 50.f)
	{
		const float S2 = H * .86f;
		const float L = CX - S2 / 2, T = CY - S2 / 2;
		DrawRect(FLinearColor::Black, 0, 0, L, H);
		DrawRect(FLinearColor::Black, L + S2, 0, W - L - S2, H);
		DrawRect(FLinearColor::Black, L, 0, S2, T);
		DrawRect(FLinearColor::Black, L, T + S2, S2, H - T - S2);
		DrawLine(L, CY, L + S2, CY, FLinearColor(0, 0, 0, .9f), 1.5f);
		DrawLine(CX, T, CX, T + S2, FLinearColor(0, 0, 0, .9f), 1.5f);
		DrawRect(Red, CX - 2, CY - 2, 4, 4);
	}
	else
	{
		const float Gap = ((R->IsAiming() ? 3.f : 7.f) + R->CurrentSpread() * 160.f) * Ui;
		const float Len = 8.f * Ui;
		const FLinearColor C(1, 1, 1, .9f);
		DrawLine(CX - Gap - Len, CY, CX - Gap, CY, C, 2.f);
		DrawLine(CX + Gap, CY, CX + Gap + Len, CY, C, 2.f);
		DrawLine(CX, CY - Gap - Len, CX, CY - Gap, C, 2.f);
		DrawLine(CX, CY + Gap, CX, CY + Gap + Len, C, 2.f);
	}
	if (R->HitMarkerT > 0.f)
	{
		const FLinearColor C = R->bHitMarkerKill ? Red : FLinearColor::White;
		const float A = 6.f * Ui, B = 13.f * Ui;
		DrawLine(CX - B, CY - B, CX - A, CY - A, C, 2.f);
		DrawLine(CX + B, CY - B, CX + A, CY - A, C, 2.f);
		DrawLine(CX - B, CY + B, CX - A, CY + A, C, 2.f);
		DrawLine(CX + B, CY + B, CX + A, CY + A, C, 2.f);
	}

	DrawExtractMarkers(Ui);

	// Timer and open extracts.
	TArray<FString> Names;
	for (AGLSExtractZone* Z : G->GetExtracts()) if (Z) Names.Add(Z->ZoneName);
	TextAt(FmtTime(G->TimeLeft), CX, 14 * Ui, G->TimeLeft < 60.f ? Red : TextCol, Big, 1.6f * Ui, .5f);
	TextAt(TEXT("Exits: ") + FString::Join(Names, TEXT(" · ")), CX, 56 * Ui, Teal, Med, 1.f * Ui, .5f);

	if (G->BannerT > 0.f)
	{
		const float A = FMath::Clamp(G->BannerT, 0.f, 1.f);
		TextAt(G->Banner, CX, H * .24f, FLinearColor(Teal.R, Teal.G, Teal.B, A), Big, 1.5f * Ui, .5f);
		TextAt(G->BannerSub, CX, H * .24f + 44 * Ui, FLinearColor(TextCol.R, TextCol.G, TextCol.B, A), Med, 1.f * Ui, .5f);
	}

	// Health and meds.
	const float BX = 24 * Ui, BY = H - 86 * Ui;
	int32 Meds = 0;
	for (FName Id : R->Bag) { const FItemDef* D = Item(Id); if (D && D->Heal) ++Meds; }
	DrawRect(Panel, BX - 10 * Ui, BY - 12 * Ui, 280 * Ui, 86 * Ui);
	TextAt(FString::Printf(TEXT("%d HP"), FMath::CeilToInt(R->Hp)), BX, BY - 6 * Ui, TextCol, Big, 1.2f * Ui);
	DrawRect(FLinearColor(1, 1, 1, .12f), BX, BY + 36 * Ui, 250 * Ui, 10 * Ui);
	const FLinearColor HpCol = R->Hp > 60.f ? FLinearColor(.2f, .75f, .25f) : R->Hp > 30.f ? FLinearColor(.8f, .65f, .12f) : Red;
	DrawRect(HpCol, BX, BY + 36 * Ui, 250 * Ui * R->Hp / 100.f, 10 * Ui);
	TextAt(FString::Printf(TEXT("Meds %d · H to heal"), Meds), BX, BY + 50 * Ui, Muted, Med, .9f * Ui);

	// Ammo, gun, backpack.
	const float AX = W - 24 * Ui;
	DrawRect(Panel, W - 330 * Ui, BY - 12 * Ui, 320 * Ui, 86 * Ui);
	TextAt(FString::Printf(TEXT("%d / %d"), R->Mag, R->Reserve), AX, BY - 6 * Ui, TextCol, Big, 1.2f * Ui, 1.f);
	const FString State = R->ReloadT > 0.f ? TEXT(" · reloading") : R->HealT > 0.f ? TEXT(" · healing") : TEXT("");
	TextAt(Gd->Name + State, AX, BY + 30 * Ui, Muted, Med, .9f * Ui, 1.f);
	TextAt(FString::Printf(TEXT("Backpack %d/%d · %s cr"), R->Bag.Num(), BagSize, *Fmt(ValueOf(R->Bag))), AX, BY + 50 * Ui, Muted, Med, .9f * Ui, 1.f);

	// Prompt line.
	FString Prompt;
	if (G->ExtractHoldT > 0.f)
	{
		Prompt = FString::Printf(TEXT("Extracting in %.1fs, hold position"), ExtractHold - G->ExtractHoldT);
		const float PW = 300 * Ui;
		DrawRect(FLinearColor(1, 1, 1, .12f), CX - PW / 2, H * .68f + 30 * Ui, PW, 6 * Ui);
		DrawRect(Teal, CX - PW / 2, H * .68f + 30 * Ui, PW * G->ExtractHoldT / ExtractHold, 6 * Ui);
	}
	else if (R->FlashT > 0.f) Prompt = R->Flash;
	else if (!G->OpenLoot.IsValid() && !G->bInventoryOpen)
	{
		if (AGLSLootContainer* C = G->FindNearestContainer()) Prompt = TEXT("Press E to search ") + C->DisplayName().ToLower();
		else if (R->Mag == 0 && R->Reserve == 0) Prompt = TEXT("Out of ammo");
		else if (R->Mag == 0) Prompt = TEXT("Press R to reload");
	}
	if (!Prompt.IsEmpty())
	{
		float TW = 0, TH = 0;
		GetTextSize(Prompt, TW, TH, Med, 1.1f * Ui);
		DrawRect(Panel, CX - TW / 2 - 12, H * .68f - 6, TW + 24, TH + 12);
		TextAt(Prompt, CX, H * .68f, TextCol, Med, 1.1f * Ui, .5f);
	}

	DrawMinimap(Ui);
}

void AGLSHUD::DrawExtractMarkers(float Ui)
{
	AGLSGameMode* G = Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode());
	AGLSCharacter* R = G->GetRaider();
	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !R) return;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	UFont* Med = GEngine->GetMediumFont();
	const FVector CamLoc = R->Camera->GetComponentLocation();
	const float CamYaw = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);

	for (AGLSExtractZone* Z : G->GetExtracts())
	{
		if (!Z) continue;
		const FVector At = Z->GetActorLocation() + FVector(0, 0, 220.f);
		const int32 Meters = FMath::RoundToInt(FVector::Dist2D(At, CamLoc) / 100.f);
		const FString Label = FString::Printf(TEXT("%s  %dm"), *Z->ZoneName, Meters);
		FVector2D SP;
		const FVector Rel = At - CamLoc;
		const float RelYaw = AngDiff(FMath::Atan2(Rel.Y, Rel.X), CamYaw);
		const bool bFront = FMath::Abs(RelYaw) < PI / 2;
		if (bFront && PC->ProjectWorldLocationToScreen(At, SP) && SP.X > 0 && SP.X < W && SP.Y > 0 && SP.Y < H)
		{
			DrawRect(Teal, SP.X - 5 * Ui, SP.Y - 5 * Ui, 10 * Ui, 10 * Ui);
			TextAt(Label, SP.X, SP.Y - 26 * Ui, Teal, Med, .9f * Ui, .5f);
		}
		else
		{
			// Off screen: pin to a ring around the center, pointing the way to go.
			const float Rad = FMath::Min(W, H) * .4f;
			const float X = W / 2 + FMath::Sin(RelYaw) * Rad;
			const float Y = H / 2 - FMath::Cos(RelYaw) * Rad;
			DrawRect(Teal, X - 6 * Ui, Y - 6 * Ui, 12 * Ui, 12 * Ui);
			TextAt(Label, X, Y + 10 * Ui, Teal, Med, .85f * Ui, .5f);
		}
	}
}

void AGLSHUD::DrawMinimap(float Ui)
{
	AGLSGameMode* G = Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode());
	AGLSLevelBuilder* L = G->GetLevelBuilder();
	AGLSCharacter* R = G->GetRaider();
	if (!L || !R) return;

	const float MW = 230.f * Ui, MH = MW * WH / WW;
	const float X0 = Canvas->ClipX - MW - 14 * Ui, Y0 = 14 * Ui;
	const float K = MW / WW;
	auto Rect = [&](const FGLSRect& B, const FLinearColor& C) { DrawRect(C, X0 + B.X * K, Y0 + B.Y * K, FMath::Max(1.f, B.W * K), FMath::Max(1.f, B.H * K)); };

	DrawRect(FLinearColor(.01f, .012f, .01f, .85f), X0, Y0, MW, MH);
	for (const FGLSRect& B : L->Roads) Rect(B, FLinearColor(.04f, .04f, .04f, .9f));
	for (const FGLSRect& B : L->Buildings) Rect(B, FLinearColor(.18f, .18f, .16f, .9f));
	for (const FGLSRect& B : L->Cover) Rect(B, FLinearColor(.1f, .11f, .09f, .9f));
	for (AGLSExtractZone* Z : G->GetExtracts())
	{
		if (!Z) continue;
		const FVector2D P = ToPlan(Z->GetActorLocation());
		DrawRect(Teal, X0 + P.X * K - 4, Y0 + P.Y * K - 4, 8, 8);
	}
	const FVector2D P = ToPlan(R->GetActorLocation());
	const float A = FMath::DegreesToRadians(R->GetControlRotation().Yaw);
	const float PX = X0 + P.X * K, PY = Y0 + P.Y * K;
	DrawLine(PX, PY, PX + FMath::Cos(A) * 12 * Ui, PY + FMath::Sin(A) * 12 * Ui, FLinearColor::White, 2.f);
	DrawRect(FLinearColor::White, PX - 3, PY - 3, 6, 6);
}
