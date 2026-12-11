// Loads the Magical Counter sprites from the embedded PNG data, so they do
// not depend on the mod package including the resources folder.
#pragma once

#include <Geode/Geode.hpp>

#include <map>
#include <string>
#include <vector>

#include "embedded_assets.hpp"

namespace magical {

namespace detail {

inline std::vector<unsigned char> base64Decode(const char* in) {
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<unsigned char> out;
    int val = 0, bits = -8;
    for (const char* p = in; *p; ++p) {
        if (*p == '=') break;
        auto pos = chars.find(*p);
        if (pos == std::string::npos) continue;
        val = (val << 6) | static_cast<int>(pos);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<unsigned char>((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

inline cocos2d::CCTexture2D* textureFor(const char* name) {
    static std::map<std::string, cocos2d::CCTexture2D*> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;

    for (auto const& asset : embedded::kAssets) {
        if (std::string(asset.first) != name) continue;
        auto data = base64Decode(asset.second);
        cocos2d::CCImage image;
        if (!image.initWithImageData(data.data(), static_cast<int>(data.size()))) return nullptr;
        auto texture = new cocos2d::CCTexture2D();
        if (!texture->initWithImage(&image)) {
            delete texture;
            return nullptr;
        }
        cache[name] = texture;
        return texture;
    }
    return nullptr;
}

} // namespace detail

// Sprite for an embedded asset. Returns an empty sprite if the name is unknown.
inline cocos2d::CCSprite* magicalSprite(const char* name) {
    if (auto texture = detail::textureFor(name)) {
        return cocos2d::CCSprite::createWithTexture(texture);
    }
    return cocos2d::CCSprite::create();
}

} // namespace magical
