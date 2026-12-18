// 2026.12.18 李奕勋 start
#pragma once

#include "Templates/SharedPointer.h"

class SWidget;

/// @brief 台詞編集用のページを生成する。
/** @return 現在の編集マップに対応する台詞編集ページ。 */
TSharedRef<SWidget> CreateLeeNarrativePanel();

/// @brief 楽曲編集用のページを生成する。
/** @return 現在の編集マップに対応する楽曲編集ページ。 */
TSharedRef<SWidget> CreateLeeMusicPanel();
// 2026.12.18 李奕勋 end
