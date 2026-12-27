#pragma once

#include "2d/CCLabel.h"

// Rasterize system fonts above the logical layout size so thin strokes survive
// texture filtering (especially on tilted cards and high-DPI windows).
inline cocos2d::Label* createSharpLabel(const std::string& text, const char* font,
        float size, const cocos2d::Size& bounds, cocos2d::TextHAlignment horizontal,
        cocos2d::TextVAlignment vertical) {
    constexpr float samples = 2.f;
    auto* label = cocos2d::Label::createWithSystemFont(text, font, size * samples,
        cocos2d::Size(bounds.width * samples, bounds.height * samples), horizontal, vertical);
    label->setScale(1.f / samples);
    return label;
}
