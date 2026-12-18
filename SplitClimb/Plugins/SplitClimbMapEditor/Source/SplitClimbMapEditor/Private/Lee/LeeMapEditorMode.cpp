#include "Lee/LeeMapEditorMode.h"
// 2026.12.18 李奕勋 start

#include "Lee/LeeSplitClimbMapEditorModule.h"
#include "Lee/LeeMapEditorTool.h"

#include "EditorViewportClient.h"
#include "InputCoreTypes.h"

/** @brief モジュールから配置パネルと共用するツールを取得する。 */
FLeeMapEditorMode::FLeeMapEditorMode()
	: FEdMode()
{
	Tool = GetLeeSplitClimbMapEditorTool();
}

/** @brief 共有ツールにビューポート操作の開始を通知する。 */
void FLeeMapEditorMode::Enter()
{
	FEdMode::Enter();
	if (Tool.IsValid())
	{
		Tool->OnModeEntered();
	}
}

/** @brief 共有ツールにモード終了を通知して標準の終了処理に戻る。 */
void FLeeMapEditorMode::Exit()
{
	// モード退出時はプレビューと拾取状態を取り消す（パラメータは保持される）
	if (Tool.IsValid())
	{
		Tool->OnModeExited();
	}
	FEdMode::Exit();
}

/** @brief 配置ツールで扱わないクリックを標準の選択処理に渡す。 */
bool FLeeMapEditorMode::HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* InHitProxy, const FViewportClick& InClick)
{
	if (Tool.IsValid() && Tool->HandleViewportClick(InViewportClient, InHitProxy, InClick))
	{
		return true;
	}
	return FEdMode::HandleClick(InViewportClient, InHitProxy, InClick);
}

/** @brief ブロック操作を優先し、配置の開始・終了と取消を振り分ける。 */
bool FLeeMapEditorMode::InputKey(FEditorViewportClient* InViewportClient, FViewport* InViewport, FKey InKey, EInputEvent InEvent)
{
	if (Tool.IsValid() && InViewportClient != nullptr && InViewport != nullptr)
	{
		// 2026.12.10 Lee start
		// 抓握区块の 8 ハンドル伸縮ドラッグを配置レイより優先して処理する
		if (Tool->TryHandleGripBlockViewportInputKey(InViewportClient, InViewport, InKey, InEvent))
		{
			return true;
		}
		// 2026.12.10 Lee end

		if (InKey == EKeys::LeftMouseButton)
		{
			// Alt+左ドラッグはカメラ操作（オービット）なので、その間はツールに割り込まない
			const bool bAltHeld = InViewport->KeyState(EKeys::LeftAlt) || InViewport->KeyState(EKeys::RightAlt);
			if (!bAltHeld)
			{
				if (InEvent == IE_Pressed)
				{
					// 押下：ここで実際のレイ検出（拾取・プレビュー生成・面張り直し）を行う。
					// 5.9 の ProcessClickInViewport は解放時に IE_Released で HandleClick を呼ぶため、
					// HandleClick 経由には依存しない
					Tool->ExecuteViewportPlacementRay(InViewportClient, InViewport, InViewport->GetMouseX(), InViewport->GetMouseY());
					return true;
				}
				if (InEvent == IE_Released)
				{
					// 解放：貼面ドラッグを終了し、解放側 HandleClick の選択処理も併せて遮蔽する
					Tool->HandleMouseButtonRelease(InKey);
					return true;
				}
			}
		}

		if (InKey == EKeys::Escape && InEvent == IE_Pressed && Tool->HandleEscape())
		{
			// Esc でプレビュー・拾取を取り消した場合はイベントを消費し、モードは維持する
			return true;
		}
	}
	return FEdMode::InputKey(InViewportClient, InViewport, InKey, InEvent);
}

/** @brief マウス移動をブロックの調整または配置プレビューに渡す。 */
bool FLeeMapEditorMode::MouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY)
{
	if (Tool.IsValid())
	{
		// 2026.12.10 Lee start
		if (Tool->HandleGripBlockViewportMouseMove(InViewportClient, InViewport, InMouseX, InMouseY))
		{
			return true;
		}
		// 2026.12.10 Lee end
		// 捕獲の有無に関わらず、ドラッグ中は同一コンポーネント面上の滑りを更新する
		return Tool->HandleCapturedMouseMove(InViewportClient, InViewport, InMouseX, InMouseY);
	}
	return FEdMode::MouseMove(InViewportClient, InViewport, InMouseX, InMouseY);
}

/** @brief マウス捕捉中もドラッグ先に応じてプレビューを更新する。 */
bool FLeeMapEditorMode::CapturedMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY)
{
	if (Tool.IsValid())
	{
		// 2026.12.10 Lee start
		if (Tool->HandleGripBlockViewportMouseMove(InViewportClient, InViewport, InMouseX, InMouseY))
		{
			return true;
		}
		// 2026.12.10 Lee end
		return Tool->HandleCapturedMouseMove(InViewportClient, InViewport, InMouseX, InMouseY);
	}
	return false;
}

/** @brief エディタモードのフレーム更新を処理する。 */
void FLeeMapEditorMode::Tick(FEditorViewportClient* InViewportClient, float DeltaTime)
{
	FEdMode::Tick(InViewportClient, DeltaTime);
	// 2026.12.10 Lee start
	// 測量はプレビュー開始・移動・パラメータ変更・参照変更・Undo 時に更新されるため、
	// 毎フレームの無条件な全レベル走査・ソートを停止する。元のコードは消さない
	//if (Tool.IsValid())
	//{
	//	Tool->Tick();
	//}
	// 2026.12.10 Lee end
}

/** @brief 配置候補と測定用の補助図形をワールドに描く。 */
void FLeeMapEditorMode::Render(const FSceneView* InView, FViewport* InViewport, FPrimitiveDrawInterface* PDI)
{
	FEdMode::Render(InView, InViewport, PDI);
	if (Tool.IsValid())
	{
		Tool->Render(InView, PDI);
	}
}

/** @brief 画面座標で表示する配置情報を共有ツールに描画させる。 */
void FLeeMapEditorMode::DrawHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas)
{
	FEdMode::DrawHUD(InViewportClient, InViewport, InView, Canvas);
	if (Tool.IsValid())
	{
		Tool->DrawHUD(InViewportClient, InViewport, InView, Canvas);
	}
}

/** @brief ツールのドラッグと標準のマウス追跡が競合するか判定する。 */
bool FLeeMapEditorMode::DisallowMouseDeltaTracking() const
{
	// プレビュー中・拾取中・区块伸縮ドラッグ中はマーキー選択を抑止し、左ドラッグをツール操作に使う
	// 2026.12.10 Lee start
	//return Tool.IsValid() && Tool->IsEngaged();
	return Tool.IsValid() && (Tool->IsEngaged() || Tool->IsDraggingGripBlockViewport());
	// 2026.12.10 Lee end
}

/** @brief 配置中は標準の変換ギズモを使わない。 */
bool FLeeMapEditorMode::UsesTransformWidget() const
{
	// ギズモは使用しない（数値パネルで操作する）
	return false;
}

/** @brief 指定の変換モードでも独自の配置操作を優先する。 */
bool FLeeMapEditorMode::UsesTransformWidget(UE::Widget::EWidgetMode CheckMode) const
{
	return false;
}
// 2026.12.18 李奕勋 end
