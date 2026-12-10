#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GLSGameInstance.generated.h"

class UGLSSaveGame;

/** Owns the save game so progress survives level reloads. */
UCLASS()
class GRAYLIGHTSALVAGE_API UGLSGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	UGLSSaveGame* GetSave();
	void Persist();
	void ResetProgress();

private:
	UPROPERTY() TObjectPtr<UGLSSaveGame> Save;
	static const FString SlotName;
};
