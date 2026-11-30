#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaxHittable.h"
#include "WaxMonsterCore.generated.h"

class AWaxMonsterBase;
class UGeometryCollectionComponent;
class UStaticMeshComponent;
class UWaxBreakablePartComponent;
class UWaxMonsterDataAsset;

UENUM(BlueprintType)
enum class EWaxCoreState : uint8
{
	Falling,
	Dormant,
	Reviving,
	/** 내구가 다해 조각남. 부활 불가 */
	Shattered,
	Dead
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaxCorePermanentlyKilled, AWaxMonsterCore*, KilledCore);

UCLASS()
class WAXPPULAB_API AWaxMonsterCore : public AActor, public IWaxHittable
{
	GENERATED_BODY()

public:
	AWaxMonsterCore();

	virtual void Tick(float DeltaTime) override;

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

	virtual bool ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload) override;

	/** 코어 위에 상태·게이지 디버그 텍스트 표시 (몬스터의 bShowDebugStatus를 물려받음) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaxCore|Debug")
	bool bShowDebugStatus = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UStaticMeshComponent> RevivePreviewMesh;

	/** 깨지는 코어 겉모습. 온전한 동안은 CoreMesh(물리·충돌 담당, 숨김)에 Kinematic으로 붙어 따라감 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UGeometryCollectionComponent> CoreGC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaxCore")
	TObjectPtr<UWaxBreakablePartComponent> CorePart;

	UPROPERTY(BlueprintAssignable, Category = "WaxCore|Events")
	FOnWaxCorePermanentlyKilled OnCorePermanentlyKilled;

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
	void StartHitShake(const FVector& Direction);
	void UpdateHitShake(float DeltaTime);
	void DrawDebugStatus() const;
	void BeginReviving();
	void FinishReviving();

	UPROPERTY(Transient)
	TSubclassOf<AWaxMonsterBase> MonsterClassToRevive;

	UPROPERTY(Transient)
	TObjectPtr<UWaxMonsterDataAsset> MonsterData;

	EWaxCoreState CoreState = EWaxCoreState::Falling;
	FVector ReviveTargetScale = FVector(1.85f, 1.85f, 1.85f);
	FVector ReviveSpawnLocation = FVector::ZeroVector;
	float MonsterCapsuleHalfHeight = 110.0f;
	float StateElapsed = 0.0f;
	float Integrity = 1.0f;
	FVector HitShakeDirection = FVector::ZeroVector;
	float HitShakeRemaining = 0.0f;
	bool bHasBreakableCollection = false;
	double NextAllowedBounceSoundTime = 0.0;
};
