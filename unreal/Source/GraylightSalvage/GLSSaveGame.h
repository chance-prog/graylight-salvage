#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GLSSaveGame.generated.h"

/** Persistent progress: the same fields the browser keeps in localStorage ("gls-save"). */
UCLASS()
class GRAYLIGHTSALVAGE_API UGLSSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Credits = 600;
	UPROPERTY() TArray<FName> Stash;
	UPROPERTY() FName Equipped = TEXT("pistol");
	UPROPERTY() int32 Raids = 0;
	UPROPERTY() int32 Extracts = 0;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 BestHaul = 0;
};
