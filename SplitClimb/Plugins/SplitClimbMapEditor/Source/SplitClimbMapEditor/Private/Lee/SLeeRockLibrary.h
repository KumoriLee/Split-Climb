// 2026.12.18 李奕勋 start
#pragma once

#include "Templates/SharedPointer.h"

class FLeeMapEditorTool;
class SWidget;

/// @param Tool 配置パネルと共有するツール。
/// @return 岩壁素材の一覧と操作欄。
/** @brief 岩壁素材の一覧と編集操作を持つウィジェットを生成する。 */
TSharedRef<SWidget> MakeLeeRockLibrary(const TSharedRef<FLeeMapEditorTool>& Tool);
// 2026.12.18 李奕勋 end
