#pragma once
#include "CoreMinimal.h"

class PARLANCE_API FParlanceRng
{
public:
	FParlanceRng(uint32 InSeed);
	float NextFloat();

private:
	uint32 State;
};
