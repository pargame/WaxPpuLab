#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Chaos/ChaosGameplayEventDispatcher.h"
#include "WaxBreakableTypes.h"
#include "WaxHittable.h"
#include "WaxBreakablePartComponent.generated.h"

class UGeometryCollection;
class UGeometryCollectionComponent;
class UCullingField;
class URadialFalloff;
class UUniformInteger;
class UUniformScalar;
class UUniformVector;
class UWaxBreakablePartComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaxImpactApplied, FVector, WorldImpactPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWaxPartBroken, UWaxBreakablePartComponent*, Part, FVector, WorldLocation);

/**
 * GeometryCollection 부위 하나의 파괴 물리를 담당하는 공통 계층.
 * 껍질·눈 등 모든 부위가 같은 규칙을 공유한다.
 * 타격은 Strain만 가하고, Kinematic(몸에 붙음)은 남은 본체 하나에만 허용하며 나머지 조각은 모두 Dynamic으로 떨어뜨린다.
 * 떨어진 조각은 엔진 RemoveOnBreak(축소 제거)로 조각마다 수명 후 줄어들어 사라지며, 그 시간 값은 부위 설정(DA)이 GC 동적 속성에 덮어쓴다.
 */
UCLASS(ClassGroup = (WaxDemo), meta = (BlueprintSpawnableComponent))
class WAXPPULAB_API UWaxBreakablePartComponent : public UActorComponent, public IWaxHittable
{
	GENERATED_BODY()

public:
	UWaxBreakablePartComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 부위 초기화. RestAsset 지정 전에 파괴 임계값을 적용함. Settings는 데이터 에셋 안의 구조체를 직접 가리킴(복사하지 않음). LateralSign은 몸 기준 바깥 옆 방향(-1 왼쪽, +1 오른쪽) */
	void InitializePart(UGeometryCollectionComponent* InCollection, UGeometryCollection* RestAsset, const FWaxBreakablePartSettings* InSettings, UObject* InSettingsOwner, float InLateralSign = 0.0f);

	virtual bool ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload) override;

	/** 타격 구로 부위를 깸. 실제로 영향을 받았으면 true */
	virtual bool ApplyImpact(const FVector& WorldImpactPoint, float Strain, float Radius);

	/** 이미 깨진 조각에 속도를 줌 */
	virtual void ApplyDebrisVelocity(const FVector& Origin, const FVector& Velocity, float Radius);

	/** 반경 안 모든 부위의 깨진 조각에 속도를 줌. 영향받은 부위 수 반환 */
	static int32 KickFragmentsInRadius(UWorld* World, const FVector& Origin, const FVector& Velocity, float Radius, const AActor* IgnoreActor);

	/** 부위 전체를 몸에서 떼어 냄 (DetachWholeOnBreak 탈락, 몸 붕괴 시 사용). 이후 조각은 일반 수명 규칙으로 사라짐 */
	void DetachWhole(const FVector& WorldPopVelocity);

	/** 몸 앞 방향 기준 탈락 속도 계산 (설정의 DetachPopVelocity 사용) */
	FVector ComputeDetachPopVelocity(const FVector& BodyForward) const;

	/** 아직 안 깨진 부위를 한 번에 산산조각 냄 */
	void ShatterWhole();

	/** 몸 부착을 모두 풀고 남은 덩어리를 전부 무너뜨림 (몸 전체 붕괴) */
	void ReleaseAll(float ReleaseStrain);

	UFUNCTION(BlueprintPure, Category = "WaxBreakable")
	bool IsBroken() const { return bBroken; }

	UFUNCTION(BlueprintPure, Category = "WaxBreakable")
	bool IsDetached() const { return bDetached; }

	UFUNCTION(BlueprintPure, Category = "WaxBreakable")
	bool HasBrokenPieces() const { return BrokenLeafIndices.Num() > 0; }

	UFUNCTION(BlueprintPure, Category = "WaxBreakable")
	float GetRemainingRatio() const;

	/** 몸에 붙어 있는 조각들의 가장 낮은 월드 Z. 아직 안 깨졌거나 떼어 냄·붕괴 뒤면 false */
	bool ComputeAttachedLowestZ(float& OutLowestZ);

	/** 반경 안에 몸에 붙어 있는 조각 수. 아직 안 깨졌으면 INDEX_NONE(검사 불필요), 떼어 냄·붕괴 뒤면 0 */
	int32 CountAttachedLeavesNear(const FVector& WorldPoint, float Radius);

	/** 몸에 붙어 있는 조각 중 중심이 반경 안에 든 것이 하나라도 있으면 true. 실제 피격 판정(넉백 등 피격 반응의 선제조건)에 씀 */
	bool HasAttachedLeafCenterInRadius(const FVector& WorldPoint, float Radius);

	/** 모든 조각(잎)의 현재 월드 중심 (물리 결과 기준). 산산조각 난 뒤에 씀 */
	void GetBrokenLeafWorldCenters(TArray<FVector>& OutCenters);

	/** 아직 덩어리(자식이 있는 노드)로 활성인 개수. 디버그 로그용 */
	int32 CountActiveClusters() const;

	bool IsReleased() const { return bReleased; }

	/** 마지막 깨짐 이벤트 시각 (초). 깨진 적 없으면 음수 */
	float GetLastBreakTime() const { return LastBreakTime; }
	UGeometryCollectionComponent* GetCollection() const { return Collection; }
	const FWaxBreakablePartSettings& GetPartSettings() const;

	/** 타격이 이 부위에 적용될 때마다 (버틴 타격 포함) */
	UPROPERTY(BlueprintAssignable, Category = "WaxBreakable|Events")
	FOnWaxImpactApplied OnWaxImpactApplied;

	/** 부위가 처음 깨질 때 */
	UPROPERTY(BlueprintAssignable, Category = "WaxBreakable|Events")
	FOnWaxPartBroken OnPartBroken;

protected:
	/** 하위 계층 훅: 깨짐 이벤트마다 (조각 단위) */
	virtual void OnFragmentBroken(const FChaosBreakEvent& BreakEvent) {}

	void EnsureFieldNodes();
	void RefreshTickEnabled();
	virtual bool NeedsTick() const;
	float GetNow() const;

	UPROPERTY(Transient)
	TObjectPtr<UGeometryCollectionComponent> Collection;

	TSet<int32> LeafNodeIndices;
	TSet<int32> BrokenLeafIndices;

private:
	UFUNCTION()
	void HandleChaosBreakEvent(const FChaosBreakEvent& BreakEvent);

	void BuildLeafCache();
	/** 타격 누적: 반경 안 몸에 붙은 조각(클러스터 포함)의 남은 강도(엔진 InternalStrain)를 타격 세기만큼 영구히 깎음. 0 이하가 되면 엔진이 깸 */
	void ApplyStrain(const FVector& WorldImpactPoint, float Strain, float Radius);
	bool NeedsAnchorRule() const;
	void ExtendLooseRule();
	void EnforceAnchorRule();
	void SyncFragmentRemovalTimers();
	bool IsLeafAttached(const class FGeometryCollectionDynamicStateFacade& DynamicState, const class FGeometryDynamicCollection& Dyn, int32 Leaf) const;
	void ApplyLooseFragmentProfile();
	void PlayPartSound(USoundBase* Sound, const FVector& Location, float Volume, const FVector2D& PitchRange) const;

	UPROPERTY(Transient)
	TObjectPtr<UObject> SettingsOwner;

	const FWaxBreakablePartSettings* Settings = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<URadialFalloff> MaskFalloff;

	UPROPERTY(Transient)
	TObjectPtr<UUniformInteger> StateValue;

	UPROPERTY(Transient)
	TObjectPtr<UUniformScalar> UniformStrain;

	UPROPERTY(Transient)
	TObjectPtr<UUniformVector> UniformVelocity;

	UPROPERTY(Transient)
	TObjectPtr<UCullingField> LocalVelocity;

	/** 떼어 냄·전체 붕괴 이후 Kinematic 정리 규칙을 계속 적용할 마감 시각 (모든 조각 수명이 끝날 때까지) */
	float LooseRuleUntil = -1.0f;
	float LastBreakTime = -1.0f;
	/** 안 깨진 채 떼어진 부위를 산산조각 낼 시각. 음수면 예약 없음 */
	float PendingShatterTime = -1.0f;

	/** 에셋 기준 조각별 컴포넌트 공간 자세. 몸에 붙은 조각의 현재 위치 계산에 사용 */
	TArray<FTransform3f> RestComponentSpace;
	/** 에셋 기준 노드별(클러스터 포함) 컴포넌트 공간 중심. 클러스터는 아래 잎 중심의 평균 */
	TArray<FVector> RestNodeCenters;
	/** 노드별 아래 잎 목록 (잎 자신 포함) */
	TArray<TArray<int32>> NodeLeaves;
	int32 RemovalSeed = 0;
	/** 떨어진 조각 충돌 프로필을 적용한 조각 수 (새 조각이 생겼을 때만 다시 적용) */
	int32 LooseProfileAppliedCount = 0;
	bool bWarnedMissingLooseProfile = false;
	float LateralSign = 0.0f;
	int32 HitCount = 0;
	bool bBroken = false;
	bool bDetached = false;
	bool bReleased = false;
};
