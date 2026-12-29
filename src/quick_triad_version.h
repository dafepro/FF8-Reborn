#pragma once
// Both renderers ship together. Keep upstream's update_version.h separate
// so merging a new tag cannot silently bump the Quick Triad release.
namespace update_version {
#ifdef GEO_STEAM_DECK
constexpr char channel[]="deck", tag[]="v1.7.8-qt.6";
constexpr unsigned build=1070806;
#else
constexpr char channel[]="windows", tag[]="v1.7.8-qt.6";
constexpr unsigned build=1070806;
#endif
}
