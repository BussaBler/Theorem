#include "TransformGizmo.h"

#include "Core/EditorCamera.h"
#include "ECS/Components/TransformComponent.h"
#include "Math/AxMath.h"
#include "Math/Color.h"
#include "Math/Vec.h"
#include "Renderer/DebugRenderer.h"

#include <array>

void TransformGizmo::setTarget(Axiom::Entity entity) {
    target = entity;
    hovered = Handle::None;
    active = Handle::None;
}

void TransformGizmo::updateHover(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    if (active != Handle::None) {
        return;
    }
    hovered = hitTest(camera, mouseRay, mouseUv, viewportSize);
}

Handle TransformGizmo::hitTest(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    if (!hasValidTarget() || viewportSize.x() <= 0.0f || viewportSize.y() <= 0.0f) {
        return Handle::None;
    }

    const Math::Vec3 origin = targetPosition();
    const float size = gizmoSize(camera.getPosition(), origin);
    if (size <= 0.0f) {
        return Handle::None;
    }

    Handle bestPlane = Handle::None;
    float bestPlaneT = Math::INF;
    const float planeMin = (PLANE_OFFSET - PLANE_HALF_SIZE) * size;
    const float planeMax = (PLANE_OFFSET + PLANE_HALF_SIZE) * size;
    for (const PlaneHandle& plane : planeHandles()) {
        const Math::Vec3 normal = Math::cross(plane.axisU, plane.axisV);
        const float denom = Math::dot(mouseRay.direction, normal);
        if (Math::abs(denom) < MIN_PLANE_FACING) {
            continue;
        }
        const float t = Math::dot(origin - mouseRay.origin, normal) / denom;
        if (t < 0.0f || t >= bestPlaneT) {
            continue;
        }
        const Math::Vec3 local = mouseRay.at(t) - origin;
        const float u = Math::dot(local, plane.axisU);
        const float v = Math::dot(local, plane.axisV);
        if (u >= planeMin && u <= planeMax && v >= planeMin && v <= planeMax) {
            bestPlane = plane.handle;
            bestPlaneT = t;
        }
    }
    if (bestPlane != Handle::None) {
        return bestPlane;
    }

    const Math::Mat4 viewProjection = camera.getProjection() * camera.getView();
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());
    const std::optional<Math::Vec2> screenOrigin = worldToScreen(origin, viewProjection, viewportSize);
    if (!screenOrigin) {
        return Handle::None;
    }

    Handle bestAxis = Handle::None;
    float bestDistance = AXIS_PICK_DISTANCE;
    for (const AxisHandle& axis : axisHandles()) {
        const std::optional<Math::Vec2> screenTip = worldToScreen(origin + axis.direction * size, viewProjection, viewportSize);
        if (!screenTip || Math::length(*screenTip - *screenOrigin) < MIN_AXIS_SCREEN_LENGTH) {
            continue;
        }
        const float distance = distanceToSegment(mouse, *screenOrigin, *screenTip);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestAxis = axis.handle;
        }
    }
    return bestAxis;
}

bool TransformGizmo::beginDrag(const Math::Ray& mouseRay) {
    if (!hasValidTarget() || hovered == Handle::None) {
        return false;
    }

    const Handle handle = hovered;
    const Math::Vec3 startPosition = targetPosition();

    for (const AxisHandle& axis : axisHandles()) {
        if (axis.handle != handle) {
            continue;
        }
        const std::optional<float> t = closestParameterOnLine(startPosition, axis.direction, mouseRay);
        if (!t) {
            return false;
        }
        active = handle;
        dragIsAxis = true;
        dragDirection = axis.direction;
        entityStartPos = startPosition;
        tStart = *t;
        return true;
    }

    for (const PlaneHandle& plane : planeHandles()) {
        if (plane.handle != handle) {
            continue;
        }
        const Math::Vec3 normal = Math::cross(plane.axisU, plane.axisV);
        const std::optional<Math::Vec3> hit = intersectPlane(mouseRay, startPosition, normal);
        if (!hit) {
            return false;
        }
        active = handle;
        dragIsAxis = false;
        dragDirection = normal;
        entityStartPos = startPosition;
        startHit = *hit;
        return true;
    }

    return false;
}

void TransformGizmo::drag(const Math::Ray& mouseRay) {
    if (dragIsAxis) {
        auto t = closestParameterOnLine(entityStartPos, dragDirection, mouseRay);
        if (t) {
            Axiom::TransformComponent& transform = target.getComponent<Axiom::TransformComponent>();
            transform.position = entityStartPos + dragDirection * (t.value() - tStart);
        }
    } else {
        auto hit = intersectPlane(mouseRay, entityStartPos, dragDirection);
        if (hit) {
            Axiom::TransformComponent& transform = target.getComponent<Axiom::TransformComponent>();
            transform.position = entityStartPos + hit.value() - startHit;
        }
    }
}

void TransformGizmo::endDrag() {
    active = Handle::None;
}

void TransformGizmo::draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    if (!hasValidTarget()) {
        return;
    }

    const Math::Vec3 origin = targetPosition();
    const float size = gizmoSize(camera.getPosition(), origin);

    for (const PlaneHandle& plane : planeHandles()) {
        const Axiom::Color base(plane.color.r(), plane.color.g(), plane.color.b(), PLANE_ALPHA);
        debugRenderer.quad(origin + (plane.axisU + plane.axisV) * (PLANE_OFFSET * size), plane.axisU * (PLANE_HALF_SIZE * size),
                           plane.axisV * (PLANE_HALF_SIZE * size), colorFor(plane.handle, base), Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    }

    for (const AxisHandle& axis : axisHandles()) {
        const Axiom::Color color = colorFor(axis.handle, axis.color);
        const Math::Vec3 shaftEnd = origin + axis.direction * (SHAFT_LENGTH * size);
        const Math::Vec3 tip = origin + axis.direction * size;
        debugRenderer.line(origin, shaftEnd, color, AXIS_THICKNESS, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
        debugRenderer.cone(shaftEnd, tip, CONE_RADIUS * size, color, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    }
}

bool TransformGizmo::hasValidTarget() {
    return target && target.hasComponent<Axiom::TransformComponent>();
}

Math::Vec3 TransformGizmo::targetPosition() {
    return target.getComponent<Axiom::TransformComponent>().position;
}

Axiom::Color TransformGizmo::colorFor(Handle handle, const Axiom::Color& baseColor) const {
    if (handle != Handle::None && (handle == hovered || handle == active)) {
        return Axiom::Color(1.0f, 0.85f, 0.1f, baseColor.a());
    }
    return baseColor;
}

const std::array<TransformGizmo::AxisHandle, 3>& TransformGizmo::axisHandles() {
    static const std::array<AxisHandle, 3> AXES = {{{Handle::X, Math::Vec3::axisX(), Axiom::Color::red()},
                                                    {Handle::Y, Math::Vec3::axisY(), Axiom::Color::green()},
                                                    {Handle::Z, Math::Vec3::axisZ(), Axiom::Color::blue()}}};
    return AXES;
}

const std::array<TransformGizmo::PlaneHandle, 3>& TransformGizmo::planeHandles() {
    static const std::array<PlaneHandle, 3> PLANES = {{{Handle::XY, Math::Vec3::axisX(), Math::Vec3::axisY(), Axiom::Color::blue()},
                                                       {Handle::XZ, Math::Vec3::axisX(), Math::Vec3::axisZ(), Axiom::Color::green()},
                                                       {Handle::YZ, Math::Vec3::axisY(), Math::Vec3::axisZ(), Axiom::Color::red()}}};
    return PLANES;
}

float TransformGizmo::gizmoSize(const Math::Vec3& cameraPosition, const Math::Vec3& gizmoPosition) {
    return Math::distance(cameraPosition, gizmoPosition) * SIZE_FACTOR;
}

std::optional<Math::Vec2> TransformGizmo::worldToScreen(const Math::Vec3& position, const Math::Mat4& viewProjection, Math::Vec2 viewportSize) {
    const Math::Vec4 clip = viewProjection * Math::Vec4(position.x(), position.y(), position.z(), 1.0f);
    if (clip.w() <= 0.0f) {
        return std::nullopt;
    }
    const float ndcX = clip.x() / clip.w();
    const float ndcY = clip.y() / clip.w();
    return Math::Vec2((ndcX * 0.5f + 0.5f) * viewportSize.x(), (0.5f - ndcY * 0.5f) * viewportSize.y());
}

float TransformGizmo::distanceToSegment(Math::Vec2 point, Math::Vec2 a, Math::Vec2 b) {
    const Math::Vec2 segment = b - a;
    const float lengthSquared = Math::dot(segment, segment);
    if (lengthSquared <= 1e-6f) {
        return Math::INF;
    }
    const float t = Math::clamp(Math::dot(point - a, segment) / lengthSquared, 0.0f, 1.0f);
    return Math::length(point - (a + segment * t));
}

std::optional<float> TransformGizmo::closestParameterOnLine(const Math::Vec3& lineOrigin, const Math::Vec3& lineDir, const Math::Ray& ray) {
    const Math::Vec3 w = lineOrigin - ray.origin;
    const float a = Math::dot(lineDir, lineDir);
    const float b = Math::dot(lineDir, ray.direction);
    const float c = Math::dot(ray.direction, ray.direction);
    const float d = Math::dot(lineDir, w);
    const float e = Math::dot(ray.direction, w);

    const float denom = a * c - b * b;
    if (denom < 1e-4f * a * c) {
        return std::nullopt;
    }

    const float t = (b * e - c * d) / denom;
    const float u = (a * e - b * d) / denom;
    if (u < 0.0f) {
        return std::nullopt;
    }
    return t;
}

std::optional<Math::Vec3> TransformGizmo::intersectPlane(const Math::Ray& ray, const Math::Vec3& planePoint, const Math::Vec3& normal) {
    const float denom = Math::dot(ray.direction, normal);
    if (Math::abs(denom) < 0.05f) {
        return std::nullopt;
    }

    const float t = Math::dot(planePoint - ray.origin, normal) / denom;
    if (t < 0.0f) {
        return std::nullopt;
    }
    return ray.at(t);
}
