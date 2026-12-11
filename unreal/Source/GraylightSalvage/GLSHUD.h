#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GLSHUD.generated.h"

class UFont;

/** Raid HUD drawn on the canvas: health, ammo, timer, extract markers, minimap, crosshair, prompts. */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void TextAt(const FString& Text, float X, float Y, const FLinearColor& Col, UFont* Font, float Scale, float AlignX = 0.f);
	void DrawMinimap(float Ui);
	void DrawExtractMarkers(float Ui);
};
