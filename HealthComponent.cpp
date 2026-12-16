


#include "Health/HealthComponent.h"
#include "Net/UnrealNetwork.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bCanEverTick = false;
	DeathState = EDeathState::NotDead;
	SetIsReplicatedByDefault(true);
	Health = 100.f;
	MaxHealth = 100.f;
}

void UHealthComponent::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	//DOREPLIFETIME 和 DOREPLIFETIME_CONDITION 的核心区别在于控制精度。前者是基础的“无条件复制”宏，而后者是它的增强版，允许你为属性复制添加精细的条件，从而优化网络带宽和性能。
	//DOREPLIFETIME 本质上是 DOREPLIFETIME_CONDITION 的一个便捷写法，等同于将条件设置为 COND_None（无额外条件）。
	//DOREPLIFETIME_CONDITION第三个参数是条件枚举，这里COND_OwnerOnly：属性仅发送给该 Actor 的拥有者（Owner）
	DOREPLIFETIME(UHealthComponent, DeathState);
	DOREPLIFETIME_CONDITION(UHealthComponent, Health, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UHealthComponent, MaxHealth, COND_OwnerOnly);
}

float UHealthComponent::GetHealthNormalized() const
{
	return (MaxHealth > 0.f) ? (Health / MaxHealth) : 0.f;
}

bool UHealthComponent::ChangeHealthByAmount(float Amount, AActor* Instigator)
{
	float OldValue = Health;
	Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
	OnHealthChanged.Broadcast(this, OldValue, Health, Instigator);

	if (Health <= 0.f)
	{
		StartDeath();
		return true;
	}

	return false;
}

void UHealthComponent::StartDeath()
{
	if (DeathState != EDeathState::NotDead)
	{
		return;
	}

	DeathState = EDeathState::DeathStarted;
	OnDeathStarted.Broadcast();
	//进行了完整的网络复制的设置看之后，如果没有启用Push Model（推送模型），那么引擎默认会每帧进行一次检测（将上一次检测的数据与本次对比，检测是否出现脏数据）
	//每帧检测并不代表每帧并不代表每帧同步或发送，虽然检测很频繁，但真正向客户端发送数据的频率，受Actor的NetUpdateFrequency（每秒最大尝试更新次数）和MinNetUpdateFrequency（最小更新频率）控制
	//ForceNetUpdate()的作用是让Actor强制进行检测并发送
	GetOwner()->ForceNetUpdate();
}

void UHealthComponent::ChangeMaxHealthByAmount(float Amount, AActor* Instigator)
{
	float OldValue = MaxHealth;
	MaxHealth += Amount;
	OnMaxHealthChanged.Broadcast(this, OldValue, MaxHealth, Instigator);
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

}

void UHealthComponent::OnRep_DeathState(EDeathState OldDeathState)
{
	if (DeathState == EDeathState::DeathStarted)
	{
		OnDeathStarted.Broadcast();
	}
}

void UHealthComponent::OnRep_Health(float OldValue)
{
	OnHealthChanged.Broadcast(this, OldValue, Health, nullptr);
}

void UHealthComponent::OnRep_MaxHealth(float OldValue)
{
	OnMaxHealthChanged.Broadcast(this, OldValue, MaxHealth, nullptr);
}

