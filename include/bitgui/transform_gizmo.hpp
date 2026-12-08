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
    void draw(Canvas &canvas, float bottom = 0, char mode = 0, char axis = 0) const;
    std::optional<GizmoHandle> pick(GizmoPoint point, float tolerance) const;

  private:
    struct Stroke {
        GizmoPoint a, b;
        GizmoHandle handle;
    };
    std::vector<Stroke> strokes;
};
} // namespace bitgui
