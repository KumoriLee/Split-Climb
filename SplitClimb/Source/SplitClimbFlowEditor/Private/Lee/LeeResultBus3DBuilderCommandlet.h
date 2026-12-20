// 2026.12.20 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LeeResultBus3DBuilderCommandlet.generated.h"

/** @brief 3D バス返程リザルト用の静的メッシュ・マテリアル・レベル資産を一括生成するコマンドレット。 */
UCLASS()
class ULeeResultBus3DBuilderCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	ULeeResultBus3DBuilderCommandlet();

	/**
	 * @brief /Game/Art/Result3D 配下の全アセットと /Game/Maps/LV_Result_3D_Scene を生成・保存する。
	 * @param Params コマンドライン引数。
	 * @return 成功時は 0、失敗時は 1。
	 */
	virtual int32 Main(const FString& Params) override;
};
// 2026.12.20 李奕勋 end
