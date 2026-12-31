#pragma once
namespace watch_original {
inline bool& enabled(){static bool value=false;return value;}
}
