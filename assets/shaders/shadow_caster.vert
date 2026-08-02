// Depth-only shadow-caster pass: RenderSystem::renderSubMeshWithPass()
// uploads uModel/uView/uProj the same way it does for any normal draw - the
// caller (Scene::updateShadowMaps -> CascadedShadowMap::beginCascade) just
// points uView/uProj at the cascade's light-space matrices instead of the
// main camera's before drawing casters with this material.
layout(location = 0) in vec3 aPos;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

void main()
{
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
