#include "ParlanceRng.h"

FParlanceRng::FParlanceRng(uint32 InSeed) : State(InSeed)
{
}

float FParlanceRng::NextFloat()
{
	State += 0x6D2B79F5;
	uint32 t = State;
	t = (t ^ (t >> 15)) * (t | 1);
	t ^= t + (t ^ (t >> 7)) * (t | 61);
	t = (t ^ (t >> 14));
	return (float)t / 4294967296.0f;
}
