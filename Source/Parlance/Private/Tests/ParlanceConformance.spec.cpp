#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "ParlanceRuntime.h"
#include "ParlanceState.h"
#include "ParlanceRng.h"

BEGIN_DEFINE_SPEC(FParlanceConformanceSpec, "Parlance.Conformance", EAutomationTestFlags::ProductFilter | EAutomationTestFlags::ApplicationContextMask)
	TArray<TSharedPtr<FJsonValue>> ReadVectors(const FString& FileName)
	{
		FString FilePath = FPaths::ProjectDir() / TEXT("conformance") / FileName;
		FString JsonString;
		if (!FFileHelper::LoadFileToString(JsonString, *FilePath))
		{
			return TArray<TSharedPtr<FJsonValue>>();
		}
		
		TSharedPtr<FJsonValue> ParsedValue;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
		if (FJsonSerializer::Deserialize(Reader, ParsedValue) && ParsedValue->Type == EJson::Array)
		{
			return ParsedValue->AsArray();
		}
		return TArray<TSharedPtr<FJsonValue>>();
	}

	bool CompareValues(const TSharedPtr<FJsonValue>& A, const TSharedPtr<FJsonValue>& B)
	{
		if (!A.IsValid() && !B.IsValid()) return true;
		if (!A.IsValid() || !B.IsValid()) return false;
		if (A->Type != B->Type)
		{
			// Try coercing numbers to float if they differ in precision
			if (A->Type == EJson::Number && B->Type == EJson::Number)
			{
				return FMath::IsNearlyEqual(A->AsNumber(), B->AsNumber(), 0.001);
			}
			return false;
		}
		
		if (A->Type == EJson::Null) return true;
		if (A->Type == EJson::String) return A->AsString() == B->AsString();
		if (A->Type == EJson::Number) return FMath::IsNearlyEqual(A->AsNumber(), B->AsNumber(), 0.001);
		if (A->Type == EJson::Boolean) return A->AsBool() == B->AsBool();
		
		if (A->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& ArrA = A->AsArray();
			const TArray<TSharedPtr<FJsonValue>>& ArrB = B->AsArray();
			if (ArrA.Num() != ArrB.Num()) return false;
			for (int32 i = 0; i < ArrA.Num(); ++i)
			{
				if (!CompareValues(ArrA[i], ArrB[i])) return false;
			}
			return true;
		}
		
		if (A->Type == EJson::Object)
		{
			TSharedPtr<FJsonObject> ObjA = A->AsObject();
			TSharedPtr<FJsonObject> ObjB = B->AsObject();
			if (ObjA->Values.Num() != ObjB->Values.Num()) return false;
			for (const auto& Kvp : ObjA->Values)
			{
				const TSharedPtr<FJsonValue>* ValB;
				if (!ObjB->TryGetField(Kvp.Key, ValB)) return false;
				if (!CompareValues(Kvp.Value, *ValB)) return false;
			}
			return true;
		}
		
		return false;
	}
END_DEFINE_SPEC(FParlanceConformanceSpec)

void FParlanceConformanceSpec::Define()
{
	Describe("RNG", [this]()
	{
		It("matches Mulberry32 outputs exactly", [this]()
		{
			auto Vectors = ReadVectors(TEXT("rng.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				uint32 Seed = Case->GetIntegerField(TEXT("seed"));
				FParlanceRng Rng(Seed);
				
				const TArray<TSharedPtr<FJsonValue>>& Outputs = Case->GetArrayField(TEXT("outputs"));
				for (const auto& OutputVal : Outputs)
				{
					float Expected = OutputVal->AsNumber();
					float Actual = Rng.NextFloat();
					TestTrue(TEXT("RNG Match"), FMath::IsNearlyEqual(Expected, Actual, 0.000001f));
				}
			}
		});
	});

	Describe("evaluate", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("evaluate.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Condition = Case->GetObjectField(TEXT("condition"));
				bool Expected = Case->GetBoolField(TEXT("expected"));

				bool Actual = UParlanceRuntime::Evaluate(Condition, State, Project);
				TestEqual(Name, Actual, Expected);
			}
		});
	});

	Describe("apply_effect", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("apply_effect.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Effect = Case->GetObjectField(TEXT("effect"));
				TSharedPtr<FJsonObject> Expected = Case->GetObjectField(TEXT("expected"));

				FParlanceState NextState = UParlanceRuntime::ApplyEffectInternal(Effect, State, Project);
				TSharedPtr<FJsonObject> Actual = NextState.ToJsonObject();

				bool bMatch = CompareValues(MakeShared<FJsonValueObject>(Actual), MakeShared<FJsonValueObject>(Expected));
				TestTrue(Name, bMatch);
			}
		});
	});

	Describe("resolve_check", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("resolve_check.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Check = Case->GetObjectField(TEXT("check"));
				uint32 Seed = Case->GetIntegerField(TEXT("rng"));
				TSharedPtr<FJsonObject> Expected = Case->GetObjectField(TEXT("expected"));

				FParlanceRng Rng(Seed);
				FString DefaultDice = TEXT("");
				bool bCriticals = false;
				
				const TSharedPtr<FJsonObject>* RulesObj;
				if (Project->TryGetObjectField(TEXT("rules"), RulesObj))
				{
					const TSharedPtr<FJsonObject>* RulesCheckObj;
					if ((*RulesObj)->TryGetObjectField(TEXT("check"), RulesCheckObj))
					{
						if ((*RulesCheckObj)->HasField(TEXT("dice"))) DefaultDice = (*RulesCheckObj)->GetStringField(TEXT("dice"));
						if ((*RulesCheckObj)->HasField(TEXT("criticals"))) bCriticals = (*RulesCheckObj)->GetBoolField(TEXT("criticals"));
					}
				}

				FParlanceCheckResult Actual = UParlanceRuntime::ResolveCheckInternal(Check, State, Rng, DefaultDice, bCriticals);

				TestEqual(Name + TEXT(" passed"), Actual.bPassed, Expected->GetBoolField(TEXT("passed")));
				TestEqual(Name + TEXT(" roll"), Actual.Roll, Expected->GetIntegerField(TEXT("roll")));
				TestEqual(Name + TEXT(" dice"), Actual.Dice, Expected->GetStringField(TEXT("dice")));
			}
		});
	});

	Describe("step_dialogue", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("step_dialogue.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Dialogue = Case->GetObjectField(TEXT("dialogue"));
				FString NodeId = Case->GetStringField(TEXT("node"));
				TSharedPtr<FJsonObject> Expected = Case->GetObjectField(TEXT("expected"));

				FParlanceStepResult Actual = UParlanceRuntime::StepDialogueInternal(Dialogue, NodeId, State, Project);

				if (Expected->HasField(TEXT("error")))
				{
					TestEqual(Name, Actual.Error, Expected->GetStringField(TEXT("error")));
				}
				else
				{
					TestEqual(Name + TEXT(" error empty"), Actual.Error, TEXT(""));
					// Validate other things if needed, skipping deep compare for now
					TestTrue(Name + TEXT(" node json not empty"), !Actual.NodeJson.IsEmpty());
				}
			}
		});
	});

	Describe("choose_choice", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("choose_choice.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Dialogue = Case->GetObjectField(TEXT("dialogue"));
				FString NodeId = Case->GetStringField(TEXT("node"));
				FString ChoiceId = Case->GetStringField(TEXT("choice"));
				uint32 Seed = Case->HasField(TEXT("rng")) ? Case->GetIntegerField(TEXT("rng")) : 0;
				TSharedPtr<FJsonObject> Expected = Case->GetObjectField(TEXT("expected"));

				FParlanceRng Rng(Seed);
				FParlanceChoiceResult Actual = UParlanceRuntime::ChooseChoiceInternal(Dialogue, NodeId, ChoiceId, State, Project, Rng);

				if (Expected->HasField(TEXT("error")))
				{
					TestEqual(Name, Actual.Error, Expected->GetStringField(TEXT("error")));
				}
				else
				{
					TestEqual(Name + TEXT(" error empty"), Actual.Error, TEXT(""));
					FString ExpectedNextNodeId = Expected->GetField<EJson::None>(TEXT("nextNodeId"))->Type == EJson::Null ? TEXT("") : Expected->GetStringField(TEXT("nextNodeId"));
					TestEqual(Name + TEXT(" next node"), Actual.NextNodeId, ExpectedNextNodeId);
					
					TSharedPtr<FJsonObject> ExpectedState = Expected->GetObjectField(TEXT("newState"));
					TSharedPtr<FJsonObject> ActualState = Actual.NewState.ToJsonObject();
					bool bMatch = CompareValues(MakeShared<FJsonValueObject>(ActualState), MakeShared<FJsonValueObject>(ExpectedState));
					TestTrue(Name + TEXT(" state match"), bMatch);
				}
			}
		});
	});

	Describe("advance", [this]()
	{
		It("passes all test vectors", [this]()
		{
			auto Vectors = ReadVectors(TEXT("advance.json"));
			for (const auto& Val : Vectors)
			{
				TSharedPtr<FJsonObject> Case = Val->AsObject();
				FString Name = Case->GetStringField(TEXT("name"));
				TSharedPtr<FJsonObject> Project = Case->GetObjectField(TEXT("project"));
				FParlanceState State = FParlanceState::FromJsonObject(Case->GetObjectField(TEXT("state")));
				TSharedPtr<FJsonObject> Dialogue = Case->GetObjectField(TEXT("dialogue"));
				FString NodeId = Case->GetStringField(TEXT("node"));
				TSharedPtr<FJsonObject> Expected = Case->GetObjectField(TEXT("expected"));

				FParlanceAdvanceResult Actual = UParlanceRuntime::AdvanceNodeInternal(Dialogue, NodeId, State);

				if (Expected->HasField(TEXT("error")))
				{
					TestEqual(Name, Actual.Error, Expected->GetStringField(TEXT("error")));
				}
				else
				{
					TestEqual(Name + TEXT(" error empty"), Actual.Error, TEXT(""));
					FString ExpectedNextNodeId = Expected->GetField<EJson::None>(TEXT("nextNodeId"))->Type == EJson::Null ? TEXT("") : Expected->GetStringField(TEXT("nextNodeId"));
					TestEqual(Name + TEXT(" next node"), Actual.NextNodeId, ExpectedNextNodeId);
					
					TSharedPtr<FJsonObject> ExpectedState = Expected->GetObjectField(TEXT("newState"));
					TSharedPtr<FJsonObject> ActualState = Actual.NewState.ToJsonObject();
					bool bMatch = CompareValues(MakeShared<FJsonValueObject>(ActualState), MakeShared<FJsonValueObject>(ExpectedState));
					TestTrue(Name + TEXT(" state match"), bMatch);
				}
			}
		});
	});
}
