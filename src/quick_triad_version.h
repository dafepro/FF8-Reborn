#pragma once
// Both renderers ship together. Keep upstream's update_version.h separate
// so merging a new tag cannot silently bump the Quick Triad release.
namespace update_version {
#ifdef GEO_STEAM_DECK
constexpr char channel[]="deck", tag[]="v1.7.6-qt.10";
constexpr unsigned build=1070610;
#else
constexpr char channel[]="windows", tag[]="v1.7.6-qt.10";
constexpr unsigned build=1070610;
#endif
}
