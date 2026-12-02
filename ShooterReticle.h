// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShooterTypes/ShooterTypes.h"
#include "ShooterReticle.generated.h"

class AWeapon;
class UImage;

UCLASS()
class FPS_API UShooterReticle : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	//准星Image
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Image_Reticle;

	//弹药计数Image
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Image_AmmoCounter;

private:

	//当前准星的动态材质实例的弱引用
	TWeakObjectPtr<UMaterialInstanceDynamic> CurrentReticle_DynMatInst;
	//弹药计数的动态材质实例的弱引用
	TWeakObjectPtr<UMaterialInstanceDynamic> CurrentAmmoCounter_DynMatInst;
	//当前准星效果的结构体
	FReticleParams CurrentReticleParams;
	//未瞄准，未开火的初始状态(腰射)的准星大小
	float BaseCornerScaleFactor;
	//腰射的准星开口大小
	float BaseShapeCutFactor;
	//开火准星大小
	float _BaseCornerScaleFactor_RoundFired;
	//开火准星开口大小
	float _BaseShapeCutFactor_RoundFired;
	//瞄准准星大小
	float _BaseCornerScaleFactor_Aiming;
	//瞄准的准星开口大小
	float _BaseShapeCutFactor_Aiming;
	//腰射瞄准到目标的准星大小
	float _BaseCornerScaleFactor_TargetingPlayer;
	//是否开镜
	bool bAiming;
	//是否瞄准到目标
	bool bTargetingPlayer;

	//OnPossessedPawnChanged的委托回调函数
	UFUNCTION()
	void OnPossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void OnWeaponFirstReplicated(AWeapon* Weapon, bool bIsTargetingPlayer);

	UFUNCTION()
	void OnReticleChanged(UMaterialInstanceDynamic* ReticleDynMatInst, const FReticleParams& ReticleParams, bool bCurrentlyTargetingPlayer);

	UFUNCTION()
	void OnAmmoCounterChanged(UMaterialInstanceDynamic* AmmoCounterDynMatInst, int32 RoundsCurrent, int32 RoundsMax);

	UFUNCTION()
	void OnRoundFired(int32 RoundsCurrent, int32 RoundsMax, int32 RoundsInReserve);

	UFUNCTION()
	void OnAimingStatusChanged(bool bIsAiming);

	//瞄准到敌人时，准星变色
	UFUNCTION()
	void OnTargetingPlayerStatusChanged(bool bTargeting);
};
