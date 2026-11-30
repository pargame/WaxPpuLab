#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WaxHittable.h"
#include "WaxMonsterBase.generated.h"

class AWaxMonsterCore;
class UGeometryCollectionComponent;
class USceneComponent;
class UStaticMeshComponent;
class UWaxBreakablePartComponent;
class UWaxDestructibleComponent;
class UWaxLocomotionComponent;
class UWaxMonsterDataAsset;

UENUM(BlueprintType)
enum class EWaxMonsterState : uint8
{
	Active,
	Collapsed
};

UCLASS()
class WAXPPULAB_API AWaxMonsterBase : public ACharacter, public IWaxHittable
{
	GENERATED_BODY()

public:
	AWaxMonsterBase();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;
	virtual void OutsideWorldBounds() override;

	UFUNCTION(BlueprintCallable, Category = "WaxMonster")
	void InitializeFromData(UWaxMonsterDataAsset* InData);

	/** 몬스터 피격 단일 진입점: 눈 → 껍질 → 넉백 순서로 처리 */
	virtual bool ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload) override;

	UFUNCTION(BlueprintPure, Category = "WaxMonster|Eyes")
	int32 GetIntactEyeCount() const;

	/** 몬스터 튜닝 값의 단일 출처. 데이터 에셋이 없으면 클래스 기본값 */
	const UWaxMonsterDataAsset& GetMonsterData() const;

	/** 깨진 껍질에서 몸에 붙은 부분과 코어 중 가장 낮은 월드 Z. 껍질이 온전하면 false (구르는 몸을 바닥에 붙일 때 사용) */
	bool GetAttachedBodyLowestZ(float& OutLowestZ) const;

	UFUNCTION(BlueprintPure, Category = "WaxMonster")
	EWaxMonsterState GetMonsterState() const { return MonsterState; }

	/** 코어에서 왁스가 차오르는 부활 시작: 멈춘 채 숨기고, 맞으면 코어로 넘김 */
	void BeginReviveFill(AWaxMonsterCore* InReviveCore);

	/** 몸·눈을 코어 중심(월드)으로 Scale(0~1)만큼 오그라뜨려 그리고 표면을 울렁이게 함 (머티리얼 World Position Offset) */
	void SetReviveFill(const FVector& Center, float Scale, float WobbleAmplitude);

	/** 부활 완료: 원래 크기로 되돌리고 이동·충돌·틱을 되살림 */
	void FinishReviveFill();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<USceneComponent> BodyPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UGeometryCollectionComponent> ShellCollection;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UGeometryCollectionComponent> EyeLeftGC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UGeometryCollectionComponent> EyeRightGC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UWaxDestructibleComponent> WaxDestructible;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UWaxBreakablePartComponent> EyeLeftPart;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UWaxBreakablePartComponent> EyeRightPart;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "WaxMonster")
	TObjectPtr<UWaxLocomotionComponent> ActiveLocomotion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaxMonster")
	TObjectPtr<UWaxMonsterDataAsset> MonsterData;

	/** 화면에 살아있는 몬스터 수와 몬스터별 상태(위치·속도·껍질 위치 차이·남은 비율)를 표시하고, 사라짐 원인을 로그로 남김 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaxMonster|Debug")
	bool bShowDebugStatus = true;

protected:
	virtual void UpdateMonsterMovement(float DeltaTime);

	UFUNCTION(BlueprintImplementableEvent, Category = "WaxMonster|Events")
	void BP_OnWaxCollapsed(AWaxMonsterCore* SpawnedCore);

	UFUNCTION(BlueprintImplementableEvent, Category = "WaxMonster|Events")
	void BP_OnEyeShattered(FVector WorldLocation);

private:
	UFUNCTION()
	void HandleWaxCollapsed(AActor* CollapsedActor);

	UFUNCTION()
	void HandleEyeBroken(UWaxBreakablePartComponent* Part, FVector WorldLocation);

	void EnsureLocomotionComponent();
	void ConfigureEye(UGeometryCollectionComponent* EyeGC, UWaxBreakablePartComponent* EyePart, float LateralSign);
	void StartHitSlowdown();
	void ApplyKnockbackNow(const FVector& Velocity, float DurationSec);
	void DrawDebugStatus();
	void UpdateEyeSupport();

	UPROPERTY(Transient)
	TObjectPtr<AWaxMonsterCore> ReviveCore;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> ReviveFillMaterials;

	EWaxMonsterState MonsterState = EWaxMonsterState::Active;
	float HitSlowdownRemaining = 0.0f;
	FVector PendingKnockbackVelocity = FVector::ZeroVector;
	float PendingKnockbackDuration = 0.0f;
	uint64 PendingKnockbackFrame = 0;
	bool bHasPendingKnockback = false;
	bool bReportedAbnormal = false;
};
