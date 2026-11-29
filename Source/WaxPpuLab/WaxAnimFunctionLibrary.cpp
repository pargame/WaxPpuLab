#include "WaxAnimFunctionLibrary.h"

#include "WaxPpuLabCharacter.h"

float UWaxAnimFunctionLibrary::GetHeadStabilizeAlpha(const ACharacter* Character)
{
	const AWaxPpuLabCharacter* WaxCharacter = Cast<AWaxPpuLabCharacter>(Character);
	return WaxCharacter ? WaxCharacter->GetHeadStabilizeAlpha() : 0.0f;
}
