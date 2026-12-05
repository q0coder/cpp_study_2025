// Copyright Druid Mechanics

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SpecialElim.generated.h"


class UImage;
class UTextBlock;

UCLASS()
class FPS_API USpecialElim : public UUserWidget
{
	GENERATED_BODY()
public:

	//(meta = (BindWidget)在 C++ 中自动绑定蓝图（Widget Blueprint）里同名的 UI 控件
	//一种编译期的安全检查，让你可以在 C++ 代码中直接操控这些 UI 元素，而不需要繁琐地去调用 WidgetTree->FindWidget()。

	//特殊击杀的UI文本
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_ElimMessage;

	//特殊击杀的UI-Image
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Image_ElimType;

	//初始化UMG
	void InitializeWidget(const FString& ElimMessage, UTexture2D* ElimTexture);

	//居中UMG
	UFUNCTION(BlueprintCallable)
	static void CenterWidget(UUserWidget* Widget, float VerticalRatio = 0.f);
};
