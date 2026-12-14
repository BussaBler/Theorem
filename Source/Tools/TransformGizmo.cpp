#include "TransformGizmo.h"

#include "Core/EditorCamera.h"
#include "ECS/Components/TransformComponent.h"
#include "Math/AxMath.h"
#include "Math/Color.h"
#include "Math/Vec.h"
#include "Renderer/DebugRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>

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

    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);
    if (size <= 0.0f) {
        return Handle::None;
    }

    switch (mode) {
    case GizmoMode::Translate:
        return hitTestTranslate(camera, mouseRay, mouseUv, viewportSize);
    case GizmoMode::Rotate:
        return hitTestRotate(camera, mouseRay, mouseUv, viewportSize);
    case GizmoMode::Scale:
        return hitTestScale(camera, mouseRay, mouseUv, viewportSize);
    default:
        break;
    }
    return Handle::None;
}

bool TransformGizmo::beginDrag(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    if (!hasValidTarget() || hovered == Handle::None) {
        return false;
    }

    switch (mode) {
    case GizmoMode::Translate:
        return beginDragTranslate(mouseRay, hovered);
    case GizmoMode::Rotate:
        return beginDragRotate(camera, mouseRay, mouseUv, viewportSize, hovered);
    case GizmoMode::Scale:
        return beginDragScale(camera, mouseRay, mouseUv, viewportSize, hovered);
    default:
        return false;
    }
}

void TransformGizmo::drag(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    if (active == Handle::None || !hasValidTarget()) {
        return;
    }

    switch (mode) {
    case GizmoMode::Translate:
        dragTranslate(mouseRay);
        break;
    case GizmoMode::Rotate:
        dragRotate(camera, mouseRay, mouseUv, viewportSize);
        break;
    case GizmoMode::Scale:
        dragScale(mouseRay, mouseUv, viewportSize);
        break;
    default:
        break;
    }
}

bool TransformGizmo::beginDragTranslate(const Math::Ray& mouseRay, Handle handle) {
    const Axiom::TransformComponent transform = targetTransform();

    for (const AxisHandle& axis : axisHandles()) {
        if (axis.handle != handle) {
            continue;
        }
        const std::optional<float> t = closestParameterOnLine(transform.position, axis.direction, mouseRay);
        if (!t) {
            return false;
        }
        active = handle;
        startTransform = transform;
        translateDrag = {.isAxis = true, .direction = axis.direction, .tStart = *t};
        return true;
    }

    for (const PlaneHandle& plane : planeHandles()) {
        if (plane.handle != handle) {
            continue;
        }
        const Math::Vec3 normal = Math::cross(plane.axisU, plane.axisV);
        const std::optional<Math::Vec3> hit = intersectPlane(mouseRay, transform.position, normal);
        if (!hit) {
            return false;
        }
        active = handle;
        startTransform = transform;
        translateDrag = {.isAxis = false, .direction = normal, .startHit = *hit};
        return true;
    }

    return false;
}

void TransformGizmo::dragTranslate(const Math::Ray& mouseRay) {
    Axiom::TransformComponent& transform = target.getComponent<Axiom::TransformComponent>();
    if (translateDrag.isAxis) {
        if (const std::optional<float> t = closestParameterOnLine(startTransform.position, translateDrag.direction, mouseRay)) {
            transform.position = startTransform.position + translateDrag.direction * (*t - translateDrag.tStart);
        }
    } else {
        if (const std::optional<Math::Vec3> hit = intersectPlane(mouseRay, startTransform.position, translateDrag.direction)) {
            transform.position = startTransform.position + (*hit - translateDrag.startHit);
        }
    }
}

bool TransformGizmo::beginDragRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize,
                                     Handle handle) {
    const int index = axisIndex(handle);
    if (index < 0) {
        return false;
    }

    const Axiom::TransformComponent transform = targetTransform();
    const Math::Vec3 axis = axisHandles()[index].direction;
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());

    RotateDragState state;
    state.axis = axis;
    state.centre = transform.position;
    state.startMouse = mouse;

    const bool facingCamera = Math::abs(Math::dot(mouseRay.direction, axis)) >= MIN_PLANE_FACING;
    const std::optional<Math::Vec3> hit = facingCamera ? intersectPlane(mouseRay, transform.position, axis) : std::nullopt;

    if (hit && Math::length(*hit - transform.position) > 1e-4f) {
        state.useScreenTangent = false;
        state.previousVector = Math::normalize(*hit - transform.position);
    } else {
        const Math::Mat4 viewProjection = camera.getProjection() * camera.getView();
        const float radius = ROTATE_RADIUS * gizmoSize(camera.getPosition(), transform.position);
        Math::Vec3 u, v;
        perpendicularBasis(axis, u, v);

        float bestDistance = Math::INF;
        Math::Vec3 grabPoint = Math::Vec3::zero();
        for (uint32_t i = 0; i < ROTATE_SEGMENTS; i++) {
            const float angle = 2.0f * Math::PI * static_cast<float>(i) / static_cast<float>(ROTATE_SEGMENTS);
            const Math::Vec3 point = transform.position + (u * Math::cos(angle) + v * Math::sin(angle)) * radius;
            if (const std::optional<Math::Vec2> screenPoint = worldToScreen(point, viewProjection, viewportSize)) {
                const float distance = Math::length(*screenPoint - mouse);
                if (distance < bestDistance) {
                    bestDistance = distance;
                    grabPoint = point;
                }
            }
        }

        const Math::Vec3 radial = Math::normalize(grabPoint - transform.position);
        const Math::Vec3 tangent = Math::cross(axis, radial);
        const std::optional<Math::Vec2> screenCentre = worldToScreen(transform.position, viewProjection, viewportSize);
        const std::optional<Math::Vec2> screenGrab = worldToScreen(grabPoint, viewProjection, viewportSize);
        const std::optional<Math::Vec2> screenAhead = worldToScreen(grabPoint + tangent * (radius * 0.1f), viewProjection, viewportSize);
        if (!screenCentre || !screenGrab || !screenAhead) {
            return false;
        }

        const Math::Vec2 tangentOnScreen = *screenAhead - *screenGrab;
        const float tangentLength = Math::length(tangentOnScreen);
        const float radiusPixels = Math::length(*screenGrab - *screenCentre);
        if (tangentLength < 1e-3f) {
            return false;
        }

        state.useScreenTangent = true;
        state.screenTangent = tangentOnScreen / tangentLength;
        state.pixelsPerRadian = std::max(radiusPixels, 20.0f);
    }

    active = handle;
    startTransform = transform;
    rotateDrag = state;
    return true;
}

void TransformGizmo::dragRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    if (rotateDrag.useScreenTangent) {
        const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());
        rotateDrag.totalAngle = Math::dot(mouse - rotateDrag.startMouse, rotateDrag.screenTangent) / rotateDrag.pixelsPerRadian;
    } else {
        const std::optional<Math::Vec3> hit = intersectPlane(mouseRay, rotateDrag.centre, rotateDrag.axis);
        if (!hit || Math::length(*hit - rotateDrag.centre) <= 1e-4f) {
            return;
        }
        const Math::Vec3 currentVector = Math::normalize(*hit - rotateDrag.centre);
        const float delta = std::atan2(Math::dot(Math::cross(rotateDrag.previousVector, currentVector), rotateDrag.axis),
                                       Math::dot(rotateDrag.previousVector, currentVector));
        rotateDrag.totalAngle += delta;
        rotateDrag.previousVector = currentVector;
    }

    const Math::Mat4 startRotation = Math::Mat4::rotation(startTransform.rotation);
    const Math::Mat4 newRotation = Math::Mat4::rotate(rotateDrag.axis, rotateDrag.totalAngle) * startRotation;

    Axiom::TransformComponent& transform = target.getComponent<Axiom::TransformComponent>();
    transform.rotation = newRotation.toEulerYXZ();
}

bool TransformGizmo::beginDragScale(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize, Handle handle) {
    const Axiom::TransformComponent transform = targetTransform();
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());

    ScaleDragState state;
    state.startMouse = mouse;

    if (handle == Handle::Uniform) {
        state.uniform = true;
    } else {
        const int index = axisIndex(handle);
        if (index < 0) {
            return false;
        }
        const Math::Vec3 direction = localAxes(transform)[index];
        const std::optional<float> t = closestParameterOnLine(transform.position, direction, mouseRay);
        if (!t || Math::abs(*t) < 1e-4f) {
            return false;
        }
        state.uniform = false;
        state.axisIndex = index;
        state.direction = direction;
        state.tStart = *t;
    }

    active = handle;
    startTransform = transform;
    scaleDrag = state;
    return true;
}

void TransformGizmo::dragScale(const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    Axiom::TransformComponent& transform = target.getComponent<Axiom::TransformComponent>();

    if (scaleDrag.uniform) {
        const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());
        const float pixels = (mouse.x() - scaleDrag.startMouse.x()) - (mouse.y() - scaleDrag.startMouse.y());
        const float factor = std::max(1.0f + pixels * UNIFORM_SCALE_PER_PIXEL, MIN_SCALE);
        for (int i = 0; i < 3; i++) {
            transform.scale[i] = std::max(startTransform.scale[i] * factor, MIN_SCALE);
        }
        return;
    }

    const std::optional<float> t = closestParameterOnLine(startTransform.position, scaleDrag.direction, mouseRay);
    if (!t) {
        return;
    }
    const float factor = *t / scaleDrag.tStart;
    transform.scale[scaleDrag.axisIndex] = std::max(startTransform.scale[scaleDrag.axisIndex] * factor, MIN_SCALE);
}

void TransformGizmo::endDrag() {
    active = Handle::None;
    endTransform = targetTransform();
}

void TransformGizmo::draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    if (!hasValidTarget()) {
        return;
    }

    switch (mode) {
    case GizmoMode::Translate:
        drawTranslate(debugRenderer, camera);
        break;
    case GizmoMode::Rotate:
        drawRotate(debugRenderer, camera);
        break;
    case GizmoMode::Scale:
        drawScale(debugRenderer, camera);
        break;
    default:
        break;
    }
}

void TransformGizmo::drawTranslate(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);

    for (const PlaneHandle& plane : planeHandles()) {
        const Axiom::Color base(plane.color.r(), plane.color.g(), plane.color.b(), PLANE_ALPHA);
        debugRenderer.quad(transform.position + (plane.axisU + plane.axisV) * (PLANE_OFFSET * size), plane.axisU * (PLANE_HALF_SIZE * size),
                           plane.axisV * (PLANE_HALF_SIZE * size), colorFor(plane.handle, base), Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    }

    for (const AxisHandle& axis : axisHandles()) {
        const Axiom::Color color = colorFor(axis.handle, axis.color);
        const Math::Vec3 shaftEnd = transform.position + axis.direction * (SHAFT_LENGTH * size);
        const Math::Vec3 tip = transform.position + axis.direction * size;
        debugRenderer.line(transform.position, shaftEnd, color, AXIS_THICKNESS, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
        debugRenderer.cone(shaftEnd, tip, CONE_RADIUS * size, color, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    }
}

void TransformGizmo::drawRotate(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);

    for (const AxisHandle& axis : axisHandles()) {
        const Axiom::Color color = colorFor(axis.handle, axis.color);
        debugRenderer.circle(transform.position, axis.direction, ROTATE_RADIUS * size, color, AXIS_THICKNESS, Axiom::DebugRenderer::DepthMode::AlwaysOnTop,
                             ROTATE_SEGMENTS);
    }
}

void TransformGizmo::drawScale(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);
    const std::array<Math::Vec3, 3> axes = localAxes(transform);

    for (size_t i = 0; i < 3; i++) {
        const AxisHandle& axis = axisHandles()[i];
        const Axiom::Color color = colorFor(axis.handle, axis.color);
        const Math::Vec3 tip = transform.position + axes[i] * (SHAFT_LENGTH * size);
        debugRenderer.line(transform.position, tip, color, AXIS_THICKNESS, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
        debugRenderer.cube(tip, SCALE_CUBE_HALF_SIZE * size, color, Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    }

    debugRenderer.cube(transform.position, SCALE_CENTER_HALF_SIZE * size, colorFor(Handle::Uniform, Axiom::Color::lightGray()),
                       Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
}

Handle TransformGizmo::hitTestTranslate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);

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
        const float t = Math::dot(transform.position - mouseRay.origin, normal) / denom;
        if (t < 0.0f || t >= bestPlaneT) {
            continue;
        }
        const Math::Vec3 local = mouseRay.at(t) - transform.position;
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

    const std::array<Math::Vec3, 3> worldAxes = {Math::Vec3::axisX(), Math::Vec3::axisY(), Math::Vec3::axisZ()};
    return pickAxis(camera, mouseUv, viewportSize, transform.position, size, worldAxes);
}

Handle TransformGizmo::hitTestRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    const Axiom::TransformComponent& transform = targetTransform();
    const float radius = ROTATE_RADIUS * gizmoSize(camera.getPosition(), transform.position);
    const Math::Mat4 viewProjection = camera.getProjection() * camera.getView();
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());

    Handle bestHandle = Handle::None;
    float bestDistance = AXIS_PICK_DISTANCE;

    for (const AxisHandle& axis : axisHandles()) {
        Math::Vec3 u, v;
        perpendicularBasis(axis.direction, u, v);

        std::optional<Math::Vec2> previous;
        for (uint32_t i = 0; i <= ROTATE_SEGMENTS; i++) {
            const float angle = 2.0f * Math::PI * static_cast<float>(i) / static_cast<float>(ROTATE_SEGMENTS);
            const Math::Vec3 point = transform.position + (u * Math::cos(angle) + v * Math::sin(angle)) * radius;
            const std::optional<Math::Vec2> current = worldToScreen(point, viewProjection, viewportSize);

            if (previous && current) {
                const float distance = distanceToSegment(mouse, *previous, *current);
                if (distance < bestDistance) {
                    bestDistance = distance;
                    bestHandle = axis.handle;
                }
            }
            previous = current;
        }
    }
    return bestHandle;
}

Handle TransformGizmo::hitTestScale(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize) {
    const Axiom::TransformComponent transform = targetTransform();
    const float size = gizmoSize(camera.getPosition(), transform.position);
    const Math::Mat4 viewProjection = camera.getProjection() * camera.getView();
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());

    if (const std::optional<Math::Vec2> screenCentre = worldToScreen(transform.position, viewProjection, viewportSize)) {
        if (Math::length(mouse - *screenCentre) < CENTER_PICK_DISTANCE) {
            return Handle::Uniform;
        }
    }

    return pickAxis(camera, mouseUv, viewportSize, transform.position, SHAFT_LENGTH * size, localAxes(transform));
}

Handle TransformGizmo::pickAxis(const EditorCamera& camera, Math::Vec2 mouseUv, Math::Vec2 viewportSize, const Math::Vec3& origin, float length,
                                const std::array<Math::Vec3, 3>& directions) {
    const Math::Mat4 viewProjection = camera.getProjection() * camera.getView();
    const Math::Vec2 mouse(mouseUv.x() * viewportSize.x(), mouseUv.y() * viewportSize.y());
    const std::optional<Math::Vec2> screenOrigin = worldToScreen(origin, viewProjection, viewportSize);
    if (!screenOrigin) {
        return Handle::None;
    }

    Handle bestAxis = Handle::None;
    float bestDistance = AXIS_PICK_DISTANCE;
    for (size_t i = 0; i < 3; i++) {
        const std::optional<Math::Vec2> screenTip = worldToScreen(origin + directions[i] * length, viewProjection, viewportSize);
        if (!screenTip || Math::length(*screenTip - *screenOrigin) < MIN_AXIS_SCREEN_LENGTH) {
            continue;
        }
        const float distance = distanceToSegment(mouse, *screenOrigin, *screenTip);
        if (distance < bestDistance) {
            bestDistance = distance;
            bestAxis = axisHandles()[i].handle;
        }
    }
    return bestAxis;
}

bool TransformGizmo::hasValidTarget() {
    return target && target.hasComponent<Axiom::TransformComponent>();
}

Axiom::TransformComponent TransformGizmo::targetTransform() {
    return target.getComponent<Axiom::TransformComponent>();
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

void TransformGizmo::perpendicularBasis(const Math::Vec3& axis, Math::Vec3& u, Math::Vec3& v) {
    const Math::Vec3 n = Math::normalize(axis);
    const Math::Vec3 helper = Math::abs(n.y()) < 0.99f ? Math::Vec3(0.0f, 1.0f, 0.0f) : Math::Vec3(1.0f, 0.0f, 0.0f);
    u = Math::normalize(Math::cross(n, helper));
    v = Math::cross(n, u);
}

std::array<Math::Vec3, 3> TransformGizmo::localAxes(const Axiom::TransformComponent& transform) {
    const Math::Mat4 rotation = Math::Mat4::rotation(transform.rotation);
    return {Math::normalize(Math::Vec3(rotation[0][0], rotation[0][1], rotation[0][2])),
            Math::normalize(Math::Vec3(rotation[1][0], rotation[1][1], rotation[1][2])),
            Math::normalize(Math::Vec3(rotation[2][0], rotation[2][1], rotation[2][2]))};
}

int TransformGizmo::axisIndex(Handle handle) {
    switch (handle) {
    case Handle::X:
        return 0;
    case Handle::Y:
        return 1;
    case Handle::Z:
        return 2;
    default:
        return -1;
    }
}
