#pragma once
#include "d67_panel.hpp"
namespace lab {
// One optical identity for every reader menu, and one per indexed chapter
// while reading. Unindexed books use a single reading identity. Existing
// D67 safety, mode, baseline and explicit-full checks remain authoritative.
inline D67View ebookOpticalView(uint8_t page,bool reading,uint32_t chapterTag){
 return {D67ViewScope::App,page,uint8_t(reading?1:0),D67ViewFamily::None,reading?chapterTag:0u};
}
}
