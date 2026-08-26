#include "ParlanceState.h"

namespace
{
	template<typename T>
	TMap<FString, T> ExtractMap(const TSharedPtr<FJsonObject>& Obj, const FString& Key)
	{
		TMap<FString, T> Result;
		const TSharedPtr<FJsonObject>* SubObj;
		if (Obj->TryGetObjectField(Key, SubObj))
		{
			for (const auto& Kvp : (*SubObj)->Values)
			{
				if constexpr (std::is_same_v<T, bool>)
				{
					if (Kvp.Value->Type == EJson::Boolean)
					{
						Result.Add(Kvp.Key, Kvp.Value->AsBool());
					}
				}
				else if constexpr (std::is_same_v<T, float>)
				{
					if (Kvp.Value->Type == EJson::Number)
					{
						Result.Add(Kvp.Key, Kvp.Value->AsNumber());
					}
				}
				else if constexpr (std::is_same_v<T, FString>)
				{
					if (Kvp.Value->Type == EJson::String)
					{
						Result.Add(Kvp.Key, Kvp.Value->AsString());
					}
				}
			}
		}
		return Result;
	}
}

FParlanceState FParlanceState::FromJsonObject(const TSharedPtr<FJsonObject>& JsonObject)
{
	FParlanceState State;
	if (!JsonObject.IsValid()) return State;

	State.Flags = ExtractMap<bool>(JsonObject, TEXT("flags"));
	State.Reputation = ExtractMap<float>(JsonObject, TEXT("reputation"));
	State.Skills = ExtractMap<float>(JsonObject, TEXT("skills"));
	State.Counters = ExtractMap<float>(JsonObject, TEXT("counters"));
	State.QuestStages = ExtractMap<FString>(JsonObject, TEXT("questStages"));
	State.Relationships = ExtractMap<float>(JsonObject, TEXT("relationships"));
	State.SkillPointsSpent = ExtractMap<float>(JsonObject, TEXT("skillPointsSpent"));
	State.Texts = ExtractMap<FString>(JsonObject, TEXT("texts"));

	JsonObject->TryGetNumberField(TEXT("xp"), State.Xp);

	const TArray<TSharedPtr<FJsonValue>>* InvArray;
	if (JsonObject->TryGetArrayField(TEXT("inventory"), InvArray))
	{
		for (const auto& Val : *InvArray)
		{
			if (Val->Type == EJson::String)
			{
				State.Inventory.Add(Val->AsString());
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* QfArray;
	if (JsonObject->TryGetArrayField(TEXT("questFired"), QfArray))
	{
		for (const auto& Val : *QfArray)
		{
			if (Val->Type == EJson::String)
			{
				State.QuestFired.Add(Val->AsString());
			}
		}
	}

	if (JsonObject->HasField(TEXT("pendingCutscene")))
	{
		auto Field = JsonObject->GetField<EJson::None>(TEXT("pendingCutscene"));
		if (Field->Type == EJson::String)
		{
			State.PendingCutscene = Field->AsString();
			State.bHasPendingCutscene = true;
		}
		else
		{
			State.bHasPendingCutscene = false;
		}
	}

	return State;
}

TSharedPtr<FJsonObject> FParlanceState::ToJsonObject() const
{
	TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();

	// Flags
	TSharedPtr<FJsonObject> FlagsObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : Flags) FlagsObj->SetBoolField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("flags"), FlagsObj);

	// Reputation
	TSharedPtr<FJsonObject> RepObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : Reputation) RepObj->SetNumberField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("reputation"), RepObj);

	// Skills
	TSharedPtr<FJsonObject> SkillsObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : Skills) SkillsObj->SetNumberField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("skills"), SkillsObj);

	// Counters
	TSharedPtr<FJsonObject> CountersObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : Counters) CountersObj->SetNumberField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("counters"), CountersObj);

	// Inventory
	TArray<TSharedPtr<FJsonValue>> InvArray;
	TArray<FString> InvList = Inventory.Array();
	InvList.Sort();
	for (const FString& Item : InvList) InvArray.Add(MakeShared<FJsonValueString>(Item));
	Obj->SetArrayField(TEXT("inventory"), InvArray);

	// QuestStages
	TSharedPtr<FJsonObject> QsObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : QuestStages) QsObj->SetStringField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("questStages"), QsObj);

	// Xp
	Obj->SetNumberField(TEXT("xp"), Xp);

	// SkillPointsSpent
	TSharedPtr<FJsonObject> SpsObj = MakeShared<FJsonObject>();
	for (const auto& Kvp : SkillPointsSpent) SpsObj->SetNumberField(Kvp.Key, Kvp.Value);
	Obj->SetObjectField(TEXT("skillPointsSpent"), SpsObj);

	// Optional fields
	if (Texts.Num() > 0)
	{
		TSharedPtr<FJsonObject> TextsObj = MakeShared<FJsonObject>();
		for (const auto& Kvp : Texts) TextsObj->SetStringField(Kvp.Key, Kvp.Value);
		Obj->SetObjectField(TEXT("texts"), TextsObj);
	}

	if (Relationships.Num() > 0)
	{
		TSharedPtr<FJsonObject> RelObj = MakeShared<FJsonObject>();
		for (const auto& Kvp : Relationships) RelObj->SetNumberField(Kvp.Key, Kvp.Value);
		Obj->SetObjectField(TEXT("relationships"), RelObj);
	}

	if (QuestFired.Num() > 0)
	{
		TArray<TSharedPtr<FJsonValue>> QfArray;
		TArray<FString> QfList = QuestFired.Array();
		QfList.Sort();
		for (const FString& Item : QfList) QfArray.Add(MakeShared<FJsonValueString>(Item));
		Obj->SetArrayField(TEXT("questFired"), QfArray);
	}

	if (bHasPendingCutscene)
	{
		Obj->SetStringField(TEXT("pendingCutscene"), PendingCutscene);
	}

	return Obj;
}
