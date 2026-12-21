#pragma once

#include "GuiModel.h"

#include <cstdint>
#include <vector>

// Visage owns the child window and uploads a native-resolution RGBA8 frame.
// Skia paints logical layout coordinates at the current display scale.
// Hit testing uses the same layout in logical coordinates.
class PrismRenderer
{
public:
    PrismRenderer();
    ~PrismRenderer();

    PrismRenderer (const PrismRenderer&) = delete;
    PrismRenderer& operator= (const PrismRenderer&) = delete;

    bool available() const;
    void composite (const GuiSnapshot& snapshot, float dpiScale, float pitch, int width, int height, std::vector<std::uint8_t>& rgba);
    FacePick pick (const GuiSnapshot& snapshot, float yaw, float pitch, int width, int height, float screenX, float screenY) const;
    bool faceLocal (float yaw, float pitch, int width, int height, int face, float screenX, float screenY, float& localX, float& localY) const;

private:
    GuiSnapshot cached {};
    std::vector<float> precision, color;
};
