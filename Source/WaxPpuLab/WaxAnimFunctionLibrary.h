#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "WaxAnimFunctionLibrary.generated.h"

class ACharacter;

/** AnimBP AnimGraph에서 워커 스레드로 안전하게 호출하는 캐릭터 상태 조회 함수 모음 */
UCLASS(meta = (BlueprintThreadSafe))
class WAXPPULAB_API UWaxAnimFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 머리 고정(Look At) 노드 Alpha. 공격 DA의 HeadStabilizeAlpha를 부드럽게 따라간 값, 왁스 캐릭터가 아니면 0 */
	UFUNCTION(BlueprintPure, Category = "WaxDemo|Anim")
	static float GetHeadStabilizeAlpha(const ACharacter* Character);
};
