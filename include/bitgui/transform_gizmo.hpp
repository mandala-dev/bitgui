#pragma once
#include "canvas.hpp"
#include <array>
#include <optional>

namespace bitgui {
// Projected local unit axes in bottom-left canvas coordinates, at a common screen scale.
struct GizmoPoint {
    float x = 0, y = 0;
};
struct GizmoHandle {
    char mode, axis;
    GizmoPoint direction; // Positive travel direction at the picked handle.
    GizmoPoint pivot, u, v;
    float rotationStep(GizmoPoint from, GizmoPoint to) const;
    float pixelsPerUnit; // Per radian for rotation, per unit scale change for scale.
};
class TransformGizmo {
  public:
    TransformGizmo(GizmoPoint pivot, std::array<GizmoPoint, 3> axes, std::array<bool, 3> enabled);
    // Pass the hovered or captured handle for highlighting and its tooltip.
    void draw(Canvas &canvas, float bottom = 0, char mode = 0, char axis = 0) const;
    // Logical canvas units, independent of framebuffer density.
    static constexpr float pointerRadius = 9, fingerRadius = 15;
    std::optional<GizmoHandle> pick(GizmoPoint point, float tolerance = pointerRadius, float bottom = 0) const;

  private:
    struct Stroke {
        GizmoPoint a, b;
        GizmoHandle handle;
    };
    GizmoPoint center;
    std::vector<Stroke> strokes;
};
} // namespace bitgui
