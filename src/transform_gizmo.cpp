#include "bitgui/transform_gizmo.hpp"
#include <algorithm>
#include <cmath>

namespace bitgui {
namespace {
GizmoPoint add(GizmoPoint a, GizmoPoint b, float scale) { return {a.x + b.x * scale, a.y + b.y * scale}; }

// A handle behind the timeline must neither be painted nor attract a nearby pick.
bool clipAbove(GizmoPoint& a, GizmoPoint& b, float bottom) {
    if (a.y > b.y) std::swap(a,b);
    if (b.y < bottom) return false;
    if (a.y < bottom) {
        a.x += (b.x - a.x) * (bottom - a.y) / (b.y - a.y);
        a.y = bottom;
    }
    return true;
}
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
                               std::array<bool, 3> enabled) : center(pivot) {
    constexpr float ringRadius = 55, scaleLength = 36, arrowLength = 90;
    constexpr float minimumScaleLength = 24, minimumArrowLength = 42, handleGap = 31;
    constexpr float arrowHeadLength = 12, arrowHeadHalfWidth = 6;
    constexpr int boxHalfWidth = 5;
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
        auto point = [&](float t) { return add(add(pivot, u, ringRadius * std::cos(t)), v, ringRadius * std::sin(t)); };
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
        const GizmoPoint direction{axis.x / len, axis.y / len};
        const GizmoPoint normal{-direction.y, direction.x};
        // Short projected axes need enough room for both handles to be usable.
        const float boxDistance = std::max(minimumScaleLength,scaleLength * len);
        const float tipDistance = std::max(enabled[2] ? boxDistance + handleGap : minimumArrowLength,
                                           arrowLength * len);
        if (enabled[2]) {
            auto end = add(pivot,direction,boxDistance);
            stroke(add(pivot,direction,10), end, 's', i, axis, boxDistance);
            for (int y = -boxHalfWidth; y <= boxHalfWidth; ++y)
                stroke({end.x-boxHalfWidth, end.y+y}, {end.x+boxHalfWidth, end.y+y}, 's', i, axis, boxDistance);
        }
        if (enabled[0]) {
            auto tip = add(pivot,direction,tipDistance);
            stroke(add(pivot,direction,enabled[2] ? boxDistance+10 : 10), tip, 'm', i, axis, tipDistance);
            auto base = add(tip, direction, -arrowHeadLength);
            stroke(tip, add(base, normal, arrowHeadHalfWidth), 'm', i, axis, tipDistance);
            stroke(tip, add(base, normal, -arrowHeadHalfWidth), 'm', i, axis, tipDistance);
        }
    }
}

void TransformGizmo::draw(Canvas &canvas, float bottom, char mode, char axis) const {
    constexpr Color colors[] = {{1,.29f,.31f}, {.32f,.88f,.38f}, {.34f,.61f,1}};
    constexpr Color highlight{1,.85f,.28f};
    const bool active = mode && axis;
    // At crossings the nearest handle wins, even when it was drawn underneath.
    // Paint that handle last so its highlight and tooltip agree with the drag.
    for (int pass = 0; pass <= int(active); ++pass) {
        for (const auto& stroke : strokes) {
            const auto& handle = stroke.handle;
            const bool hot = handle.mode == mode && handle.axis == axis;
            if (hot != bool(pass)) continue;
            auto a = stroke.a, b = stroke.b;
            if (!clipAbove(a,b,bottom)) continue;
            if (hot) {
                const char* action = handle.mode == 'm' ? "Move" : handle.mode == 's' ? "Scale" : "Rotate";
                canvas.strokeTooltip(a.x,a.y,b.x,b.y,pointerRadius,std::string(action)+" on "+char(handle.axis-'x'+'X'));
            }
            canvas.smoothLine(a.x,a.y,b.x,b.y, hot ? 4.f : 2.5f, hot ? highlight : colors[handle.axis-'x']);
        }
    }
}

std::optional<GizmoHandle> TransformGizmo::pick(GizmoPoint p, float tolerance, float bottom) const {
    constexpr float pivotClearance = 7;
    if (p.y < bottom || std::hypot(p.x-center.x,p.y-center.y) < pivotClearance) return {};
    std::optional<GizmoHandle> best;
    float nearest = tolerance * tolerance;
    for (const auto& stroke : strokes) {
        auto a = stroke.a, b = stroke.b;
        if (!clipAbove(a,b,bottom)) continue;
        float dx = b.x - a.x, dy = b.y - a.y;
        float t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / std::max(.0001f, dx * dx + dy * dy),
                             0.f, 1.f);
        float x = p.x - a.x - t * dx, y = p.y - a.y - t * dy, d = x * x + y * y;
        if (d <= nearest) {
            nearest = d;
            best = stroke.handle;
        }
    }
    return best;
}
} // namespace bitgui
