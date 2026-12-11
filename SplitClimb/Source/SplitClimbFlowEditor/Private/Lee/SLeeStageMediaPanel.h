#pragma once

#include "Templates/SharedPointer.h"

class SWidget;

/** @return 現在の編集マップに対応する台詞編集ページ。 */
TSharedRef<SWidget> CreateLeeNarrativePanel();

/** @return 現在の編集マップに対応する楽曲編集ページ。 */
TSharedRef<SWidget> CreateLeeMusicPanel();
