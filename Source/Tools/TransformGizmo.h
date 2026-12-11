#pragma once
#include "Core/EditorCamera.h"
#include "ECS/Entity.h"
#include "Math/Color.h"
#include "Math/Mat.h"
#include "Math/Ray.h"
#include "Math/Vec.h"
#include "Renderer/DebugRenderer.h"

#include <Axiom.h>
#include <array>
#include <optional>

enum class Handle { None, X, Y, Z, XY, XZ, YZ };

class TransformGizmo {
  public:
    TransformGizmo() = default;

    void setTarget(Axiom::Entity entity);
    void updateHover(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    void clearHover() { hovered = Handle::None; }
    Handle hitTest(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);

    bool beginDrag(const Math::Ray& mouseRay);
    void drag(const Math::Ray& mouseRay);
    void endDrag();
    void draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);

    inline Handle getHovered() const { return hovered; }
    inline Handle getActive() const { return active; }

  private:
    struct AxisHandle {
        Handle handle;
        Math::Vec3 direction;
        Axiom::Color color;
    };
    struct PlaneHandle {
        Handle handle;
        Math::Vec3 axisU;
        Math::Vec3 axisV;
        Axiom::Color color;
    };

    bool hasValidTarget();
    Math::Vec3 targetPosition();
    Axiom::Color colorFor(Handle handle, const Axiom::Color& baseColor) const;

    static const std::array<AxisHandle, 3>& axisHandles();
    static const std::array<PlaneHandle, 3>& planeHandles();
    static float gizmoSize(const Math::Vec3& cameraPosition, const Math::Vec3& gizmoPosition);
    static std::optional<Math::Vec2> worldToScreen(const Math::Vec3& position, const Math::Mat4& viewProjection, Math::Vec2 viewportSize);
    static float distanceToSegment(Math::Vec2 point, Math::Vec2 a, Math::Vec2 b);
    static std::optional<float> closestParameterOnLine(const Math::Vec3& origin, const Math::Vec3& direction, const Math::Ray& ray);
    static std::optional<Math::Vec3> intersectPlane(const Math::Ray& ray, const Math::Vec3& planePoint, const Math::Vec3& normal);

  private:
    static constexpr float SIZE_FACTOR = 0.15f;
    static constexpr float SHAFT_LENGTH = 0.85f;
    static constexpr float CONE_RADIUS = 0.06f;
    static constexpr float PLANE_OFFSET = 0.25f;
    static constexpr float PLANE_HALF_SIZE = 0.08f;
    static constexpr float AXIS_THICKNESS = 4.0f;
    static constexpr float PLANE_ALPHA = 0.5f;

    static constexpr float AXIS_PICK_DISTANCE = 8.0f;
    static constexpr float MIN_AXIS_SCREEN_LENGTH = 10.0f;
    static constexpr float MIN_PLANE_FACING = 0.05f;

    Axiom::Entity target = Axiom::Entity();
    Handle hovered = Handle::None;
    Handle active = Handle::None;

    Math::Vec3 entityStartPos = Math::Vec3::zero();
    bool dragIsAxis = false;
    Math::Vec3 dragDirection = Math::Vec3::zero();
    float tStart = 0.0f;
    Math::Vec3 startHit = Math::Vec3::zero();
};
