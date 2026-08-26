#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "ParlanceState.generated.h"

USTRUCT(BlueprintType)
struct PARLANCE_API FParlanceState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, bool> Flags;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, float> Reputation;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, float> Skills;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, float> Counters;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TSet<FString> Inventory;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, FString> QuestStages;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, float> Relationships;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	float Xp = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, float> SkillPointsSpent;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TMap<FString, FString> Texts;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TSet<FString> QuestFired;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString PendingCutscene;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	bool bHasPendingCutscene = false;

	static FParlanceState FromJsonObject(const TSharedPtr<FJsonObject>& JsonObject);
	TSharedPtr<FJsonObject> ToJsonObject() const;
};
