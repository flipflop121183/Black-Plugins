#pragma once
// Rendered hardware assets (see blk73/assets/render/render_assets.py).
#include <BLK73Assets.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace blk73::ui::assets {

// A vertical film-strip of square frames; frame k shows the control turned to
//   startDeg + (endDeg - startDeg) * k / (frames - 1), clockwise from 12 o'clock.
// Must match STRIPS in render_assets.py.
struct Strip {
    const char* resource;
    int frames;
    float startDeg, endDeg;
};

inline constexpr Strip gainRed { "gain_red_png", 11, -150.0f, 150.0f };
inline constexpr Strip ring5   { "ring_5_png", 5, -60.0f, 60.0f };
inline constexpr Strip ring7   { "ring_7_png", 7, -90.0f, 90.0f };
inline constexpr Strip cap     { "cap_png", 129, -150.0f, 150.0f };
inline constexpr Strip trim    { "trim_png", 129, -150.0f, 150.0f };

inline constexpr const char* lamp  = "lamp_png";   // 2 frames (off, on), 96 x 64 each
inline constexpr const char* plate = "plate_png";  // whole faceplate at 2x the base size

// Loads (once) and returns an embedded image; invalid if the name is unknown.
inline juce::Image load(const char* resource)
{
    const auto key = juce::String("blk73/") + resource;
    if (auto cached = juce::ImageCache::getFromHashCode(key.hashCode64()); cached.isValid())
        return cached;
    int size = 0;
    const char* data = BLK73Assets::getNamedResource(resource, size);
    if (data == nullptr) return {};
    auto img = juce::ImageFileFormat::loadFrom(data, (size_t) size);
    juce::ImageCache::addImageToCache(img, key.hashCode64());
    return img;
}

// Angle (radians, clockwise from 12 o'clock) of a strip's frame.
inline float frameAngle(const Strip& s, int frame)
{
    const float t = s.frames > 1 ? (float) frame / (float) (s.frames - 1) : 0.0f;
    return juce::degreesToRadians(s.startDeg + (s.endDeg - s.startDeg) * t);
}

} // namespace blk73::ui::assets
