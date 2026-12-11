#include "TransformGizmo.h"

#include "Core/EditorCamera.h"
#include "ECS/Components/TransformComponent.h"
#include "Math/Color.h"
#include "Math/Vec.h"
#include "Renderer/DebugRenderer.h"

void TransformGizmo::setTarget(Axiom::Entity entity) {
    target = entity;
}

void TransformGizmo::draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera) {
    if (!target) {
        return;
    }

    Axiom::TransformComponent transform = target.getComponent<Axiom::TransformComponent>();
    float size = Math::distance(camera.getPosition(), transform.position) * 0.15f;

    debugRenderer.line(transform.position, transform.position + Math::Vec3(1.0f, 0.0f, 0.0f) * size * 0.85f, Axiom::Color::red(), 4.0f,
                       Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    debugRenderer.cone(transform.position + Math::Vec3(1.0f, 0.0f, 0.0f) * size * 0.85f, transform.position + Math::Vec3(1.0f, 0.0f, 0.0f) * size, size * 0.06f,
                       Axiom::Color::red(), Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    debugRenderer.line(transform.position, transform.position + Math::Vec3(0.0f, 1.0f, 0.0f) * size * 0.85f, Axiom::Color::green(), 4.0f,
                       Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    debugRenderer.cone(transform.position + Math::Vec3(0.0f, 1.0f, 0.0f) * size * 0.85f, transform.position + Math::Vec3(0.0f, 1.0f, 0.0f) * size, size * 0.06f,
                       Axiom::Color::green(), Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    debugRenderer.line(transform.position, transform.position + Math::Vec3(0.0f, 0.0f, 1.0f) * size * 0.85f, Axiom::Color::blue(), 4.0f,
                       Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
    debugRenderer.cone(transform.position + Math::Vec3(0.0f, 0.0f, 1.0f) * size * 0.85f, transform.position + Math::Vec3(0.0f, 0.0f, 1.0f) * size, size * 0.06f,
                       Axiom::Color::blue(), Axiom::DebugRenderer::DepthMode::AlwaysOnTop);
}
