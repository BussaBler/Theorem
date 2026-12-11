#pragma once
#include "Core/EditorCamera.h"
#include "ECS/Entity.h"
#include "Math/Ray.h"
#include "Renderer/DebugRenderer.h"

#include <Axiom.h>

class TransformGizmo {
  public:
    TransformGizmo() = default;

    void setTarget(Axiom::Entity entity);
    void updateHover(const Math::Ray& mouseRay);
    bool beginDrag(const Math::Ray& mouseRay);
    void drag(const Math::Ray& mouseRay);
    void endDrag();
    void draw(Axiom::DebugRenderer& debugRenderer, const EditorCamera& camera);

  private:
    Axiom::Entity target = Axiom::Entity();
    bool hovered = false;
    bool active = false;
};
