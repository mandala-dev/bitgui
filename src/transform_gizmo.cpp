#include "bitgui/transform_gizmo.hpp"
#include <algorithm>
#include <cmath>

namespace bitgui {
namespace {
GizmoPoint add(GizmoPoint a, GizmoPoint b, float scale) { return {a.x + b.x * scale, a.y + b.y * scale}; }
} // namespace

float GizmoHandle::rotationStep(GizmoPoint from, GizmoPoint to) const {
    // At an edge-on ring the inverse projection is singular. Follow its picked tangent instead.
    if (std::abs(u.x * v.y - u.y * v.x) < .12f)
        return ((to.x - from.x) * direction.x + (to.y - from.y) * direction.y) /
               std::max(12.f, pixelsPerUnit) * 57.29578f;
    auto angle = [&](GizmoPoint p) {
        float x = p.x - pivot.x, y = p.y - pivot.y;
        return std::atan2(u.x * y - u.y * x, x * v.y - y * v.x);
    };
    return std::remainder(angle(to) - angle(from), 6.2831853f) * 57.29578f;
}

TransformGizmo::TransformGizmo(GizmoPoint pivot, std::array<GizmoPoint, 3> axes,
                               std::array<bool, 3> enabled) {
    auto stroke = [&](GizmoPoint a, GizmoPoint b, char mode, int axis, GizmoPoint tangent, float travel) {
        float length = std::hypot(tangent.x, tangent.y);
        if (length > .001f)
            strokes.push_back({a,
                               b,
                               {mode,
                                char('x' + axis),
                                {tangent.x / length, tangent.y / length},
                                pivot,
                                axes[(axis + 1) % 3],
                                axes[(axis + 2) % 3],
                                travel}});
    };
    for (int i = 0; i < 3 && enabled[1]; ++i) {
        auto u = axes[(i + 1) % 3], v = axes[(i + 2) % 3];
        auto point = [&](float t) { return add(add(pivot, u, 55 * std::cos(t)), v, 55 * std::sin(t)); };
        constexpr int segments = 64;
        for (int j = 0; j < segments; ++j) {
            float t = j * 6.2831853f / segments, next = (j + 1) * 6.2831853f / segments;
            auto a = point(t), b = point(next);
            GizmoPoint tangent{b.x - a.x, b.y - a.y};
            stroke(a, b, 'r', i, tangent, std::hypot(tangent.x, tangent.y) / (next - t));
        }
    }
    for (int i = 0; i < 3; ++i) {
        const auto axis = axes[i];
        const float len = std::hypot(axis.x, axis.y);
        if (len < .15f)
            continue;
        const GizmoPoint normal{-axis.y / len, axis.x / len};
        if (enabled[2]) {
            auto end = add(pivot, axis, 36);
            stroke(add(pivot, axis, 9), end, 's', i, axis, 36 * len);
            for (int y = -4; y <= 4; ++y)
                stroke({end.x - 4, end.y + y}, {end.x + 4, end.y + y}, 's', i, axis, 36 * len);
        }
        if (enabled[0]) {
            auto tip = add(pivot, axis, 84);
            stroke(add(pivot, axis, enabled[2] ? 46 : 10), tip, 'm', i, axis, 84 * len);
            auto base = add(tip, axis, -9 / len);
            stroke(tip, add(base, normal, 4), 'm', i, axis, 84 * len);
            stroke(tip, add(base, normal, -4), 'm', i, axis, 84 * len);
        }
    }
}
void TransformGizmo::draw(Canvas &canvas, float bottom, char mode, char axis) const {
    constexpr Color colors[] = {{1, .29f, .31f}, {.32f, .88f, .38f}, {.34f, .61f, 1}};
    for (const auto &s : strokes) {
        Color color = s.handle.axis == axis && s.handle.mode == mode ? Color{1, .85f, .28f}
                                                                     : colors[s.handle.axis - 'x'];
        auto a = s.a, b = s.b;
        if (a.y > b.y)
            std::swap(a, b);
        if (b.y < bottom)
            continue;
        if (a.y < bottom) {
            a.x += (b.x - a.x) * (bottom - a.y) / (b.y - a.y);
            a.y = bottom;
        }
        const char* action=s.handle.mode=='m'?"Move":s.handle.mode=='s'?"Scale":"Rotate";
        canvas.strokeTooltip(a.x,a.y,b.x,b.y,8,std::string(action)+" on "+char(s.handle.axis-'x'+'X'));
        canvas.smoothLine(a.x, a.y, b.x, b.y, 2.5f, color);
    }
}
std::optional<GizmoHandle> TransformGizmo::pick(GizmoPoint p, float tolerance) const {
    std::optional<GizmoHandle> best;
    float nearest = tolerance * tolerance;
    for (const auto &s : strokes) {
        float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
        float t = std::clamp(((p.x - s.a.x) * dx + (p.y - s.a.y) * dy) / std::max(.0001f, dx * dx + dy * dy),
                             0.f, 1.f);
        float x = p.x - s.a.x - t * dx, y = p.y - s.a.y - t * dy, d = x * x + y * y;
        if (d <= nearest) {
            nearest = d;
            best = s.handle;
        }
    }
    return best;
}
} // namespace bitgui
