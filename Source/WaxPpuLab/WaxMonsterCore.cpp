#include "WaxMonsterCore.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "WaxBreakablePartComponent.h"
#include "WaxMonsterBase.h"
#include "WaxMonsterDataAsset.h"
#include "WaxPpuLabCharacter.h"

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

	// 인스턴스 좌표를 월드 기준으로 쓰도록 컴포넌트를 월드 원점에 고정
	OrbInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("OrbInstances"));
	OrbInstances->SetupAttachment(RootComponent);
	OrbInstances->SetUsingAbsoluteLocation(true);
	OrbInstances->SetUsingAbsoluteRotation(true);
	OrbInstances->SetUsingAbsoluteScale(true);
	OrbInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbInstances->SetCastShadow(false);
	OrbInstances->SetReceivesDecals(false);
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
	}

	ReviveGauge = 0.0f;
	ReviveRegenPauseRemaining = 0.0f;
	SpawnInvulnerableRemaining = CoreData().CoreSpawnInvulnerableSec;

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
	SpawnInvulnerableRemaining = FMath::Max(0.0f, SpawnInvulnerableRemaining - DeltaTime);
	UpdateHitShake(DeltaTime);
	DrawDebugStatus();

	if (CoreState == EWaxCoreState::Shattered)
	{
		QueueAbsorbIfPlayerNear();
		if (StateElapsed >= CoreData().CorePart.FragmentLifeSecRange.X)
		{
			SpawnOrbs();
		}
		return;
	}
	if (CoreState == EWaxCoreState::Orbs)
	{
		// 조각은 전부 구체로 바뀌므로, 줄어드는 시간이 끝나면 덩어리로 남은 파편까지 모두 숨김
		if (CoreGC->IsVisible() && StateElapsed >= CoreData().CorePart.FragmentShrinkSecRange.Y)
		{
			if (bShowDebugStatus)
			{
				UE_LOG(LogTemp, Log, TEXT("WaxCore HideFragments activeClusters=%d"), CorePart->CountActiveClusters());
			}
			CoreGC->SetVisibility(false);
			CoreGC->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		UpdateOrbs();
		return;
	}
	if (CoreState == EWaxCoreState::Absorbing)
	{
		UpdateAbsorb();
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
	else if (CoreState == EWaxCoreState::Dormant || CoreState == EWaxCoreState::Filling)
	{
		if (ReviveRegenPauseRemaining > 0.0f)
		{
			ReviveRegenPauseRemaining = FMath::Max(0.0f, ReviveRegenPauseRemaining - DeltaTime);
		}
		else
		{
			ReviveGauge = FMath::Min(1.0f, ReviveGauge + DeltaTime / FMath::Max(0.5f, CoreData().ReviveTotalSec));
		}
		if (CoreState == EWaxCoreState::Dormant && ReviveGauge >= CoreData().ReviveFillStartRatio)
		{
			StartFill();
		}
		if (CoreState == EWaxCoreState::Filling)
		{
			if (ReviveGauge >= 1.0f)
			{
				FinishRevive();
			}
			else
			{
				UpdateFill(DeltaTime);
			}
		}
	}
}

bool AWaxMonsterCore::ReceiveWaxHit_Implementation(const FWaxHitPayload& Payload)
{
	if (CoreState == EWaxCoreState::Shattered || CoreState == EWaxCoreState::Orbs || CoreState == EWaxCoreState::Absorbing || CoreState == EWaxCoreState::Dead || Payload.Radius <= 0.0f || SpawnInvulnerableRemaining > 0.0f)
	{
		return false;
	}

	// 몸과 같은 피격 기준: 조각 중심이 타격 반경 안. 파편 GC가 없으면 통짜 메시 중심으로 판정.
	// 왁스가 차오르는 중에는 차오른 구에 닿기만 해도 맞음
	const float FillRadius = CoreState == EWaxCoreState::Filling ? VisualFillAlpha * FillBodyRadius : 0.0f;
	const bool bPieceHit = (FillRadius > 0.0f && FVector::Dist(CoreMesh->GetComponentLocation(), Payload.Center) <= Payload.Radius + FillRadius)
		|| (bHasBreakableCollection
			? CorePart->HasAttachedLeafCenterInRadius(Payload.Center, Payload.Radius)
			: FVector::DistSquared(CoreMesh->Bounds.Origin, Payload.Center) <= FMath::Square(Payload.Radius));
	if (!bPieceHit)
	{
		return false;
	}

	// 부활 게이지가 남아 있으면 그것만 되감고(남는 양은 버림), 0일 때만 내구를 깎음
	const UWaxMonsterDataAsset& D = CoreData();
	const float Damage = Payload.Strain / FMath::Max(1.0f, D.CoreHardness);
	ReviveRegenPauseRemaining = D.ReviveRegenPauseAfterHitSec;
	if (ReviveGauge > 0.0f)
	{
		ReviveGauge = FMath::Max(0.0f, ReviveGauge - Damage * D.ReviveRewindScale);
		if (CoreState == EWaxCoreState::Filling && ReviveGauge < D.ReviveFillStartRatio)
		{
			CancelFill();
		}
	}
	else
	{
		Integrity = FMath::Max(0.0f, Integrity - Damage);
		if (Integrity <= 0.0f)
		{
			Shatter();
			return true;
		}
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

	// 차오르다 게이지 0으로 오그라든 몬스터가 남아 있으면 함께 정리 (조각나면 부활 불가)
	if (IsValid(FillingMonster))
	{
		FillingMonster->Destroy();
	}
	FillingMonster = nullptr;

	CoreState = EWaxCoreState::Shattered;
	StateElapsed = 0.0f;
	AbsorbCenter = CoreGC->Bounds.Origin;
	bAbsorbQueued = false;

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
	static const TCHAR* StateNames[] = { TEXT("Falling"), TEXT("Dormant"), TEXT("Filling"), TEXT("Shattered"), TEXT("Orbs"), TEXT("Absorbing"), TEXT("Dead") };
	const uint8 StateIndex = static_cast<uint8>(CoreState);
	const FVector Origin = (bHasBreakableCollection && CoreGC ? CoreGC->Bounds.Origin : CoreMesh->Bounds.Origin);
	const FString Text = FString::Printf(TEXT("%s  R %.0f%%  I %.0f%%"), StateIndex < UE_ARRAY_COUNT(StateNames) ? StateNames[StateIndex] : TEXT("?"), ReviveGauge * 100.0f, Integrity * 100.0f);
	DrawDebugString(GetWorld(), Origin + FVector(0.0f, 0.0f, 80.0f), Text, nullptr, FColor::Cyan, 0.0f, true, 1.2f);
#endif
}

float AWaxMonsterCore::GetOrbScale() const
{
	const UWaxMonsterDataAsset& D = CoreData();
	const float MeshRadius = D.CoreOrbMesh ? D.CoreOrbMesh->GetBounds().SphereRadius : 0.0f;
	return MeshRadius > KINDA_SMALL_NUMBER ? D.CoreOrbRadius / MeshRadius : 0.0f;
}

void AWaxMonsterCore::SpawnOrbs()
{
	// 조각이 엔진 수명 규칙으로 줄어들기 시작하는 시점에 그 자리마다 구체를 하나씩 띄움
	const UWaxMonsterDataAsset& D = CoreData();
	CoreState = EWaxCoreState::Orbs;
	StateElapsed = 0.0f;
	Orbs.Reset();
	OrbInstances->ClearInstances();
	if (!D.CoreOrbMesh)
	{
		return;
	}
	OrbInstances->SetStaticMesh(D.CoreOrbMesh);
	if (D.CoreOrbMaterial)
	{
		OrbInstances->SetMaterial(0, D.CoreOrbMaterial);
	}

	UWorld* World = GetWorld();
	TArray<FVector> Centers;
	CorePart->GetBrokenLeafWorldCenters(Centers);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WaxCoreOrbFloor), false, this);
	for (const FVector& Center : Centers)
	{
		FWaxCoreOrb Orb;
		Orb.Start = Center;
		Orb.Current = Center;
		Orb.Phase = FMath::FRandRange(0.0f, 2.0f * PI);
		float GroundZ = Center.Z;
		FHitResult Hit;
		if (World && World->LineTraceSingleByChannel(Hit, Center + FVector(0.0f, 0.0f, 50.0f), Center - FVector(0.0f, 0.0f, 300.0f), ECC_WorldStatic, Params))
		{
			GroundZ = Hit.ImpactPoint.Z;
		}
		Orb.Hover = FVector(Center.X, Center.Y, GroundZ + D.CoreOrbHoverHeight);
		Orbs.Add(Orb);
		OrbInstances->AddInstance(FTransform(FQuat::Identity, Center, FVector(KINDA_SMALL_NUMBER)), true);
	}
}

void AWaxMonsterCore::UpdateOrbs()
{
	const UWaxMonsterDataAsset& D = CoreData();
	const float Rise = FMath::Clamp(StateElapsed / D.CoreOrbRiseSec, 0.0f, 1.0f);
	const float EasedRise = FMath::InterpEaseOut(0.0f, 1.0f, Rise, D.CoreOrbRiseEaseExp);
	const float Scale = GetOrbScale() * EasedRise;
	const double Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	for (int32 i = 0; i < Orbs.Num(); ++i)
	{
		FWaxCoreOrb& Orb = Orbs[i];
		Orb.Current = FMath::Lerp(Orb.Start, Orb.Hover, EasedRise) + FVector(0.0f, 0.0f, D.CoreOrbBobAmplitude * EasedRise * FMath::Sin(Time * D.CoreOrbBobSpeed + Orb.Phase));
		OrbInstances->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Orb.Current, FVector(Scale)), true, false, true);
	}
	OrbInstances->MarkRenderStateDirty();

	QueueAbsorbIfPlayerNear();
	if (bAbsorbQueued && StateElapsed >= D.CoreOrbRiseSec + D.CoreOrbHoldSec)
	{
		BeginAbsorb();
	}
}

void AWaxMonsterCore::QueueAbsorbIfPlayerNear()
{
	if (bAbsorbQueued)
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && FVector::Dist(Player->GetActorLocation(), AbsorbCenter) <= CoreData().CoreAbsorbRadius)
	{
		AbsorbTarget = Player;
		bAbsorbQueued = true;
	}
}

void AWaxMonsterCore::BeginAbsorb()
{
	CoreState = EWaxCoreState::Absorbing;
	StateElapsed = 0.0f;
	const float Stagger = CoreData().CoreAbsorbStaggerSec;
	for (FWaxCoreOrb& Orb : Orbs)
	{
		Orb.FlyFrom = Orb.Current;
		Orb.FlyDelay = FMath::FRandRange(0.0f, Stagger);
	}
	if (Orbs.Num() == 0)
	{
		FinishAbsorb();
	}
}

void AWaxMonsterCore::UpdateAbsorb()
{
	const UWaxMonsterDataAsset& D = CoreData();
	APawn* Player = AbsorbTarget.Get();
	if (!Player)
	{
		FinishAbsorb();
		return;
	}
	// 매 프레임 플레이어 위치를 다시 잡아 움직여도 따라감. 끝으로 갈수록 가속하며 작아짐
	const FVector Target = Player->GetActorLocation();
	const float BaseScale = GetOrbScale();
	bool bAllDone = true;
	for (int32 i = 0; i < Orbs.Num(); ++i)
	{
		FWaxCoreOrb& Orb = Orbs[i];
		if (Orb.bAbsorbed)
		{
			continue;
		}
		const float Alpha = FMath::Clamp((StateElapsed - Orb.FlyDelay) / D.CoreAbsorbFlySec, 0.0f, 1.0f);
		Orb.Current = FMath::Lerp(Orb.FlyFrom, Target, FMath::InterpEaseIn(0.0f, 1.0f, Alpha, D.CoreAbsorbEaseExp));
		if (Alpha >= 1.0f)
		{
			Orb.bAbsorbed = true;
			OrbInstances->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Target, FVector(KINDA_SMALL_NUMBER)), true, false, true);
			if (D.CoreOrbAbsorbSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, D.CoreOrbAbsorbSound, Target, D.CoreOrbAbsorbSoundVolume, FMath::FRandRange(D.CoreOrbAbsorbSoundPitchRange.X, D.CoreOrbAbsorbSoundPitchRange.Y));
			}
			continue;
		}
		bAllDone = false;
		OrbInstances->UpdateInstanceTransform(i, FTransform(FQuat::Identity, Orb.Current, FVector(BaseScale * FMath::Lerp(1.0f, D.CoreAbsorbEndScale, Alpha))), true, false, true);
	}
	OrbInstances->MarkRenderStateDirty();
	if (bAllDone)
	{
		FinishAbsorb();
	}
}

void AWaxMonsterCore::FinishAbsorb()
{
	const int32 Exp = CoreData().CoreExpValue;
	if (AWaxPpuLabCharacter* Character = Cast<AWaxPpuLabCharacter>(AbsorbTarget.Get()))
	{
		Character->AddCoreExp(Exp);
	}
	OnCoreAbsorbed.Broadcast(this, Exp);
	CoreState = EWaxCoreState::Dead;
	Destroy();
}

float AWaxMonsterCore::GetFillAlpha() const
{
	const float Start = CoreData().ReviveFillStartRatio;
	return FMath::Clamp((ReviveGauge - Start) / FMath::Max(KINDA_SMALL_NUMBER, 1.0f - Start), 0.0f, 1.0f);
}

void AWaxMonsterCore::StartFill()
{
	UWorld* World = GetWorld();
	if (!World || !MonsterClassToRevive)
	{
		return;
	}

	const FVector CoreLoc = CoreMesh->GetComponentLocation();
	float GroundZ = CoreLoc.Z;
	FHitResult FloorHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WaxCoreReviveFloor), false, this);
	if (World->LineTraceSingleByChannel(FloorHit, CoreLoc + FVector(0.0f, 0.0f, 150.0f), CoreLoc - FVector(0.0f, 0.0f, 400.0f), ECC_WorldStatic, Params))
	{
		GroundZ = FloorHit.ImpactPoint.Z;
	}

	const FTransform SpawnTransform(FRotator::ZeroRotator, FVector(CoreLoc.X, CoreLoc.Y, GroundZ + MonsterCapsuleHalfHeight + 2.0f), FVector::OneVector);
	AWaxMonsterBase* Monster = World->SpawnActorDeferred<AWaxMonsterBase>(MonsterClassToRevive, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Monster)
	{
		return;
	}
	Monster->MonsterData = MonsterData;
	Monster->bShowDebugStatus = bShowDebugStatus;
	Monster->FinishSpawning(SpawnTransform);

	// 코어는 물리를 멈추고 몬스터 몸속 코어 자리로 떠오르며, 몸이 그 중심에서 부풀어 나옴
	CoreMesh->SetSimulatePhysics(false);
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FillStartCoreLocation = CoreLoc;
	FillTargetCoreLocation = Monster->CoreMesh ? Monster->CoreMesh->GetComponentLocation() : SpawnTransform.GetLocation();

	FillBodyRadius = FMath::Max(CoreData().CapsuleRadius, CoreData().CapsuleHalfHeight);
	VisualFillAlpha = GetFillAlpha();

	FillingMonster = Monster;
	Monster->BeginReviveFill(this);
	CoreState = EWaxCoreState::Filling;
	UpdateFill(0.0f);
	BP_OnCoreReviveStarted();
}

void AWaxMonsterCore::CancelFill()
{
	if (FillingMonster)
	{
		FillingMonster->Destroy();
		FillingMonster = nullptr;
	}
	CoreState = EWaxCoreState::Dormant;
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CoreMesh->SetSimulatePhysics(true);
}

void AWaxMonsterCore::UpdateFill(float DeltaTime)
{
	if (!IsValid(FillingMonster))
	{
		FillingMonster = nullptr;
		CancelFill();
		return;
	}
	// 오를 때는 게이지를 그대로 따르고, 맞아서 떨어지면 크기만 부드럽게 따라 줄어듦
	const UWaxMonsterDataAsset& D = CoreData();
	const float Target = GetFillAlpha();
	VisualFillAlpha = Target >= VisualFillAlpha || DeltaTime <= 0.0f ? Target : FMath::FInterpTo(VisualFillAlpha, Target, DeltaTime, D.ReviveVisualShrinkSpeed);
	const FVector CoreLoc = FMath::Lerp(FillStartCoreLocation, FillTargetCoreLocation, FMath::InterpEaseInOut(0.0f, 1.0f, VisualFillAlpha, D.ReviveCoreRiseEaseExp));
	CoreMesh->SetWorldLocation(CoreLoc);
	FillingMonster->SetReviveFill(CoreLoc, VisualFillAlpha, D.ReviveWobbleAmplitude * (1.0f - VisualFillAlpha));
}

void AWaxMonsterCore::FinishRevive()
{
	AWaxMonsterBase* Revived = FillingMonster;
	FillingMonster = nullptr;
	if (IsValid(Revived))
	{
		Revived->FinishReviveFill();
		BP_OnCoreRevived(Revived);
	}
	CoreState = EWaxCoreState::Dead;
	Destroy();
}

void AWaxMonsterCore::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 차오르던 중 코어가 사라지면 반쯤 찬 몬스터도 함께 정리
	if (IsValid(FillingMonster))
	{
		FillingMonster->Destroy();
	}
	FillingMonster = nullptr;
	Super::EndPlay(EndPlayReason);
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
