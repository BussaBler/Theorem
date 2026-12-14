#pragma once
#include "Core/EditorCamera.h"
#include "ECS/Components/TransformComponent.h"
#include "ECS/Entity.h"
#include "Math/Color.h"
#include "Math/Mat.h"
#include "Math/Ray.h"
#include "Math/Vec.h"
#include "Renderer/DebugRenderer.h"

#include <Axiom.h>
#include <array>
#include <cstdint>
#include <optional>

enum class Handle { None, X, Y, Z, XY, XZ, YZ, Uniform };

enum class GizmoMode { Translate, Rotate, Scale };

class TransformGizmo {
  public:
    TransformGizmo() = default;

    void setTarget(Axiom::Entity entity);
    void updateHover(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    void clearHover() { hovered = Handle::None; }
    Handle hitTest(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);

    bool beginDrag(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    void drag(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    void endDrag();
    void draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);

    inline Handle getHovered() const { return hovered; }
    inline Handle getActive() const { return active; }
    inline GizmoMode getMode() const { return mode; }
    inline Axiom::Entity getTarget() const { return target; }
    inline Axiom::TransformComponent getStartTransform() const { return startTransform; }
    inline Axiom::TransformComponent getEndTransform() const { return endTransform; }

    inline void setMode(GizmoMode newMode) {
        if (active == Handle::None) {
            mode = newMode;
        }
    }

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

    void drawTranslate(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);
    void drawRotate(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);
    void drawScale(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);
    Handle hitTestTranslate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    Handle hitTestRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    Handle hitTestScale(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    Handle pickAxis(const EditorCamera& camera, Math::Vec2 mouseUv, Math::Vec2 viewportSize, const Math::Vec3& origin, float length,
                    const std::array<Math::Vec3, 3>& directions);

    bool beginDragTranslate(const Math::Ray& mouseRay, Handle handle);
    bool beginDragRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize, Handle handle);
    bool beginDragScale(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize, Handle handle);
    void dragTranslate(const Math::Ray& mouseRay);
    void dragRotate(const EditorCamera& camera, const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);
    void dragScale(const Math::Ray& mouseRay, Math::Vec2 mouseUv, Math::Vec2 viewportSize);

    // helpers
    bool hasValidTarget();
    Axiom::TransformComponent targetTransform();
    Axiom::Color colorFor(Handle handle, const Axiom::Color& baseColor) const;
    static const std::array<AxisHandle, 3>& axisHandles();
    static const std::array<PlaneHandle, 3>& planeHandles();
    static float gizmoSize(const Math::Vec3& cameraPosition, const Math::Vec3& gizmoPosition);
    static std::optional<Math::Vec2> worldToScreen(const Math::Vec3& position, const Math::Mat4& viewProjection, Math::Vec2 viewportSize);
    static float distanceToSegment(Math::Vec2 point, Math::Vec2 a, Math::Vec2 b);
    static std::optional<float> closestParameterOnLine(const Math::Vec3& origin, const Math::Vec3& direction, const Math::Ray& ray);
    static std::optional<Math::Vec3> intersectPlane(const Math::Ray& ray, const Math::Vec3& planePoint, const Math::Vec3& normal);
    static void perpendicularBasis(const Math::Vec3& axis, Math::Vec3& u, Math::Vec3& v);
    static std::array<Math::Vec3, 3> localAxes(const Axiom::TransformComponent& transform);
    static int axisIndex(Handle handle);

  private:
    static constexpr float SIZE_FACTOR = 0.15f;
    static constexpr float SHAFT_LENGTH = 0.85f;
    static constexpr float CONE_RADIUS = 0.06f;
    static constexpr float ROTATE_RADIUS = 0.9f;
    static constexpr float PLANE_OFFSET = 0.25f;
    static constexpr float PLANE_HALF_SIZE = 0.08f;
    static constexpr float AXIS_THICKNESS = 4.0f;
    static constexpr float PLANE_ALPHA = 0.5f;

    static constexpr float AXIS_PICK_DISTANCE = 8.0f;
    static constexpr float MIN_AXIS_SCREEN_LENGTH = 10.0f;
    static constexpr float MIN_PLANE_FACING = 0.05f;
    static constexpr uint32_t ROTATE_SEGMENTS = 48;
    static constexpr float SCALE_CUBE_HALF_SIZE = 0.05f;
    static constexpr float SCALE_CENTER_HALF_SIZE = 0.07f;
    static constexpr float CENTER_PICK_DISTANCE = 12.0f;
    static constexpr float UNIFORM_SCALE_PER_PIXEL = 0.01f;
    static constexpr float MIN_SCALE = 0.001f;

    Axiom::Entity target = Axiom::Entity();
    Handle hovered = Handle::None;
    Handle active = Handle::None;

    GizmoMode mode = GizmoMode::Translate;

    Axiom::TransformComponent startTransform;
    Axiom::TransformComponent endTransform;

    struct TranslateDragState {
        bool isAxis = false;
        Math::Vec3 direction = Math::Vec3::zero();
        float tStart = 0.0f;
        Math::Vec3 startHit = Math::Vec3::zero();
    } translateDrag;

    struct RotateDragState {
        Math::Vec3 axis = Math::Vec3::zero();
        Math::Vec3 centre = Math::Vec3::zero();
        bool useScreenTangent = false;
        Math::Vec3 previousVector = Math::Vec3::zero();
        float totalAngle = 0.0f;
        Math::Vec2 startMouse = Math::Vec2::zero();
        Math::Vec2 screenTangent = Math::Vec2::zero();
        float pixelsPerRadian = 1.0f;
    } rotateDrag;

    struct ScaleDragState {
        bool uniform = false;
        int axisIndex = 0;
        Math::Vec3 direction = Math::Vec3::zero();
        float tStart = 0.0f;
        Math::Vec2 startMouse = Math::Vec2::zero();
    } scaleDrag;
};
