#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WaxPlayerDataAsset.generated.h"

/** 플레이어 체감 튜닝 수치 (카메라·상반신 Pitch·파편 걷어차기). 캐릭터가 BeginPlay에서 런타임 필드로 복사 */
UCLASS(BlueprintType)
class WAXPPULAB_API UWaxPlayerDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** 캡슐 기준 1인칭 카메라 기본 상대 위치 (cm, X: 전후, Y: 좌우, Z: 높이) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector CameraBaseOffset = FVector(8.0f, 0.0f, 64.0f);

	/** 1인칭 메시 머리 움직임을 카메라에 반영할 비율 (0: 완전 고정, 1: 100% 추종) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HeadFollowAlpha = 0.25f;

	/** 카메라 위치 보간 속도 (1/초). 높일수록 즉각 반응, 0이면 보간 없이 즉시 스냅 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float HeadFollowInterpSpeed = 18.0f;

	/** 머리 추종 시 전후(X) 이동 허용 최대치 (cm). 줄이면 펀치·숙임 시 메시에 파묻힘 방지 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0"))
	float MaxHeadForwardOffset = 8.0f;

	/** 카메라 위치 추종 기준으로 참조할 1인칭 메시 본/소켓 이름 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FName HeadSocketName = FName(TEXT("head"));

	/** 3인칭 프리뷰 시 시선 기준 카메라 오프셋 (cm, X: 뒤로(-), Y: 우측(+), Z: 위(+)) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector ThirdPersonPreviewOffset = FVector(-170.0f, 35.0f, 10.0f);

	/** 상반신 시선(Pitch) 추종 활성화 여부 (위·아래 조준 시 팔·상체 함께 기울임) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody")
	bool bEnableUpperBodyPitch = true;

	/** 상반신 시선 Pitch 보간 속도 (1/초). 높일수록 즉각 반응, 0이면 보간 없이 즉시 반영 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody", meta = (ClampMin = "0.0", EditCondition = "bEnableUpperBodyPitch"))
	float AimPitchInterpSpeed = 16.0f;

	/** 상반신 Pitch 최대 기울기 각도 (도). 클수록 위·아래 조준 시 상체가 더 많이 기울어짐 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody", meta = (ClampMin = "0.0", ClampMax = "85.0", EditCondition = "bEnableUpperBodyPitch"))
	float MaxUpperBodyPitchDeg = 45.0f;

	/** spine_01 본에 분배할 상반신 Pitch 비율 (spine_01~03 합 1.0 권장) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bEnableUpperBodyPitch"))
	float Spine01PitchWeight = 0.25f;

	/** spine_02 본에 분배할 상반신 Pitch 비율 (spine_01~03 합 1.0 권장) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bEnableUpperBodyPitch"))
	float Spine02PitchWeight = 0.35f;

	/** spine_03 본에 분배할 상반신 Pitch 비율 (spine_01~03 합 1.0 권장) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UpperBody", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bEnableUpperBodyPitch"))
	float Spine03PitchWeight = 0.40f;

	/** 이동 중 발밑 왁스 파편을 걷어차는 물리 반응 활성화 여부 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick")
	bool bEnableDebrisKick = true;

	/** 발밑 파편을 감지·충격할 구 반경 (cm). 키우면 더 넓은 범위의 파편을 밀어냄 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick", meta = (ClampMin = "10.0"))
	float DebrisKickRadius = 85.0f;

	/** 캐릭터 수평 이동 속도 대비 파편에 전달할 속도 배율. 높일수록 강하게 날아감 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick", meta = (ClampMin = "0.0"))
	float DebrisKickStrength = 1.35f;

	/** 파편을 차낼 때 추가로 부여할 상향 속도 (cm/s). 높일수록 높게 튐 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick", meta = (ClampMin = "0.0"))
	float DebrisKickUpwardBoost = 160.0f;

	/** 파편 걷어차기가 발동되는 최소 수평 이동 속도 (cm/s). 높이면 미세 움직임 무시 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick", meta = (ClampMin = "0.0"))
	float DebrisKickMinMoveSpeed = 25.0f;

	/** 걷어차기 구 중심 높이 (cm, 캡슐 중심 기준). 낮추면 발목 높이 파편만, 올리면 정강이 높이까지 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DebrisKick")
	float DebrisKickHeightOffset = -35.0f;

	/** 1인칭 팔·무기 렌더링 시야각 (도). 키우면 팔이 작고 넓게 보임 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|FirstPerson", meta = (ClampMin = "30.0", ClampMax = "120.0"))
	float FirstPersonFieldOfView = 70.0f;

	/** 1인칭 팔·무기 렌더링 스케일. 낮추면 벽에 덜 파묻힘 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|FirstPerson", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float FirstPersonScale = 0.6f;

	/** 내려다볼 수 있는 최대 각도 (도, 음수) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "-89.0", ClampMax = "0.0"))
	float ViewPitchMin = -70.0f;

	/** 올려다볼 수 있는 최대 각도 (도) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float ViewPitchMax = 80.0f;

	/** 지상 기본 이동 속도 (cm/s). 공격 중 이동 배율의 기준값 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float MaxWalkSpeed = 600.0f;

	/** 점프 시 위쪽 초기 속도 (cm/s). 높이면 점프 높이가 올라감 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float JumpZVelocity = 420.0f;

	/** 플레이어 중력 배율. 높이면 점프 후 빨리 떨어짐 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.1"))
	float GravityScale = 1.0f;

	/** 지상 이동 가속도 (cm/s²). 높이면 최고 속도에 빨리 도달 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float MaxAcceleration = 2048.0f;

	/** 지상에서 입력을 놓았을 때 감속 (cm/s²). 높이면 즉시 멈춤 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float BrakingDecelerationWalking = 2048.0f;

	/** 지상 마찰 계수. 높이면 방향 전환이 빠릿하고, 낮추면 미끄러짐 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float GroundFriction = 8.0f;

	/** 공중에서 방향 조작이 먹는 정도 (0~1). 높이면 점프 중 방향 전환이 쉬움 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirControl = 0.5f;

	/** 공중에서 입력이 없을 때 수평 감속 (cm/s²). 높이면 공중에서 빨리 멈춤 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float BrakingDecelerationFalling = 1500.0f;
};
