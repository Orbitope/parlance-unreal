#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ParlanceState.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "ParlanceRuntime.generated.h"

USTRUCT(BlueprintType)
struct FParlanceCheckResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	bool bPassed = false;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	int32 Roll = 0;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	float Total = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	float SkillValue = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString Dice;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString Critical;
};

USTRUCT(BlueprintType)
struct FParlanceStepResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString NodeJson;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TArray<FString> VisibleChoicesJson;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	TArray<FString> OnEnterEffectsJson;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString Error;
};

USTRUCT(BlueprintType)
struct FParlanceChoiceResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString NextNodeId;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FParlanceState NewState;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	bool bHasCheckResult = false;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FParlanceCheckResult CheckResult;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString Error;
};

USTRUCT(BlueprintType)
struct FParlanceAdvanceResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString NextNodeId;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FParlanceState NewState;

	UPROPERTY(BlueprintReadWrite, Category="Parlance")
	FString Error;
};

UCLASS()
class PARLANCE_API UParlanceRuntime : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Blueprint entry points
	UFUNCTION(BlueprintCallable, Category="Parlance")
	static FParlanceStepResult StepDialogue(const FString& DialogueJson, const FString& NodeId, const FParlanceState& State, const FString& ProjectJson);

	UFUNCTION(BlueprintCallable, Category="Parlance")
	static FParlanceChoiceResult ChooseChoice(const FString& DialogueJson, const FString& NodeId, const FString& ChoiceId, const FParlanceState& State, const FString& ProjectJson, int32 RngSeed);

	UFUNCTION(BlueprintCallable, Category="Parlance")
	static FParlanceState ApplyEffects(const TArray<FString>& EffectsJson, const FParlanceState& State, const FString& ProjectJson);

	UFUNCTION(BlueprintCallable, Category="Parlance")
	static FParlanceAdvanceResult AdvanceNode(const FString& DialogueJson, const FString& NodeId, const FParlanceState& State);

	UFUNCTION(BlueprintCallable, Category="Parlance")
	static FString ResolveCharacterDialogue(const FParlanceState& State, const FString& CharacterJson, const FString& ProjectJson);

	// Core C++ logic
	static bool EvaluateInternal(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, TSet<FString>& Visiting);
	static bool Evaluate(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project);
	static FParlanceState ApplyEffectInternal(const TSharedPtr<FJsonObject>& Effect, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project);
	static FParlanceState ApplyEffectsInternal(const TArray<TSharedPtr<FJsonValue>>& Effects, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project);
	static FParlanceCheckResult ResolveCheckInternal(const TSharedPtr<FJsonObject>& Check, const FParlanceState& State, class FParlanceRng& Rng, const FString& DefaultDice = TEXT(""), bool bCriticals = false);
	static FParlanceStepResult StepDialogueInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project);
	static FParlanceChoiceResult ChooseChoiceInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FString& ChoiceId, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, class FParlanceRng& Rng);
	static FParlanceAdvanceResult AdvanceNodeInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FParlanceState& State);
	static FString ResolveCharacterDialogueInternal(const FParlanceState& State, const TSharedPtr<FJsonObject>& Character, const TSharedPtr<FJsonObject>& Project);

	static FString JsonToString(const TSharedPtr<FJsonObject>& Obj);
	static TSharedPtr<FJsonObject> StringToJson(const FString& Str);

private:
	static bool EvaluateQuest(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project);
	static bool EvaluateQuestOutcome(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, TSet<FString>& Visiting);
	static TOptional<int32> StageOrder(const TSharedPtr<FJsonObject>& Quest, const FString& StageId);
	static bool Compare(float Left, const FString& Op, float Right);
	static void ParseDice(const FString& Notation, int32& OutN, int32& OutM);
	
	static TSharedPtr<FJsonObject> FindNode(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId);
	static FString Interpolate(const FString& Text, const FParlanceState& State);
};
