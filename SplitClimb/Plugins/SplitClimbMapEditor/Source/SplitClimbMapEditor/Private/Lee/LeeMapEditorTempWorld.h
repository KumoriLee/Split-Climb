#pragma once
// 2026.12.18 李奕勋 start

#include "CoreMinimal.h"

/**
 * @brief 分離された一時ワールドのスコープガード。
 *
 *        プレビューや計測のために BP インスタンスを一時的に生成して実寸法を取得する
 *        などの目的で使用し、永続レベルには一切のオブジェクトを残さない。
 *        生成されたワールドは RF_Transient で保存対象にならない。
 */
class FLeeMapEditorTempWorldScope
{
public:
	/** @brief 一時ワールド（EditorPreview）を生成する。 */
	FLeeMapEditorTempWorldScope();

	/** @brief 一時ワールドをエンジンから切り離して破棄する。 */
	~FLeeMapEditorTempWorldScope();

	/** @brief 所有する一時ワールドを二重に破棄しないようコピーを禁止する。 */
	FLeeMapEditorTempWorldScope(const FLeeMapEditorTempWorldScope&) = delete;
	/** @brief 一時ワールドの所有権が重複しないよう代入を禁止する。 */
	FLeeMapEditorTempWorldScope& operator=(const FLeeMapEditorTempWorldScope&) = delete;

	/// @return 生成した一時ワールド。失敗時は nullptr。
	/** @brief 生成した一時ワールドを返す（失敗時は nullptr）。 */
	UWorld* GetWorld() const { return World; }

private:
	/** @brief 保持する一時ワールド。 */
	UWorld* World = nullptr;
};
// 2026.12.18 李奕勋 end
