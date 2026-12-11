// Copyright Druid Mechanics


#include "Game/ShooterGameModeBase.h"

#include "GameFramework/Character.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"

void AShooterGameModeBase::RequestRespawn(ACharacter* Character, AController* Controller)
{
	if (!IsValid(Character) || !IsValid(Controller)) return;

	//Reset APawn的成员函数，一般用于在销毁Apawn前进行销毁前清理的函数，用于清理APawn的可能的残留数据属性
	Character->Reset();
	Character->Destroy();

	TArray<AActor*> PlayerStarts;
	//APlayerStart 是 UE 中用于定义玩家（Pawn）出生位置和朝向的基础标记 Actor。它在关卡中是一个可视化的“锚点”，本身不含复杂逻辑，其核心价值在于为 GameMode 的出生点选择算法提供候选位置和筛选条件。
	UGameplayStatics::GetAllActorsOfClass(this, APlayerStart::StaticClass(), PlayerStarts);
	ensure(PlayerStarts.Num() > 0);
	int32 Selection = FMath::RandRange(0, PlayerStarts.Num() - 1);

	//GameModeBase的一个成员函数，尝试在指定的 StartSpot（通常是一个 APlayerStart）位置，为 NewPlayer 控制器生成一个新的 Pawn。
	RestartPlayerAtPlayerStart(Controller, PlayerStarts[Selection]);
}
