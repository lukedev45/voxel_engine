#pragma once
#include <filesystem>
#include <string>

// Set by CMake to the absolute path of the repository's assets/ folder.
#ifndef ASSET_DIR
#define ASSET_DIR "assets/"
#endif

// Resolve a path inside assets/. Uses the location baked in at build time, and
// falls back to ./assets/ if the repository has been moved since building.
inline std::string assetPath(const std::string& relative) {
    std::filesystem::path baked = std::filesystem::path(ASSET_DIR) / relative;
    if (std::filesystem::exists(baked))
        return baked.string();
    return (std::filesystem::path("assets") / relative).string();
}
