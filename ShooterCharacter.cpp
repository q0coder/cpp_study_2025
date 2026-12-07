

#include "Character/ShooterCharacter.h"

#include "EnhancedInputComponent.h"
#include "TimerManager.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/WeaponData.h"
#include "Elimination/EliminationComponent.h"
#include "FPS/FPS.h"
#include "Game/ShooterGameModeBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Health/HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Player/ShooterPlayerController.h"
#include "Weapon/Weapon.h"

AShooterCharacter::AShooterCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCharacterMovement()->MovementState.bCanCrouch = true;

	SpringArm = CreateDefaultSubobject<USpringArmComponent>("SpringArm");
	SpringArm->SetupAttachment(GetRootComponent());

	//bEnableCameraLag核心是牺牲摄像机的即时性换取游戏的氛围感，一般对于FPS游戏来说并不使用

	//一般第三人称的游戏SPringArm长度为200~300之间，第一人称游戏为0
	SpringArm->TargetArmLength = 0.f;
	//弹簧臂的位置滞后，开启后相机的位置不会瞬间紧贴目标，而是会像被弹簧拖着一样，平滑、略带延迟地跟上去。
	//bEnableCameraLag只涉及位置滞后，旋转滞后使用bEnableCameraRotationLag
	SpringArm->bEnableCameraLag = true;
	//与bEnableCameraLag相关的参数CameraLagSpeed控制相机“追上”目标的速度。值越小(5~10)，延迟感越强；值越大(15~20)，跟随越紧，引擎提供的默认值为10
	//CameraLagMaxDistance限制相机最多可以“落后”目标多远，防止在高速移动（如冲刺、载具）时，相机被甩得太远,默认为500，一般可直接保持默认
	SpringArm->CameraLagSpeed = 15.f;

	SpringArm->bUsePawnControlRotation = true;


	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>("FirstPersonCamera");
	FirstPersonCamera->SetupAttachment(SpringArm);
	FirstPersonCamera->bUsePawnControlRotation = false;

	Mesh1P = CreateDefaultSubobject<USkeletalMeshComponent>("Mesh1P");

	Mesh1P->SetupAttachment(FirstPersonCamera);

	//bOnlyOwnerSee常见的FPS游戏的做法，设置第一人称模型为仅该组件的Actor所有者可见为true，默认为false
	Mesh1P->bOnlyOwnerSee = true;

	//bOwnerNoSee，设置该组件的Actor所有者不可见，其他角色可见为false，默认值为false
	Mesh1P->bOwnerNoSee = false;

	//关闭网格体的动态阴影，防止其他玩家看到一个只有手臂没有身体的玩家模型影子，默认为true
	Mesh1P->bCastDynamicShadow = false;

	//关闭接收延迟贴花，默认为true，防止玩家的第一人称模型接收到弹孔，血迹等贴花（一般由第三人称网格体与场景接收），同时能够提升性能
	Mesh1P->bReceivesDecals = false;

	//将玩家的第一人称网格体设置仅屏幕渲染（出现在屏幕上）时更新动画与骨骼姿势（由于对于第一人称网格体而言，它几乎不会脱离玩家屏幕，所以这里对于本地玩家收益不大）
	//但是对于其他玩家而言，由于其他玩家对于Mesh1P不可见，这种设置可以让其他玩家不会因一个完全不可见的网格体产生性能损耗
	//会与Cast Shadow = false发生引擎层面的冲突，与模块化角色不兼容，对于不可见的对象其Montage不会播放，其Montage中的Notify同样不会生效
	Mesh1P->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	//大多数ActorComponent的TickGroup默认都是TG_PrePhysics，将Tick移动到物理模拟之前
	Mesh1P->PrimaryComponentTick.TickGroup = TG_PrePhysics;

	GetMesh()->bOnlyOwnerSee = false;
	GetMesh()->bOwnerNoSee = true;
	GetMesh()->bReceivesDecals = false;

	Combat = CreateDefaultSubobject<UCombatComponent>("Combat");
	//SetIsReplicated 是专门为 ActorComponent（组件）设计的复制开关，用来告诉引擎：“请把这个组件纳入其所属 Actor 的网络复制流程中”。对于 Actor 本身，你需要直接设置其 bReplicates 属性。
	//对于ActorComponent，其网络复制依赖于其Actor，如果其Actor没有在构造函数中设置bReplicates=true，那么就算ActorComponent正确设置了网络复制，也不会起作用
	//SetIsReplicated 的底层逻辑非常直接：它本质上只是将组件添加到其所属 Actor 的 ReplicatedComponents 列表中。
	//对于通过CreateDefaultSubobject创建的静态组件，官方推荐的做法应该是在其ActorComponent的构造函数中设置 SetIsReplicatedByDefault(true)
	//对于动态组件（在运行时通过 NewObject 创建的组件）才使用SetIsReplicated(true)
	Combat->SetIsReplicated(true);

	//UEliminationComponent自定义处理击杀处理的组件
	Elimination = CreateDefaultSubobject<UEliminationComponent>("Elimination");
	Elimination->SetIsReplicated(false);

	//UHealthComponent自定义处理生命值的组件
	Health = CreateDefaultSubobject<UHealthComponent>("Health");
	Health->SetIsReplicated(true);

	DefaultFieldOfView = 90.0f;
	TurningStatus = ETurningInPlace::NotTurning;
	bWeaponFirstReplicated = false;
	RespawnTime = 3.f;
}

void AShooterCharacter::BeginPlay()
{
	Super::BeginPlay();

	Health->OnDeathStarted.AddDynamic(this, &ThisClass::OnDeathStarted);
	//SetFieldOfView-UCameraComponent的虚成员函数，用于设置摄像机的FOV（视野范围）
	FirstPersonCamera->SetFieldOfView(DefaultFieldOfView);
	//GetBaseAimRotation 是 APawn 类的一个核心函数，用于获取 Pawn 的瞄准旋转。它返回一个 FRotator，代表了 Pawn “看向”的方向，但这个“看”的定义会根据控制者的不同而变化。
	//对于 AI 控制的 Pawn：默认返回 Pawn 自身的 ActorRotation。AI 的“瞄准”就是其身体朝向。
	//对于人类玩家控制的 Pawn：默认返回玩家 摄像机的旋转（Control Rotation），也就是准星指向的方向。这意味着角色的身体可能朝向一方，但瞄准方向可以是完全不同的另一方。
	StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);

	if (AShooterPlayerController* PC = Cast<AShooterPlayerController>(GetController()); IsValid(PC))
	{
		PC->bPawnAlive = true;
	}

	if (HasAuthority())
	{
		Combat->OnRoundReported.AddDynamic(Elimination, &UEliminationComponent::OnRoundReported);
	}
}

// 一个 Actor 的销毁分为逻辑移除和内存回收两个阶段，BeginDestroy 处于第二阶段的开端：
//
// 逻辑移除阶段（立即发生）
// 你调用 Destroy() 后，引擎会立即执行 EndPlay、将 Actor 从关卡中移除、并标记为“待销毁（PendingKill）”。此时对象仍在内存中，但已不可再被正常访问。
//
// 等待 GC（时间不确定）
// Actor 会以“待销毁”状态停留一段时间。它需要等待下一次垃圾回收周期运行，并且确认没有任何强引用（如 UPROPERTY 指针）再指向它，才会进入回收流程。
//
// 内存回收阶段（GC 触发）
// 当 GC 的“清除（Sweep）”阶段处理到该对象时，便会调用 BeginDestroy()。论坛上的官方人员也确认：BeginDestroy 仅在对象即将被垃圾回收时才会被调用，这可能发生在 Actor 从关卡中移除后的较晚时间。
void AShooterCharacter::BeginDestroy()
{
	Super::BeginDestroy();

	if (IsValid(Combat))
	{
		Combat->DestroyInventory();
	}
}

//GetFixedAimRotation 把远程客户端上 Pawn 的“压缩存储 Pitch”（范围 [0, 360)）映射回本地控制时使用的标准 Pitch 范围（[-90, 90]），保证无论本地还是远程，同一个瞄准角度算出来的值一致。
FRotator AShooterCharacter::GetFixedAimRotation() const
{
	//本地控制的AnimRotation来源于PlayerController的Rotation.Pitch，范围([-90, 90]（标准）), // 远程客户端：从 RemoteViewPitch（uint8 压缩）反解，范围([0, 360))
	//RemoteViewPitch 是 APawn 上一个专门用于网络同步“远程玩家视角俯仰角（Pitch）”的、经过压缩的 uint8 复制属性。它的存在，是为了在有限的网络带宽下，让服务器和其他客户端知道你正在往哪个方向看。
	//之所以需要对Pitch进行压缩，核心是为了节省带宽，在FPS游戏中Pitch的变化极为频繁，如果使用FRotator（12字节）进行网络传输会极其占用带宽，所以引擎的设计是将其压缩到一个字节即[0, 256)
	//所以远程客户端看到的同一个“往下看 30 度”： 本地控制：Pitch = -30 远程客户端：Pitch = 330,如果不修正，所有依赖 Pitch 的逻辑（动画 AimOffset、身体/武器朝向、远程表现）在本地和远程会表现不一致。
	FRotator AimRotation = GetBaseAimRotation();
	if (AimRotation.Pitch > 90.f && !IsLocallyControlled())
	{

		const FVector2D InRange(270.f, 360.f);
		const FVector2D OutRange(-90.f, 0.f);
		//把值从一个区间线性映射到另一个区间，并把输入钳制在输入区间内,如这里将输入值值钳制在InRange（270~360）之间，将输出结果映射到（-90~0）之间，参数三位需要映射的值，如果值不在InRange内，如（180会变为270,400会变为360）
		AimRotation.Pitch = FMath::GetMappedRangeValueClamped(InRange, OutRange, AimRotation.Pitch);
	}

	return AimRotation;
}

bool AShooterCharacter::HasCurrentWeapon() const
{
	return IsValid(Combat) && Combat->CurrentWeapon != nullptr;
}

void AShooterCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CalculateTurnInPlaceParameters(DeltaTime);
	CalculateFABRIKSocketTransform();
}

void AShooterCharacter::CalculateTurnInPlaceParameters(float DeltaTime)
{
	//GetVelocity获取当前的速度向量
	FVector Velocity = GetVelocity();
	Velocity.Z = 0.f;
	float Speed = Velocity.Size();
	//GetCharacterMovement()->IsFalling() = MovementMode == MOVE_Falling，表示角色处于“空中”状态（跳跃上升、顶点、下落、走下边缘都算），不是“正在下落”的意思
	//它返回 CharacterMovementComponent 当前的 MovementMode 是否为 MOVE_Falling
	//对于玩家的MovementMode需要通过手动或有引擎调用SetMovementMode设置，这里只是检查（如，这里我们在跳跃IA的处理中调用了引擎的Jump函数，这就会导致引擎调用SetMovementMode）
	//移动模式 (EMovementMode)	对应的物理处理函数	状态说明
	// MOVE_Walking	PhysWalking()	在地面上行走/跑步/蹲伏
	// MOVE_Falling	PhysFalling()	在空中下落或跳跃
	// MOVE_Swimming	PhysSwimming()	在水中游泳
	// MOVE_Flying	PhysFlying()	飞行（不受重力）
	// MOVE_Custom	PhysCustom()	自定义模式（如攀爬）
	// MOVE_NavWalking	PhysNavWalking()	在导航网格上行走（主要用于AI）
	bool bIsInAir = GetCharacterMovement()->IsFalling();

	if (Speed == 0.f && !bIsInAir)
	{
		FRotator CurrentAimRotation(0.f, GetBaseAimRotation().Yaw, 0.f);
		//UKismetMathLibrary::NormalizedDeltaRotator 是一个用于计算两个 FRotator 之间最短旋转差值的函数。
		//它的核心价值在于解决角度环绕（wrap-around）问题，确保结果始终落在 [-180°, 180°] 的范围内，避免因直接相减而产生的数值突变（例如从 350° 直接减到 10°，结果会是 340°，而非期望的 -20°）。
		FRotator DeltaAimRotation = UKismetMathLibrary::NormalizedDeltaRotator(CurrentAimRotation, StartingAimRotation);
		AO_Yaw = DeltaAimRotation.Yaw;

		if (TurningStatus == ETurningInPlace::NotTurning)
		{
			InterpAO_Yaw = AO_Yaw;
		}

		TurnInPlace(DeltaTime);
	}

	if (Speed > 0.f || bIsInAir)
	{
		StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
		AO_Yaw = 0.f;

		FRotator AimRotation = GetBaseAimRotation();
		FRotator MovementRotation = UKismetMathLibrary::MakeRotFromX(GetVelocity());
		MovementOffsetYaw = UKismetMathLibrary::NormalizedDeltaRotator(MovementRotation, AimRotation).Yaw;
		TurningStatus = ETurningInPlace::NotTurning;
	}

	AO_Yaw *= -1.f;
}

void AShooterCharacter::TurnInPlace(float DeltaTime)
{
	if (AO_Yaw > 90.f)
	{
		TurningStatus = ETurningInPlace::Right;
	}
	else if (AO_Yaw < -90.f)
	{
		TurningStatus = ETurningInPlace::Left;
	}
	if (TurningStatus != ETurningInPlace::NotTurning)
	{
		//插值并不是异步，插值完成依赖于我们在每一帧进行调用，并记录每帧变化后的值，将该值作为新的起点
		InterpAO_Yaw = FMath::FInterpTo(InterpAO_Yaw, 0.f, DeltaTime, 4.0f);
		AO_Yaw = InterpAO_Yaw;
		if (FMath::Abs(AO_Yaw) < 5.f)
		{
			TurningStatus = ETurningInPlace::NotTurning;
			StartingAimRotation = FRotator(0.f, GetBaseAimRotation().Yaw, 0.f);
		}
	}
}

void AShooterCharacter::CalculateFABRIKSocketTransform()
{
	if (IsValid(Combat) && IsValid(Combat->CurrentWeapon) && IsValid(Combat->CurrentWeapon->GetMesh3P()))
	{
// 		ERelativeTransformSpace 枚举的完整定义
// 该枚举定义在 SceneComponent.h 中，包含以下四个值：
//
// 枚举值	数值	含义
// RTS_World	0	世界空间：相对于整个游戏世界的绝对坐标。
// RTS_Actor	1	Actor空间：相对于该组件所属 Actor 的根组件坐标。
// RTS_Component	2	组件空间：相对于该组件自身的局部坐标。
// RTS_ParentBoneSpace	3	父骨骼空间：相对于其父骨骼的坐标（常用于骨骼插槽）。
		FABRIK_SocketTransform = Combat->CurrentWeapon->GetMesh3P()->GetSocketTransform("FABRIK_Socket", RTS_World);

		FVector OutLocation;
		FRotator OutRotation;
		GetMesh()->TransformToBoneSpace(
			"hand_r",
			FABRIK_SocketTransform.GetLocation(),
			FABRIK_SocketTransform.GetRotation().Rotator(),
			OutLocation,
			OutRotation);
		FABRIK_SocketTransform.SetLocation(OutLocation);
		FABRIK_SocketTransform.SetRotation(OutRotation.Quaternion());
	}
}


//一般Pawn中的SetupPlayerInputComponent绑定的是本地玩家自身的输入，而PlayerController绑定的是全局的输入（暂停菜单、计分板、控制台、全局UI快捷键）
//SetupPlayerInputComponent在 Pawn 被 PlayerController 占有 (Possession) 时调用
void AShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* ShooterInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);

	ShooterInputComponent->BindAction(CycleWeaponAction, ETriggerEvent::Started, this, &ThisClass::Input_CycleWeapon);
	ShooterInputComponent->BindAction(FireWeaponAction, ETriggerEvent::Started, this, &ThisClass::Input_FireWeapon_Pressed);
	ShooterInputComponent->BindAction(FireWeaponAction, ETriggerEvent::Completed, this, &ThisClass::Input_FireWeapon_Released);
	ShooterInputComponent->BindAction(AimWeaponAction, ETriggerEvent::Started, this, &ThisClass::Input_Aim_Pressed);
	ShooterInputComponent->BindAction(AimWeaponAction, ETriggerEvent::Completed, this, &ThisClass::Input_Aim_Released);
	ShooterInputComponent->BindAction(ReloadWeaponAction, ETriggerEvent::Started, this, &ThisClass::Input_ReloadWeapon);
}

void AShooterCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (IsValid(Combat))
	{
		Combat->SpawnInventory();
	}

	if (AShooterPlayerController* PC = Cast<AShooterPlayerController>(GetController()); IsValid(PC))
	{
		PC->bPawnAlive = true;
	}
}

void AShooterCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	if (IsValid(Combat))
	{
		Combat->InitializeWeaponWidgets();
	}

	if (AShooterPlayerController* PC = Cast<AShooterPlayerController>(GetController()); IsValid(PC))
	{
		PC->bPawnAlive = true;
	}
}

FName AShooterCharacter::GetWeaponAttachPoint_Implementation(const FGameplayTag& WeaponType) const
{
	checkf(Combat->WeaponData, TEXT("No Weapon Data Asset"));
	return Combat->WeaponData->GripPoints.FindChecked(WeaponType);
}

USkeletalMeshComponent* AShooterCharacter::GetMesh1P_Implementation() const
{
	return Mesh1P;
}

USkeletalMeshComponent* AShooterCharacter::GetMesh3P_Implementation() const
{
	return GetMesh();
}

void AShooterCharacter::WeaponReplicated_Implementation()
{
	if (!bWeaponFirstReplicated)
	{
		bWeaponFirstReplicated = true;
		OnWeaponFirstReplicated.Broadcast(Combat->CurrentWeapon, Combat->bHitPlayer);
	}
}

AWeapon* AShooterCharacter::GetCurrentWeapon_Implementation()
{
	return Combat->CurrentWeapon;
}

int32 AShooterCharacter::GetReserveAmmo_Implementation() const
{
	return Combat->CurrentReserveAmmo;
}

void AShooterCharacter::Notify_CycleWeapon_Implementation()
{
	Combat->Notify_CycleWeapon();
}

void AShooterCharacter::Notify_ReloadWeapon_Implementation()
{
	Combat->Notify_ReloadWeapon();
}

void AShooterCharacter::AddAmmo_Implementation(const FGameplayTag& WeaponType, int32 AmmoAmount)
{
	if (HasAuthority() && IsValid(Combat))
	{
		Combat->AddAmmo(WeaponType, AmmoAmount);
	}
}

bool AShooterCharacter::DoDamage_Implementation(float DamageAmount, AActor* DamageInstigator)
{
	if (!IsValid(Health)) return false;

	if (Health->ChangeHealthByAmount(-DamageAmount, DamageInstigator))
	{
		return true; // ChangeHealthByAmount returns true if lethal
	}

	const int32 MontageSelection = FMath::RandRange(0, HitReacts.Num() - 1);
	Multicast_HitReact(MontageSelection);

	return false;
}

void AShooterCharacter::Multicast_HitReact_Implementation(int32 MontageIndex)
{
	if (GetNetMode() != NM_DedicatedServer && !IsLocallyControlled())
	{
		if (HitReacts.IsValidIndex(MontageIndex))
		{
			GetMesh()->GetAnimInstance()->Montage_Play(HitReacts[MontageIndex]);
		}
	}
}

void AShooterCharacter::OnDeathStarted()
{
	if (HasAuthority())
	{
		//对于大型项目而言，回合结束时，武器并不会直接销毁而是在玩家销毁之后归还对象池
		//对于玩家存在两种设计，一是玩家死亡后立即进行销毁，二是玩家死亡之后保留为一个布娃娃，等到当前回合结束后再进行集中销毁
		Combat->DestroyInventory();
		//SetTimer默认只执行一次，除非显示的设置为循环
		GetWorld()->GetTimerManager().SetTimer(DeathTimer, this, &ThisClass::DeathTimerFinished, RespawnTime);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		DeathEffects();
		if (AShooterPlayerController* PC = Cast<AShooterPlayerController>(GetController()); IsValid(PC))
		{
			//DisableInput 是 AActor 上的一个虚函数，用于将一个 Actor（通常是 Pawn）从某个 PlayerController 的输入处理栈中移除，从而完全停止接收该控制器派发的输入事件。它与 EnableInput 成对使用，是“彻底关闭/打开一个 Actor 的输入接收”的开关。
			DisableInput(PC);
			if (PC->IsLocalController())
			{
				PC->bPawnAlive = false;
			}
		}
	}
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(FPSTraceChannels::ECC_Weapon, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(FPSTraceChannels::ECC_Weapon, ECR_Ignore);
}

void AShooterCharacter::DeathTimerFinished()
{
	AShooterGameModeBase* GM = Cast<AShooterGameModeBase>(UGameplayStatics::GetGameMode(this));
	if (IsValid(GM))
	{
		GM->RequestRespawn(this, GetController());
	}
}

void AShooterCharacter::Input_CycleWeapon()
{
	Combat->Initiate_CycleWeapon();
}

void AShooterCharacter::Input_ReloadWeapon()
{
	Combat->Initiate_ReloadWeapon();
}

void AShooterCharacter::Input_FireWeapon_Pressed()
{
	Combat->Initiate_FireWeapon_Pressed();
}

void AShooterCharacter::Input_FireWeapon_Released()
{
	Combat->Initiate_FireWeapon_Released();
}

void AShooterCharacter::Input_Aim_Pressed()
{
	Combat->Initiate_Aim_Pressed();
	OnAim(true);
}

void AShooterCharacter::Input_Aim_Released()
{
	Combat->Initiate_Aim_Released();
	OnAim(false);
}
