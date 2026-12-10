#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GLSLootContainer.generated.h"

/**
 * Something the player can search: a crate, cabinet, safe, a downed scavenger ("body")
 * or a pile of dropped gear. Items are revealed one at a time while it is open.
 */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSLootContainer : public AActor
{
	GENERATED_BODY()

public:
	AGLSLootContainer();

	void Setup(FName InKind, const TArray<FName>& InItems, bool bAlreadyOpen);
	FString DisplayName() const;
	bool IsWorthOpening() const { return Items.Num() > 0 || !bOpened; }

	FName Kind;
	TArray<FName> Items;
	int32 Revealed = 0;
	float SearchT = 0.f;
	bool bOpened = false;
};
