#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaxHittable.h"
#include "WaxMonsterCore.generated.h"

class AWaxMonsterBase;
class UGeometryCollectionComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UWaxBreakablePartComponent;
class UWaxMonsterDataAsset;

UENUM(BlueprintType)
enum class EWaxCoreState : uint8
{
	Falling,
	/** 바닥에 멈춤. 부활 게이지가 오르는 중 (채움 시작 비율 전까지 맨 코어) */
	Dormant,
	/** 부활 게이지가 채움 시작 비율을 넘어 몬스터 왁스가 차오르는 중 */
	Filling,
	/** 내구가 다해 조각남. 부활 불가 */
	Shattered,
	/** 조각이 경험치 구체로 바뀌어 떠 있음. 플레이어가 가까이 오면 흡수 */
	Orbs,
	/** 구체가 플레이어에게 날아가는 중 */
	Absorbing,
	Dead
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaxCorePermanentlyKilled, AWaxMonsterCore*, KilledCore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWaxCoreAbsorbed, AWaxMonsterCore*, AbsorbedCore, int32, ExpValue);

/** 떠 있는 경험치 구체 하나 */
struct FWaxCoreOrb
{
	FVector Start = FVector::ZeroVector;
	FVector Hover = FVector::ZeroVector;
	FVector Current = FVector::ZeroVector;
	FVector FlyFrom = FVector::ZeroVector;
	float Phase = 0.0f;
	float FlyDelay = 0.0f;
	bool bAbsorbed = false;
};

UCLASS()
class WAXPPULAB_API AWaxMonsterCore : public AActor, public IWaxHittable
{
	GENERATED_BODY()

public:
	AWaxMonsterCore();

	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintCallable, Category = "WaxCore")
	void InitializeCore(TSubclassOf<AWaxMonsterBase> InMonsterClass, UWaxMonsterDataAsset* InDataAsset, float InCapsuleHalfHeight);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "WaxCore")
	void KillCore();
	virtual void KillCore_Implementation();

	UFUNCTION(BlueprintPure, Category = "WaxCore")
	EWaxCoreState GetCoreState() const { return CoreState; }

	/** 코어 내구 (1 온전 → 0 조각남) */
	UFUNCTION(BlueprintPure, Category = "WaxCore")
	float GetIntegrity() const { return Integrity; }

	/** 부활 게이지 (0 맨 코어 → 채움 시작 비율에서 왁스 차오름 시작 → 1 부활) */
	UFUNCTION(BlueprintPure, Category = "WaxCore")
	float GetReviveGauge() const { return ReviveGauge; }

	virtual bool ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload) override;

	/** 코어 위에 상태·게이지 디버그 텍스트 표시 (몬스터의 bShowDebugStatus를 물려받음) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaxCore|Debug")
	bool bShowDebugStatus = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	/** 깨지는 코어 겉모습. 온전한 동안은 CoreMesh(물리·충돌 담당, 숨김)에 Kinematic으로 붙어 따라감 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UGeometryCollectionComponent> CoreGC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UWaxBreakablePartComponent> CorePart;

	UPROPERTY(BlueprintAssignable, Category = "WaxCore|Events")
	FOnWaxCorePermanentlyKilled OnCorePermanentlyKilled;

	/** 경험치 구체 전부가 플레이어에게 흡수됐을 때 */
	UPROPERTY(BlueprintAssignable, Category = "WaxCore|Events")
	FOnWaxCoreAbsorbed OnCoreAbsorbed;

	/** 경험치 구체 표시 (월드 좌표 인스턴스) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UInstancedStaticMeshComponent> OrbInstances;

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "WaxCore|Events")
	void BP_OnCoreReviveStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "WaxCore|Events")
	void BP_OnCoreRevived(AWaxMonsterBase* RevivedMonster);

private:
	const UWaxMonsterDataAsset& CoreData() const;
	UFUNCTION()
	void HandleCoreHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	void Shatter();
	void SpawnOrbs();
	void UpdateOrbs();
	void QueueAbsorbIfPlayerNear();
	void BeginAbsorb();
	void UpdateAbsorb();
	void FinishAbsorb();
	float GetOrbScale() const;
	void StartHitShake(const FVector& Direction);
	void UpdateHitShake(float DeltaTime);
	void DrawDebugStatus() const;
	float GetFillAlpha() const;
	void StartFill();
	void CancelFill();
	void UpdateFill(float DeltaTime);
	void FinishRevive();

	UPROPERTY(Transient)
	TSubclassOf<AWaxMonsterBase> MonsterClassToRevive;

	UPROPERTY(Transient)
	TObjectPtr<UWaxMonsterDataAsset> MonsterData;

	/** 왁스가 차오르는 동안 멈춰 있는 부활 몬스터 */
	UPROPERTY(Transient)
	TObjectPtr<AWaxMonsterBase> FillingMonster;

	EWaxCoreState CoreState = EWaxCoreState::Falling;
	FVector FillStartCoreLocation = FVector::ZeroVector;
	FVector FillTargetCoreLocation = FVector::ZeroVector;
	/** 부활 몬스터의 대략적 몸 반경 (cm). 차오르는 중 피격 판정에 씀 */
	float FillBodyRadius = 0.0f;
	/** 화면에 보이는 차오름 비율. 게이지가 떨어지면 부드럽게 따라 줄어듦 */
	float VisualFillAlpha = 0.0f;
	float ReviveGauge = 0.0f;
	float ReviveRegenPauseRemaining = 0.0f;
	float SpawnInvulnerableRemaining = 0.0f;
	TArray<FWaxCoreOrb> Orbs;
	FVector AbsorbCenter = FVector::ZeroVector;
	TWeakObjectPtr<APawn> AbsorbTarget;
	/** 조각난 뒤 플레이어가 한 번이라도 흡수 거리에 들어오면 예약. 구체가 다 떠오르면 흡수 시작 */
	bool bAbsorbQueued = false;
	float MonsterCapsuleHalfHeight = 110.0f;
	float StateElapsed = 0.0f;
	float Integrity = 1.0f;
	FVector HitShakeDirection = FVector::ZeroVector;
	float HitShakeRemaining = 0.0f;
	bool bHasBreakableCollection = false;
	double NextAllowedBounceSoundTime = 0.0;
};
