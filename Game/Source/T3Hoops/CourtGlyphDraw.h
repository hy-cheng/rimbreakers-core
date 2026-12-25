#pragma once
#include "CanvasItem.h"

// The cooked canvas font need not include geometric shapes or dingbats.
// Reserve their advance in the text run and draw them at the same scale.
struct FCourtPromptItem : FCanvasTextItem
{
    using FCanvasTextItem::FCanvasTextItem;
    using FCanvasTextItem::GetTextSize;
    void Paint(class UCanvas* Canvas);
};
