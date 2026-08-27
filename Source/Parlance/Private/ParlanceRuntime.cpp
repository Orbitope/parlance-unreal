#include "ParlanceRuntime.h"
#include "ParlanceRng.h"
#include "Internationalization/Regex.h"

FString UParlanceRuntime::JsonToString(const TSharedPtr<FJsonObject>& Obj)
{
	if (!Obj.IsValid()) return TEXT("{}");
	FString Output;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Obj.ToSharedRef(), Writer);
	return Output;
}

TSharedPtr<FJsonObject> UParlanceRuntime::StringToJson(const FString& Str)
{
	TSharedPtr<FJsonObject> Obj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Str);
	if (FJsonSerializer::Deserialize(Reader, Obj) && Obj.IsValid())
	{
		return Obj;
	}
	return MakeShared<FJsonObject>();
}

FParlanceStepResult UParlanceRuntime::StepDialogue(const FString& DialogueJson, const FString& NodeId, const FParlanceState& State, const FString& ProjectJson)
{
	return StepDialogueInternal(StringToJson(DialogueJson), NodeId, State, StringToJson(ProjectJson));
}

FParlanceChoiceResult UParlanceRuntime::ChooseChoice(const FString& DialogueJson, const FString& NodeId, const FString& ChoiceId, const FParlanceState& State, const FString& ProjectJson, int32 RngSeed)
{
	FParlanceRng Rng(RngSeed);
	return ChooseChoiceInternal(StringToJson(DialogueJson), NodeId, ChoiceId, State, StringToJson(ProjectJson), Rng);
}

FParlanceState UParlanceRuntime::ApplyEffects(const TArray<FString>& EffectsJson, const FParlanceState& State, const FString& ProjectJson)
{
	TArray<TSharedPtr<FJsonValue>> Effects;
	for (const FString& Str : EffectsJson)
	{
		Effects.Add(MakeShared<FJsonValueObject>(StringToJson(Str)));
	}
	return ApplyEffectsInternal(Effects, State, StringToJson(ProjectJson));
}

FParlanceAdvanceResult UParlanceRuntime::AdvanceNode(const FString& DialogueJson, const FString& NodeId, const FParlanceState& State)
{
	return AdvanceNodeInternal(StringToJson(DialogueJson), NodeId, State);
}

FString UParlanceRuntime::ResolveCharacterDialogue(const FParlanceState& State, const FString& CharacterJson, const FString& ProjectJson)
{
	return ResolveCharacterDialogueInternal(State, StringToJson(CharacterJson), StringToJson(ProjectJson));
}

bool UParlanceRuntime::Evaluate(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project)
{
	TSet<FString> Visiting;
	return EvaluateInternal(Condition, State, Project, Visiting);
}

bool UParlanceRuntime::EvaluateInternal(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, TSet<FString>& Visiting)
{
	if (!Condition.IsValid()) return false;

	FString Type = Condition->GetStringField(TEXT("type"));

	if (Type == TEXT("flag"))
	{
		FString Flag = Condition->GetStringField(TEXT("flag"));
		bool TargetValue = Condition->HasField(TEXT("value")) ? Condition->GetBoolField(TEXT("value")) : true;
		bool CurrentValue = State.Flags.Contains(Flag) ? State.Flags[Flag] : false;
		return CurrentValue == TargetValue;
	}
	else if (Type == TEXT("reputation"))
	{
		FString Faction = Condition->GetStringField(TEXT("faction"));
		FString Op = Condition->HasField(TEXT("op")) ? Condition->GetStringField(TEXT("op")) : TEXT("==");
		float Value = Condition->HasField(TEXT("value")) ? Condition->GetNumberField(TEXT("value")) : 0.0f;
		float Current = State.Reputation.Contains(Faction) ? State.Reputation[Faction] : 0.0f;
		return Compare(Current, Op, Value);
	}
	else if (Type == TEXT("skill"))
	{
		FString Skill = Condition->GetStringField(TEXT("skill"));
		FString Op = Condition->HasField(TEXT("op")) ? Condition->GetStringField(TEXT("op")) : TEXT("==");
		float Value = Condition->HasField(TEXT("value")) ? Condition->GetNumberField(TEXT("value")) : 0.0f;
		float Current = State.Skills.Contains(Skill) ? State.Skills[Skill] : 0.0f;
		return Compare(Current, Op, Value);
	}
	else if (Type == TEXT("counter"))
	{
		FString Counter = Condition->GetStringField(TEXT("counter"));
		FString Op = Condition->HasField(TEXT("op")) ? Condition->GetStringField(TEXT("op")) : TEXT("==");
		float Value = Condition->HasField(TEXT("value")) ? Condition->GetNumberField(TEXT("value")) : 0.0f;
		float Current = State.Counters.Contains(Counter) ? State.Counters[Counter] : 0.0f;
		return Compare(Current, Op, Value);
	}
	else if (Type == TEXT("relationship"))
	{
		FString Character = Condition->GetStringField(TEXT("character"));
		FString Op = Condition->HasField(TEXT("op")) ? Condition->GetStringField(TEXT("op")) : TEXT("==");
		float Value = Condition->HasField(TEXT("value")) ? Condition->GetNumberField(TEXT("value")) : 0.0f;
		float Current = State.Relationships.Contains(Character) ? State.Relationships[Character] : 0.0f;
		return Compare(Current, Op, Value);
	}
	else if (Type == TEXT("item"))
	{
		FString Item = Condition->GetStringField(TEXT("item"));
		bool bHas = Condition->HasField(TEXT("has")) ? Condition->GetBoolField(TEXT("has")) : true;
		bool bCurrentlyHas = State.Inventory.Contains(Item);
		return bCurrentlyHas == bHas;
	}
	else if (Type == TEXT("quest"))
	{
		return EvaluateQuest(Condition, State, Project);
	}
	else if (Type == TEXT("questOutcome"))
	{
		return EvaluateQuestOutcome(Condition, State, Project, Visiting);
	}
	else if (Type == TEXT("all"))
	{
		const TArray<TSharedPtr<FJsonValue>>* OfArray;
		if (Condition->TryGetArrayField(TEXT("of"), OfArray))
		{
			for (const auto& SubVal : *OfArray)
			{
				if (SubVal->Type == EJson::Object)
				{
					if (!EvaluateInternal(SubVal->AsObject(), State, Project, Visiting)) return false;
				}
			}
		}
		return true;
	}
	else if (Type == TEXT("any"))
	{
		const TArray<TSharedPtr<FJsonValue>>* OfArray;
		if (Condition->TryGetArrayField(TEXT("of"), OfArray))
		{
			for (const auto& SubVal : *OfArray)
			{
				if (SubVal->Type == EJson::Object)
				{
					if (EvaluateInternal(SubVal->AsObject(), State, Project, Visiting)) return true;
				}
			}
		}
		return false;
	}
	else if (Type == TEXT("not"))
	{
		const TSharedPtr<FJsonObject>* OfObj;
		if (Condition->TryGetObjectField(TEXT("of"), OfObj))
		{
			return !EvaluateInternal(*OfObj, State, Project, Visiting);
		}
		return true;
	}

	return false;
}

bool UParlanceRuntime::Compare(float Left, const FString& Op, float Right)
{
	if (Op == TEXT(">=")) return Left >= Right;
	if (Op == TEXT("<=")) return Left <= Right;
	if (Op == TEXT("==")) return Left == Right;
	if (Op == TEXT(">")) return Left > Right;
	if (Op == TEXT("<")) return Left < Right;
	return false;
}

TOptional<int32> UParlanceRuntime::StageOrder(const TSharedPtr<FJsonObject>& Quest, const FString& StageId)
{
	const TArray<TSharedPtr<FJsonValue>>* StagesArray;
	if (Quest->TryGetArrayField(TEXT("stages"), StagesArray))
	{
		for (const auto& StageVal : *StagesArray)
		{
			if (StageVal->Type == EJson::Object)
			{
				TSharedPtr<FJsonObject> StageObj = StageVal->AsObject();
				if (StageObj->HasField(TEXT("id")) && StageObj->GetStringField(TEXT("id")) == StageId)
				{
					return StageObj->HasField(TEXT("order")) ? StageObj->GetIntegerField(TEXT("order")) : 0;
				}
			}
		}
	}
	return TOptional<int32>();
}

bool UParlanceRuntime::EvaluateQuest(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project)
{
	FString QuestId = Condition->GetStringField(TEXT("quest"));
	FString StageId = Condition->GetStringField(TEXT("stage"));
	FString Op = Condition->HasField(TEXT("op")) ? Condition->GetStringField(TEXT("op")) : TEXT("==");

	const TSharedPtr<FJsonObject>* QuestsObj;
	if (!Project.IsValid() || !Project->TryGetObjectField(TEXT("quests"), QuestsObj)) return false;

	const TSharedPtr<FJsonObject>* QuestObj;
	if (!(*QuestsObj)->TryGetObjectField(QuestId, QuestObj)) return false;

	TOptional<int32> TargetOrder = StageOrder(*QuestObj, StageId);
	if (!TargetOrder.IsSet()) return false;

	int32 CurrentOrder = -1;
	if (const FString* CurrentStage = State.QuestStages.Find(QuestId))
	{
		TOptional<int32> Found = StageOrder(*QuestObj, *CurrentStage);
		if (Found.IsSet()) CurrentOrder = Found.GetValue();
	}

	return Compare((float)CurrentOrder, Op, (float)TargetOrder.GetValue());
}

bool UParlanceRuntime::EvaluateQuestOutcome(const TSharedPtr<FJsonObject>& Condition, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, TSet<FString>& Visiting)
{
	FString QuestId = Condition->GetStringField(TEXT("quest"));
	FString OutcomeId = Condition->GetStringField(TEXT("outcome"));
	FString Key = FString::Printf(TEXT("%s/%s"), *QuestId, *OutcomeId);

	if (Visiting.Contains(Key)) return false;

	const TSharedPtr<FJsonObject>* QuestsObj;
	if (!Project.IsValid() || !Project->TryGetObjectField(TEXT("quests"), QuestsObj)) return false;

	const TSharedPtr<FJsonObject>* QuestObj;
	if (!(*QuestsObj)->TryGetObjectField(QuestId, QuestObj)) return false;

	const TArray<TSharedPtr<FJsonValue>>* OutcomesArray;
	if ((*QuestObj)->TryGetArrayField(TEXT("outcomes"), OutcomesArray))
	{
		for (const auto& OutcomeVal : *OutcomesArray)
		{
			if (OutcomeVal->Type == EJson::Object)
			{
				TSharedPtr<FJsonObject> OutcomeObj = OutcomeVal->AsObject();
				if (OutcomeObj->HasField(TEXT("id")) && OutcomeObj->GetStringField(TEXT("id")) == OutcomeId)
				{
					if (!OutcomeObj->HasField(TEXT("reachedWhen"))) return false;

					TSet<FString> Guard = Visiting;
					Guard.Add(Key);
					return EvaluateInternal(OutcomeObj->GetObjectField(TEXT("reachedWhen")), State, Project, Guard);
				}
			}
		}
	}
	return false;
}

FParlanceState UParlanceRuntime::ApplyEffectInternal(const TSharedPtr<FJsonObject>& Effect, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project)
{
	FParlanceState Next = State;
	if (!Effect.IsValid()) return Next;

	FString Type = Effect->GetStringField(TEXT("type"));

	if (Type == TEXT("set_flag"))
	{
		FString Flag = Effect->GetStringField(TEXT("flag"));
		bool Value = Effect->HasField(TEXT("value")) ? Effect->GetBoolField(TEXT("value")) : true;
		Next.Flags.Add(Flag, Value);
	}
	else if (Type == TEXT("adjust_reputation"))
	{
		FString FactionId = Effect->GetStringField(TEXT("faction"));
		float Delta = Effect->HasField(TEXT("delta")) ? Effect->GetNumberField(TEXT("delta")) : 0.0f;
		float Raw = (Next.Reputation.Contains(FactionId) ? Next.Reputation[FactionId] : 0.0f) + Delta;

		if (Project.IsValid())
		{
			const TSharedPtr<FJsonObject>* FactionsObj;
			if (Project->TryGetObjectField(TEXT("factions"), FactionsObj))
			{
				const TSharedPtr<FJsonObject>* FactionObj;
				if ((*FactionsObj)->TryGetObjectField(FactionId, FactionObj))
				{
					const TSharedPtr<FJsonObject>* RangeObj;
					if ((*FactionObj)->TryGetObjectField(TEXT("reputationRange"), RangeObj))
					{
						float Min = (*RangeObj)->HasField(TEXT("min")) ? (*RangeObj)->GetNumberField(TEXT("min")) : -UE_BIG_NUMBER;
						float Max = (*RangeObj)->HasField(TEXT("max")) ? (*RangeObj)->GetNumberField(TEXT("max")) : UE_BIG_NUMBER;
						Raw = FMath::Clamp(Raw, Min, Max);
					}
				}
			}
		}
		Next.Reputation.Add(FactionId, Raw);
	}
	else if (Type == TEXT("adjust_counter"))
	{
		FString Counter = Effect->GetStringField(TEXT("counter"));
		float Delta = Effect->HasField(TEXT("delta")) ? Effect->GetNumberField(TEXT("delta")) : 0.0f;
		Next.Counters.Add(Counter, (Next.Counters.Contains(Counter) ? Next.Counters[Counter] : 0.0f) + Delta);
	}
	else if (Type == TEXT("adjust_relationship"))
	{
		FString Character = Effect->GetStringField(TEXT("character"));
		float Delta = Effect->HasField(TEXT("delta")) ? Effect->GetNumberField(TEXT("delta")) : 0.0f;
		Next.Relationships.Add(Character, (Next.Relationships.Contains(Character) ? Next.Relationships[Character] : 0.0f) + Delta);
	}
	else if (Type == TEXT("give_item"))
	{
		Next.Inventory.Add(Effect->GetStringField(TEXT("item")));
	}
	else if (Type == TEXT("take_item"))
	{
		Next.Inventory.Remove(Effect->GetStringField(TEXT("item")));
	}
	else if (Type == TEXT("advance_quest"))
	{
		Next.QuestStages.Add(Effect->GetStringField(TEXT("quest")), Effect->GetStringField(TEXT("toStage")));
	}
	else if (Type == TEXT("grant_xp"))
	{
		Next.Xp += Effect->HasField(TEXT("amount")) ? Effect->GetNumberField(TEXT("amount")) : 0.0f;
	}
	else if (Type == TEXT("set_active_dialogue"))
	{
		FString CharId = Effect->GetStringField(TEXT("character"));
		Next.Flags.Add(TEXT("active_dialogue__") + CharId, true);
	}
	else if (Type == TEXT("play_cutscene"))
	{
		Next.PendingCutscene = Effect->GetStringField(TEXT("cutscene"));
		Next.bHasPendingCutscene = true;
	}
	else if (Type == TEXT("set_text"))
	{
		Next.Texts.Add(Effect->GetStringField(TEXT("variable")), Effect->GetStringField(TEXT("value")));
	}

	return Next;
}

FParlanceState UParlanceRuntime::ApplyEffectsInternal(const TArray<TSharedPtr<FJsonValue>>& Effects, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project)
{
	FParlanceState Next = State;
	for (const auto& EffectVal : Effects)
	{
		if (EffectVal->Type == EJson::Object)
		{
			Next = ApplyEffectInternal(EffectVal->AsObject(), Next, Project);
		}
	}
	return Next;
}

void UParlanceRuntime::ParseDice(const FString& Notation, int32& OutN, int32& OutM)
{
	FString Clean = Notation.TrimStartAndEnd().ToLower();
	TArray<FString> Parts;
	Clean.ParseIntoArray(Parts, TEXT("d"));
	if (Parts.Num() == 2 && Parts[0].IsNumeric() && Parts[1].IsNumeric())
	{
		int32 n = FCString::Atoi(*Parts[0]);
		int32 m = FCString::Atoi(*Parts[1]);
		if (n >= 1 && m >= 2)
		{
			OutN = n;
			OutM = m;
			return;
		}
	}
	OutN = 1;
	OutM = 20;
}

FParlanceCheckResult UParlanceRuntime::ResolveCheckInternal(const TSharedPtr<FJsonObject>& Check, const FParlanceState& State, FParlanceRng& Rng, const FString& DefaultDice, bool bCriticals)
{
	FString Notation = Check->HasField(TEXT("dice")) ? Check->GetStringField(TEXT("dice")) : (DefaultDice.IsEmpty() ? TEXT("1d20") : DefaultDice);
	int32 n, m;
	ParseDice(Notation, n, m);

	TArray<int32> Faces;
	for (int32 i = 0; i < n; ++i)
	{
		Faces.Add((int32)FMath::Floor(Rng.NextFloat() * m) + 1);
	}

	int32 Roll = 0;
	for (int32 Face : Faces) Roll += Face;

	float SkillValue = State.Skills.Contains(Check->GetStringField(TEXT("skill"))) ? State.Skills[Check->GetStringField(TEXT("skill"))] : 0.0f;
	float Total = (float)Roll + SkillValue;
	float Difficulty = Check->HasField(TEXT("difficulty")) ? Check->GetNumberField(TEXT("difficulty")) : 0.0f;
	bool bPassed = Total >= Difficulty;

	FParlanceCheckResult Result;
	Result.bPassed = bPassed;
	Result.Roll = Roll;
	Result.Total = Total;
	Result.SkillValue = SkillValue;
	Result.Dice = FString::Printf(TEXT("%dd%d"), n, m);

	if (bCriticals)
	{
		bool bAllMax = true;
		bool bAllMin = true;
		for (int32 Face : Faces)
		{
			if (Face != m) bAllMax = false;
			if (Face != 1) bAllMin = false;
		}
		if (bAllMax)
		{
			Result.bPassed = true;
			Result.Critical = TEXT("success");
		}
		else if (bAllMin)
		{
			Result.bPassed = false;
			Result.Critical = TEXT("failure");
		}
	}

	return Result;
}

TSharedPtr<FJsonObject> UParlanceRuntime::FindNode(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId)
{
	if (!Dialogue.IsValid()) return nullptr;
	const TArray<TSharedPtr<FJsonValue>>* NodesArray;
	if (Dialogue->TryGetArrayField(TEXT("nodes"), NodesArray))
	{
		for (const auto& NodeVal : *NodesArray)
		{
			if (NodeVal->Type == EJson::Object)
			{
				TSharedPtr<FJsonObject> NodeObj = NodeVal->AsObject();
				if (NodeObj->HasField(TEXT("id")) && NodeObj->GetStringField(TEXT("id")) == NodeId)
				{
					return NodeObj;
				}
			}
		}
	}
	return nullptr;
}

FString UParlanceRuntime::Interpolate(const FString& Text, const FParlanceState& State)
{
	if (!Text.Contains(TEXT("{"))) return Text;
	
	FString Result = Text;
	FRegexPattern Pattern(TEXT("\\{([a-z][a-z0-9_]*)\\}"));
	FRegexMatcher Matcher(Pattern, Text);
	
	int32 Offset = 0;
	while (Matcher.FindNext())
	{
		FString FullMatch = Matcher.GetCaptureGroup(0);
		FString Id = Matcher.GetCaptureGroup(1);
		
		FString Replacement = FullMatch;
		if (const FString* Val = State.Texts.Find(Id))
		{
			Replacement = *Val;
		}
		
		int32 Start = Matcher.GetMatchBeginning() + Offset;
		int32 End = Matcher.GetMatchEnding() + Offset;
		
		Result = Result.Left(Start) + Replacement + Result.Mid(End);
		Offset += Replacement.Len() - FullMatch.Len();
	}
	return Result;
}

FParlanceStepResult UParlanceRuntime::StepDialogueInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project)
{
	FParlanceStepResult Result;
	TSharedPtr<FJsonObject> Node = FindNode(Dialogue, NodeId);
	if (!Node.IsValid())
	{
		Result.Error = FString::Printf(TEXT("node '%s' does not exist in dialogue '%s'"), *NodeId, *Dialogue->GetStringField(TEXT("id")));
		return Result;
	}

	// Node-level showIf skip walk (contract 0.11.0): stepping onto a gated node
	// whose gate fails resolves to the node the player actually sees — the same
	// skip AdvanceNode performs. A ring of failing gates is reported, not looped.
	TSet<FString> Seen;
	while (Node->HasField(TEXT("showIf")) && !Evaluate(Node->GetObjectField(TEXT("showIf")), State, Project))
	{
		FString Here = Node->HasField(TEXT("id")) ? Node->GetStringField(TEXT("id")) : NodeId;
		if (Seen.Contains(Here))
		{
			Result.Error = TEXT("Cycle among conditional nodes: resolution cannot escape");
			return Result;
		}
		Seen.Add(Here);
		if (!Node->HasField(TEXT("next")))
		{
			Result.Error = FString::Printf(TEXT("conditional node '%s' has no 'next' to skip to"), *Here);
			return Result;
		}
		FString NextId = Node->GetStringField(TEXT("next"));
		TSharedPtr<FJsonObject> NextNode = FindNode(Dialogue, NextId);
		if (!NextNode.IsValid())
		{
			Result.Error = FString::Printf(TEXT("next target '%s' does not exist in dialogue '%s'"), *NextId, *Dialogue->GetStringField(TEXT("id")));
			return Result;
		}
		Node = NextNode;
	}

	const TArray<TSharedPtr<FJsonValue>>* ChoicesArray;
	if (Node->TryGetArrayField(TEXT("choices"), ChoicesArray))
	{
		for (const auto& ChoiceVal : *ChoicesArray)
		{
			if (ChoiceVal->Type != EJson::Object) continue;
			TSharedPtr<FJsonObject> Choice = ChoiceVal->AsObject();

			if (Choice->HasField(TEXT("showIf")) && !Evaluate(Choice->GetObjectField(TEXT("showIf")), State, Project)) continue;

			FString Text = Choice->HasField(TEXT("text")) ? Choice->GetStringField(TEXT("text")) : TEXT("");
			FString Rendered = Interpolate(Text, State);
			
			TSharedPtr<FJsonObject> VisibleChoice = Choice;
			if (Rendered != Text)
			{
				VisibleChoice = MakeShared<FJsonObject>();
				VisibleChoice->Values = Choice->Values;
				VisibleChoice->SetStringField(TEXT("text"), Rendered);
			}
			Result.VisibleChoicesJson.Add(JsonToString(VisibleChoice));
		}
	}

	TSharedPtr<FJsonObject> OutNode = Node;
	FString NodeText = Node->HasField(TEXT("text")) ? Node->GetStringField(TEXT("text")) : TEXT("");
	FString RenderedText = Interpolate(NodeText, State);
	if (RenderedText != NodeText)
	{
		OutNode = MakeShared<FJsonObject>();
		OutNode->Values = Node->Values;
		OutNode->SetStringField(TEXT("text"), RenderedText);
	}
	Result.NodeJson = JsonToString(OutNode);

	const TArray<TSharedPtr<FJsonValue>>* OnEnterArray;
	if (Node->TryGetArrayField(TEXT("onEnter"), OnEnterArray))
	{
		for (const auto& EffectVal : *OnEnterArray)
		{
			if (EffectVal->Type == EJson::Object)
			{
				Result.OnEnterEffectsJson.Add(JsonToString(EffectVal->AsObject()));
			}
		}
	}

	return Result;
}

FParlanceChoiceResult UParlanceRuntime::ChooseChoiceInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FString& ChoiceId, const FParlanceState& State, const TSharedPtr<FJsonObject>& Project, FParlanceRng& Rng)
{
	FParlanceChoiceResult Result;
	TSharedPtr<FJsonObject> Node = FindNode(Dialogue, NodeId);
	if (!Node.IsValid())
	{
		Result.Error = FString::Printf(TEXT("node '%s' does not exist in dialogue '%s'"), *NodeId, *Dialogue->GetStringField(TEXT("id")));
		return Result;
	}

	TSharedPtr<FJsonObject> Choice;
	const TArray<TSharedPtr<FJsonValue>>* ChoicesArray;
	if (Node->TryGetArrayField(TEXT("choices"), ChoicesArray))
	{
		for (const auto& ChoiceVal : *ChoicesArray)
		{
			if (ChoiceVal->Type == EJson::Object)
			{
				TSharedPtr<FJsonObject> C = ChoiceVal->AsObject();
				if (C->HasField(TEXT("id")) && C->GetStringField(TEXT("id")) == ChoiceId)
				{
					Choice = C;
					break;
				}
			}
		}
	}

	if (!Choice.IsValid())
	{
		Result.Error = FString::Printf(TEXT("choice '%s' does not exist on node '%s'"), *ChoiceId, *NodeId);
		return Result;
	}

	const TArray<TSharedPtr<FJsonValue>>* EffectsArray;
	TArray<TSharedPtr<FJsonValue>> EmptyArray;
	if (!Choice->TryGetArrayField(TEXT("effects"), EffectsArray)) EffectsArray = &EmptyArray;

	FParlanceState NextState = ApplyEffectsInternal(*EffectsArray, State, Project);

	const TSharedPtr<FJsonObject>* CheckObj;
	if (Choice->TryGetObjectField(TEXT("check"), CheckObj) && (*CheckObj)->HasField(TEXT("mode")) && (*CheckObj)->GetStringField(TEXT("mode")) == TEXT("active"))
	{
		FString DefaultDice = TEXT("");
		bool bCriticals = false;
		
		if (Project.IsValid())
		{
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
		}

		FParlanceCheckResult CheckRes = ResolveCheckInternal(*CheckObj, NextState, Rng, DefaultDice, bCriticals);
		Result.bHasCheckResult = true;
		Result.CheckResult = CheckRes;
		Result.NewState = NextState;

		FString NextField = CheckRes.bPassed ? TEXT("onSuccess") : TEXT("onFailure");
		if ((*CheckObj)->HasField(NextField) && (*CheckObj)->GetField<EJson::None>(NextField)->Type == EJson::String)
		{
			Result.NextNodeId = (*CheckObj)->GetStringField(NextField);
		}
		
		return Result;
	}

	Result.NewState = NextState;
	if (Choice->HasField(TEXT("goto")) && Choice->GetField<EJson::None>(TEXT("goto"))->Type == EJson::String)
	{
		Result.NextNodeId = Choice->GetStringField(TEXT("goto"));
	}
	return Result;
}

FParlanceAdvanceResult UParlanceRuntime::AdvanceNodeInternal(const TSharedPtr<FJsonObject>& Dialogue, const FString& NodeId, const FParlanceState& State)
{
	FParlanceAdvanceResult Result;
	TSharedPtr<FJsonObject> Node = FindNode(Dialogue, NodeId);
	if (!Node.IsValid())
	{
		Result.Error = FString::Printf(TEXT("node '%s' does not exist in dialogue '%s'"), *NodeId, *Dialogue->GetStringField(TEXT("id")));
		return Result;
	}

	if (!Node->HasField(TEXT("next")))
	{
		Result.Error = FString::Printf(TEXT("node '%s' has no 'next' to advance from"), *NodeId);
		return Result;
	}

	FString TargetId;
	if (Node->GetField<EJson::None>(TEXT("next"))->Type == EJson::String)
	{
		TargetId = Node->GetStringField(TEXT("next"));
	}

	// Node-level showIf skip walk (contract 0.11.0): cross gated nodes whose gate
	// fails, following each one's `next`, until a shown node is reached. A ring of
	// failing gates is COND-invalid data and is reported, not looped. onEnter does
	// not fire here — advance is navigation, exactly as the ungated path is.
	TSharedPtr<FJsonObject> EmptyProject = MakeShared<FJsonObject>();
	TSet<FString> Visited;
	for (;;)
	{
		TSharedPtr<FJsonObject> TargetNode = FindNode(Dialogue, TargetId);
		if (!TargetNode.IsValid())
		{
			Result.Error = FString::Printf(TEXT("next target '%s' does not exist in dialogue '%s'"), *TargetId, *Dialogue->GetStringField(TEXT("id")));
			return Result;
		}
		if (!TargetNode->HasField(TEXT("showIf"))) break;
		if (Evaluate(TargetNode->GetObjectField(TEXT("showIf")), State, EmptyProject)) break;
		if (Visited.Contains(TargetId))
		{
			Result.Error = TEXT("Cycle among conditional nodes: resolution cannot escape");
			return Result;
		}
		Visited.Add(TargetId);
		if (!TargetNode->HasField(TEXT("next")))
		{
			Result.Error = FString::Printf(TEXT("conditional node '%s' has no 'next' to skip to"), *TargetId);
			return Result;
		}
		TargetId = TargetNode->GetStringField(TEXT("next"));
	}

	Result.NextNodeId = TargetId;
	Result.NewState = State;
	return Result;
}

FString UParlanceRuntime::ResolveCharacterDialogueInternal(const FParlanceState& State, const TSharedPtr<FJsonObject>& Character, const TSharedPtr<FJsonObject>& Project)
{
	if (!Character.IsValid()) return TEXT("");

	const TArray<TSharedPtr<FJsonValue>>* DialoguesArray;
	if (Character->TryGetArrayField(TEXT("dialogues"), DialoguesArray))
	{
		for (const auto& RungVal : *DialoguesArray)
		{
			if (RungVal->Type == EJson::Object)
			{
				TSharedPtr<FJsonObject> Rung = RungVal->AsObject();
				if (Rung->HasField(TEXT("showIf")) && !Evaluate(Rung->GetObjectField(TEXT("showIf")), State, Project))
				{
					continue;
				}
				if (Rung->HasField(TEXT("dialogue")))
				{
					return Rung->GetStringField(TEXT("dialogue"));
				}
			}
		}
	}
	return TEXT("");
}
