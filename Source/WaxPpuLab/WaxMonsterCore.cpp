#include "WaxMonsterCore.h"

#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "WaxBreakablePartComponent.h"
#include "WaxMonsterBase.h"
#include "WaxMonsterDataAsset.h"

AWaxMonsterCore::AWaxMonsterCore()
{
	PrimaryActorTick.bCanEverTick = true;

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	RootComponent = CoreMesh;
	CoreMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	CoreMesh->SetCollisionObjectType(ECC_WorldDynamic);
	CoreMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	CoreMesh->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	CoreMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CoreMesh->SetNotifyRigidBodyCollision(true);
	CoreMesh->SetReceivesDecals(false);
	CoreMesh->SetLinearDamping(0.35f);
	CoreMesh->SetAngularDamping(0.6f);

	RevivePreviewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RevivePreviewMesh"));
	RevivePreviewMesh->SetupAttachment(RootComponent);
	RevivePreviewMesh->SetUsingAbsoluteLocation(true);
	RevivePreviewMesh->SetUsingAbsoluteRotation(true);
	RevivePreviewMesh->SetUsingAbsoluteScale(true);
	RevivePreviewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RevivePreviewMesh->SetReceivesDecals(false);
	RevivePreviewMesh->SetVisibility(false);

	// 파편 GC 기본 설정은 몬스터 파괴 부위와 같음 (ObjectType Dynamic, 온전한 동안 Kinematic 고정은 CorePart가 담당)
	CoreGC = CreateDefaultSubobject<UGeometryCollectionComponent>(TEXT("CoreGC"));
	CoreGC->SetupAttachment(RootComponent);
	CoreGC->ObjectType = EObjectStateTypeEnum::Chaos_Object_Dynamic;
	CoreGC->bForceUpdateActiveTransforms = true;
	CoreGC->SetEnableDamageFromCollision(false);
	CoreGC->bNotifyCollisions = true;
	CoreGC->SetNotifyRigidBodyCollision(true);
	CoreGC->SetNotifyBreaks(true);
	CoreGC->SetCollisionProfileName(TEXT("PhysicsActor"));
	CoreGC->SetCollisionObjectType(ECC_PhysicsBody);
	CoreGC->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	CoreGC->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CoreGC->bAllowRemovalOnSleep = false;
	CoreGC->bAllowRemovalOnBreak = true;
	CoreGC->SetReceivesDecals(false);
	CoreGC->SetVisibility(false);

	CorePart = CreateDefaultSubobject<UWaxBreakablePartComponent>(TEXT("CorePart"));
}

void AWaxMonsterCore::InitializeCore(TSubclassOf<AWaxMonsterBase> InMonsterClass, UWaxMonsterDataAsset* InDataAsset, float InCapsuleHalfHeight)
{
	MonsterClassToRevive = InMonsterClass;
	MonsterData = InDataAsset;
	MonsterCapsuleHalfHeight = FMath::Max(50.0f, InCapsuleHalfHeight);
	CoreState = EWaxCoreState::Falling;
	StateElapsed = 0.0f;

	if (MonsterData)
	{
		if (MonsterData->CoreMeshAsset)
		{
			CoreMesh->SetStaticMesh(MonsterData->CoreMeshAsset);
		}
		if (MonsterData->CoreMaterial)
		{
			CoreMesh->SetMaterial(0, MonsterData->CoreMaterial);
		}
		if (MonsterData->CorePhysicalMaterial)
		{
			CoreMesh->SetPhysMaterialOverride(MonsterData->CorePhysicalMaterial);
		}
		CoreMesh->SetWorldScale3D(MonsterData->CoreRelativeScale);
		CoreMesh->SetLinearDamping(MonsterData->CoreLinearDamping);
		CoreMesh->SetAngularDamping(MonsterData->CoreAngularDamping);

		if (MonsterData->RevivePreviewMeshAsset)
		{
			RevivePreviewMesh->SetStaticMesh(MonsterData->RevivePreviewMeshAsset);
		}
		if (MonsterData->RevivePreviewMaterial)
		{
			RevivePreviewMesh->SetMaterial(0, MonsterData->RevivePreviewMaterial);
		}
		ReviveTargetScale = MonsterData->RevivePreviewScale;
	}

	// 온전한 동안 물리·충돌·바운스 소리는 CoreMesh가 맡고, 겉모습은 거기에 Kinematic으로 붙은 파편 GC가 보여 줌
	Integrity = 1.0f;
	bHasBreakableCollection = MonsterData && MonsterData->CoreCollectionAsset;
	if (bHasBreakableCollection)
	{
		if (MonsterData->CoreMaterial)
		{
			CoreGC->SetMaterial(0, MonsterData->CoreMaterial);
			CoreGC->SetMaterial(1, MonsterData->CoreMaterial);
		}
		CoreGC->SetVisibility(true);
		CorePart->InitializePart(CoreGC, MonsterData->CoreCollectionAsset, &MonsterData->CorePart, MonsterData);
		CoreMesh->SetVisibility(false);
	}
	else
	{
		CoreGC->SetVisibility(false);
		CoreGC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CorePart->InitializePart(nullptr, nullptr, nullptr, nullptr);
	}

	CoreMesh->OnComponentHit.RemoveDynamic(this, &AWaxMonsterCore::HandleCoreHit);
	CoreMesh->OnComponentHit.AddDynamic(this, &AWaxMonsterCore::HandleCoreHit);
	CoreMesh->SetSimulatePhysics(true);

	const FVector PopMin = MonsterData ? MonsterData->CorePopVelocityMin : FVector(-90.0f, -90.0f, 110.0f);
	const FVector PopMax = MonsterData ? MonsterData->CorePopVelocityMax : FVector(90.0f, 90.0f, 175.0f);
	const FVector PopVel(
		FMath::FRandRange(PopMin.X, PopMax.X),
		FMath::FRandRange(PopMin.Y, PopMax.Y),
		FMath::FRandRange(PopMin.Z, PopMax.Z));
	CoreMesh->SetPhysicsLinearVelocity(PopVel);
	const float MaxAng = CoreData().CorePopMaxAngularSpeedDeg;
	CoreMesh->SetPhysicsAngularVelocityInDegrees(FVector(
		FMath::FRandRange(-MaxAng, MaxAng),
		FMath::FRandRange(-MaxAng, MaxAng),
		FMath::FRandRange(-MaxAng, MaxAng)));
}

void AWaxMonsterCore::HandleCoreHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (CoreState == EWaxCoreState::Dead || !GetWorld() || !MonsterData || !MonsterData->CoreBounceSound)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextAllowedBounceSoundTime)
	{
		return;
	}

	const float Speed = CoreMesh ? CoreMesh->GetPhysicsLinearVelocity().Size() : 0.0f;
	const UWaxMonsterDataAsset& D = CoreData();
	if (Speed < D.CoreBounceMinSpeed)
	{
		return;
	}

	const float Vol = FMath::Clamp(Speed / FMath::Max(1.0f, D.CoreBounceVolumeSpeedRef), D.CoreBounceVolumeRange.X, D.CoreBounceVolumeRange.Y);
	UGameplayStatics::PlaySoundAtLocation(this, D.CoreBounceSound, Hit.ImpactPoint, Vol, FMath::FRandRange(D.CoreBouncePitchRange.X, D.CoreBouncePitchRange.Y));
	NextAllowedBounceSoundTime = Now + D.CoreBounceCooldownSec;
}

void AWaxMonsterCore::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (CoreState == EWaxCoreState::Dead)
	{
		return;
	}

	StateElapsed += DeltaTime;
	UpdateHitShake(DeltaTime);
	DrawDebugStatus();

	if (CoreState == EWaxCoreState::Shattered)
	{
		return;
	}

	if (CoreState == EWaxCoreState::Falling)
	{
		const float Speed = CoreMesh ? CoreMesh->GetPhysicsLinearVelocity().Size() : 0.0f;
		const UWaxMonsterDataAsset& D = CoreData();
		if (StateElapsed >= D.CoreSettleMaxSec || (StateElapsed >= D.CoreSettleMinSec && Speed < D.CoreSettleSpeedThreshold))
		{
			CoreState = EWaxCoreState::Dormant;
			StateElapsed = 0.0f;
		}
	}
	else if (CoreState == EWaxCoreState::Dormant)
	{
		const bool bCanRevive = MonsterData && MonsterData->bEnableCoreRevive && MonsterClassToRevive != nullptr;
		const float ReviveDelay = MonsterData ? MonsterData->CoreReviveDelaySec : 5.0f;
		if (bCanRevive && StateElapsed >= ReviveDelay)
		{
			BeginReviving();
		}
	}
	else if (CoreState == EWaxCoreState::Reviving)
	{
		const float GrowDur = MonsterData ? FMath::Max(0.1f, MonsterData->ReviveGrowDuration) : 0.85f;
		const float Alpha = FMath::Clamp(StateElapsed / GrowDur, 0.0f, 1.0f);
		const UWaxMonsterDataAsset& D = CoreData();
		const float Smooth = FMath::InterpEaseOut(D.ReviveStartScale, 1.0f, Alpha, D.ReviveGrowEaseExp);
		const float Pulse = 1.0f + D.RevivePulseAmplitude * FMath::Sin(Alpha * PI * D.RevivePulseCycles) * (1.0f - Alpha);

		RevivePreviewMesh->SetWorldScale3D(ReviveTargetScale * Smooth * Pulse);

		if (Alpha >= 1.0f)
		{
			FinishReviving();
		}
	}
}

bool AWaxMonsterCore::ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload)
{
	if (CoreState == EWaxCoreState::Shattered || CoreState == EWaxCoreState::Reviving || CoreState == EWaxCoreState::Dead || Payload.Radius <= 0.0f)
	{
		return false;
	}

	// 몸과 같은 피격 기준: 조각 중심이 타격 반경 안. 파편 GC가 없으면 통짜 메시 중심으로 판정
	const bool bPieceHit = bHasBreakableCollection
		? CorePart->HasAttachedLeafCenterInRadius(Payload.Center, Payload.Radius)
		: FVector::DistSquared(CoreMesh->Bounds.Origin, Payload.Center) <= FMath::Square(Payload.Radius);
	if (!bPieceHit)
	{
		return false;
	}

	const UWaxMonsterDataAsset& D = CoreData();
	Integrity = FMath::Max(0.0f, Integrity - Payload.Strain / FMath::Max(1.0f, D.CoreHardness));
	if (Integrity <= 0.0f)
	{
		Shatter();
		return true;
	}

	StartHitShake(Payload.AimDirection);
	if (D.CoreHitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, D.CoreHitSound, CoreMesh->Bounds.Origin, D.CoreHitSoundVolume, FMath::FRandRange(D.CoreHitSoundPitchRange.X, D.CoreHitSoundPitchRange.Y));
	}
	return true;
}

void AWaxMonsterCore::Shatter()
{
	if (!bHasBreakableCollection)
	{
		KillCore();
		return;
	}

	CoreState = EWaxCoreState::Shattered;
	StateElapsed = 0.0f;

	// 물리 대리 메시를 끄고 GC를 떼어 Dynamic으로 풀어 준 뒤 한 번에 산산조각 냄 (원형 → 완전 조각, 부분 파괴 없음)
	CoreMesh->SetSimulatePhysics(false);
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreGC->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	CorePart->ReleaseAll(0.0f);
	CorePart->ShatterWhole();

	OnCorePermanentlyKilled.Broadcast(this);
}

void AWaxMonsterCore::StartHitShake(const FVector& Direction)
{
	const FVector Flat = Direction.GetSafeNormal2D();
	HitShakeDirection = Flat.IsNearlyZero() ? FVector::ForwardVector : Flat;
	HitShakeRemaining = CoreData().CoreHitShakeDuration;
}

void AWaxMonsterCore::UpdateHitShake(float DeltaTime)
{
	// 물리 몸체(CoreMesh)는 그대로 두고 보이는 GC만 흔듦 (굴러가지 않음)
	if (HitShakeRemaining <= 0.0f || !CoreGC || CoreGC->GetAttachParent() != CoreMesh)
	{
		return;
	}
	const UWaxMonsterDataAsset& D = CoreData();
	HitShakeRemaining = FMath::Max(0.0f, HitShakeRemaining - DeltaTime);
	const float Duration = FMath::Max(KINDA_SMALL_NUMBER, D.CoreHitShakeDuration);
	const float Elapsed = Duration - HitShakeRemaining;
	const float Decay = HitShakeRemaining / Duration;
	const float Offset = D.CoreHitShakeAmplitude * Decay * FMath::Sin(Elapsed * D.CoreHitShakeFrequency * 2.0f * PI);
	// 부모 스케일이 상대 위치에 곱해지므로 나눠서 월드 cm 기준을 맞춤
	const FVector ParentScale = CoreMesh->GetComponentScale();
	const FVector LocalDir = CoreMesh->GetComponentTransform().InverseTransformVectorNoScale(HitShakeDirection);
	CoreGC->SetRelativeLocation(LocalDir * Offset / FMath::Max(KINDA_SMALL_NUMBER, ParentScale.GetAbsMax()));
}

void AWaxMonsterCore::DrawDebugStatus() const
{
#if !UE_BUILD_SHIPPING
	if (!bShowDebugStatus || !GetWorld())
	{
		return;
	}
	static const TCHAR* StateNames[] = { TEXT("Falling"), TEXT("Dormant"), TEXT("Reviving"), TEXT("Shattered"), TEXT("Dead") };
	const uint8 StateIndex = static_cast<uint8>(CoreState);
	const FVector Origin = (bHasBreakableCollection && CoreGC ? CoreGC->Bounds.Origin : CoreMesh->Bounds.Origin);
	const FString Text = FString::Printf(TEXT("%s  I %.0f%%"), StateIndex < UE_ARRAY_COUNT(StateNames) ? StateNames[StateIndex] : TEXT("?"), Integrity * 100.0f);
	DrawDebugString(GetWorld(), Origin + FVector(0.0f, 0.0f, 80.0f), Text, nullptr, FColor::Cyan, 0.0f, true, 1.2f);
#endif
}

void AWaxMonsterCore::BeginReviving()
{
	CoreState = EWaxCoreState::Reviving;
	StateElapsed = 0.0f;

	FVector CoreLoc = CoreMesh->GetComponentLocation();
	float GroundZ = CoreLoc.Z;
	if (GetWorld())
	{
		FHitResult FloorHit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(WaxCoreReviveFloor), false, this);
		if (GetWorld()->LineTraceSingleByChannel(FloorHit, CoreLoc + FVector(0.0f, 0.0f, 150.0f), CoreLoc - FVector(0.0f, 0.0f, 400.0f), ECC_WorldStatic, Params))
		{
			GroundZ = FloorHit.ImpactPoint.Z;
		}
	}

	ReviveSpawnLocation = FVector(CoreLoc.X, CoreLoc.Y, GroundZ + MonsterCapsuleHalfHeight + 2.0f);

	CoreMesh->SetSimulatePhysics(false);
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RevivePreviewMesh->SetWorldLocation(ReviveSpawnLocation);
	RevivePreviewMesh->SetWorldRotation(FRotator::ZeroRotator);
	RevivePreviewMesh->SetWorldScale3D(ReviveTargetScale * CoreData().ReviveStartScale);
	RevivePreviewMesh->SetVisibility(true);

	BP_OnCoreReviveStarted();
}

void AWaxMonsterCore::FinishReviving()
{
	if (!GetWorld() || !MonsterClassToRevive)
	{
		Destroy();
		return;
	}

	const FTransform SpawnTransform(FRotator::ZeroRotator, ReviveSpawnLocation, FVector::OneVector);
	AWaxMonsterBase* Revived = GetWorld()->SpawnActorDeferred<AWaxMonsterBase>(
		MonsterClassToRevive,
		SpawnTransform,
		nullptr,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);

	if (Revived)
	{
		Revived->MonsterData = MonsterData;
		Revived->FinishSpawning(SpawnTransform);
		BP_OnCoreRevived(Revived);
	}

	CoreState = EWaxCoreState::Dead;
	Destroy();
}

void AWaxMonsterCore::KillCore_Implementation()
{
	if (CoreState == EWaxCoreState::Dead)
	{
		return;
	}

	CoreState = EWaxCoreState::Dead;
	OnCorePermanentlyKilled.Broadcast(this);
	Destroy();
}

const UWaxMonsterDataAsset& AWaxMonsterCore::CoreData() const
{
	return MonsterData ? *MonsterData : *GetDefault<UWaxMonsterDataAsset>();
}
