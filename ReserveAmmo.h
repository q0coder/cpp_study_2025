
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ReserveAmmo.generated.h"

class AWeapon;
class UTextBlock;
class UImage;

UCLASS()
class FPS_API UReserveAmmo : public UUserWidget
{
	GENERATED_BODY()
public:

	virtual void NativeOnInitialized() override;

	//Weapon Icon UI
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Image_WeaponIcon;

	//Ammo UI
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_Ammo;

private:

	//OnPossessedPawnChanged委托的回调函数，在玩家重生时（Pawn发生变化时），移除旧Pawn上绑定的委托回调函数，为新Pawn添加委托回调函数
	UFUNCTION()
	void OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	//当前备弹UI变化，参数1为备弹数量，参数2的当前主弹夹剩余弹药数量
	UFUNCTION()
	void OnCurrentReserveAmmoChanged(int32 RoundsInReserve, int32 RoundsInWeapon, UMaterialInterface* WeaponIconMaterial);

	//开火更新弹药Text UI
	UFUNCTION()
	void OnRoundFired(int32 RoundsCurrent, int32 RoundsMax, int32 RoundsInReserve);

	//Weapon第一次被从服务端同步到客户端，进行初始化
	UFUNCTION()
	void OnWeaponFirstReplicated(AWeapon* Weapon, bool bTargetingPlayer);
};
