#pragma include "shaders/shadow_csm.glsl"
#pragma include "shaders/pbr_brdf.glsl"
#pragma include "shaders/ibl_lighting.glsl"
#pragma include "shaders/forward_lighting.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUV;
in vec2 vUV2;

// Plano de corte em espaco de mundo (RenderSystem::setClipPlane). Normal a
// zero = sem corte. Os passes de reflexao/refraccao da agua cortam a
// geometria exactamente na linha de agua; sem isto, um material que use este
// shader aparece inteiro dentro do render target da agua.
uniform vec4 uClipPlane;

// Detail map: textura de alta frequencia repetida por cima, para dar
// micro-detalhe ao perto quando a textura base fica esborratada. Multiplica
// (o 2.0 faz do cinzento medio o neutro), ao contrario dos caustics que somam.
uniform sampler2D uDetailTex;
uniform bool uUseDetailTex;
uniform float uDetailScale;
in float vViewDepth;

uniform vec3 uDiffuse;
// Scene::RM_UNLIT - flat surface colour, no lighting/shadow. Set by
// RenderSystem from the scene's render mode, never by a material.
uniform bool uUnlit;
uniform sampler2D uColorTex;
uniform bool uUseColorTex;
// Limiar de alpha test; 0 = desligado (ver Pass::setAlphaTest).
uniform float uAlphaTest;    // limiar de alpha test; 0 = desligado
// uUseNormalTex/uUseSpecularTex are set automatically by RenderSystem::applyPass()
// from whether this Pass declared a "uNormalTex"/"uSpecularTex" texture unit -
// see its own comment, no per-material/per-frame uniform bookkeeping needed here.
uniform sampler2D uNormalTex;
uniform bool uUseNormalTex;
uniform sampler2D uSpecularTex;
uniform bool uUseSpecularTex;
uniform sampler2D uMetallicRoughnessTex;
uniform bool uUseMetallicRoughnessTex;
uniform sampler2D uAOTex;
uniform bool uUseAOTex;
uniform sampler2D uEmissiveTex;
// Lightmap: iluminacao pre-calculada, amostrada em UV1 e multiplicada sobre a
// superficie ja iluminada.
uniform sampler2D uLightmapTex;
uniform bool uUseLightmapTex;
// Caustics: sequencia animada somada por cima (ver Pass::setTextureUnitAnimated).
uniform sampler2D uCausticTex;
uniform bool uUseCausticTex;
uniform bool uUseEmissiveTex;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform vec3 uEmissive;
uniform vec3 uLightDir;    // sun direction the light travels, normalized - shadowed via Aurora_SampleCSM
uniform vec3 uSunColour;
uniform vec3 uAmbient;
// Quanto de uAmbient sobrevive quando ha lightmap ou IBL. Ver
// RenderSystem::setAmbientFill - 0 (default) e a escolha fisica, uma fonte
// indirecta de cada vez; acima de 0 e um piso de luz para zonas em sombra
// que o IBL do sitio deixa a preto.
uniform float uAmbientFill;
uniform vec3 uCameraPosition;

uniform float uDebugShowCascades;
// Live bump-mapping debug: outputs the actual computed per-pixel normal as
// a colour (n*0.5+0.5, standard normal-visualization remap) instead of
// lighting it - bypasses everything else so you're looking at exactly what
// the TBN/normal-map math produced. A flat, unbumped surface facing +Z reads
// as a near-uniform pale blue (0.5,0.5,1.0); patchy/streaky colour variation
// on a surface that should look flat means the tangent basis is broken, not
// "the bump is just subtle." 1.0 = world-space normal, 2.0 = tangent-space
// normal (pre-TBN, straight off the texture) - lets you tell whether a bad
// result comes from the texture/tangent data itself or the TBN transform.
uniform float uDebugShowNormals;

out vec4 FragColor;

void main()
{
    if (dot(uClipPlane.xyz, uClipPlane.xyz) > 0.0 &&
        dot(vWorldPos, uClipPlane.xyz) + uClipPlane.w < 0.0)
        discard;

    vec3 geomNormal = normalize(vNormal);
    vec3 n = geomNormal;
    vec3 rawTangent = vTangent.xyz - geomNormal * dot(geomNormal, vTangent.xyz);
    vec3 debugTsNormal = vec3(0.0, 0.0, 1.0);
    if (uUseNormalTex && dot(rawTangent, rawTangent) > 1e-8)
    {
        // Tangent-space normal map -> world space via the interpolated TBN
        // (tangent/bitangent re-orthogonalized per-pixel against the
        // geometric normal - cheap and avoids re-normalizing in the vertex
        // stage every frame for skinned meshes).
        vec3 t = normalize(rawTangent);
        vec3 b = cross(geomNormal, t) * vTangent.w;
        mat3 tbn = mat3(t, b, geomNormal);
        vec3 tsNormal = texture(uNormalTex, vUV).rgb * 2.0 - 1.0;
        debugTsNormal = tsNormal;
        n = normalize(tbn * tsNormal);
    }

    if (uDebugShowNormals > 1.5)
    {
        FragColor = vec4(debugTsNormal * 0.5 + 0.5, 1.0);
        return;
    }
    else if (uDebugShowNormals > 0.5)
    {
        FragColor = vec4(n * 0.5 + 0.5, 1.0);
        return;
    }

    vec3 l = normalize(uLightDir);

    vec3 baseColour = uDiffuse;
    if (uUseColorTex)
    {
        vec4 texel = texture(uColorTex, vUV);
        // Descartado antes de iluminar - nao vale a pena calcular PBR para um
        // fragmento que nao existe (folhas, correntes, plantas).
        if (uAlphaTest > 0.0 && texel.a < uAlphaTest)
            discard;
        baseColour *= texel.rgb;
    }
    if (uUseDetailTex)
        baseColour *= texture(uDetailTex, vUV * uDetailScale).rgb * 2.0;

    float metallic = clamp(uMetallic, 0.0, 1.0);
    float roughness = clamp(uRoughness, 0.045, 1.0);
    if (uUseMetallicRoughnessTex)
    {
        vec3 mr = texture(uMetallicRoughnessTex, vUV).rgb;
        roughness = clamp(roughness * mr.g, 0.045, 1.0);
        metallic = clamp(metallic * mr.b, 0.0, 1.0);
    }
    else if (uUseSpecularTex)
        roughness = clamp(1.0 - texture(uSpecularTex, vUV).r, 0.045, 1.0);

    float ao = clamp(uAO * (uUseAOTex ? texture(uAOTex, vUV).r : 1.0), 0.0, 1.0);
    vec3 emissive = max(uEmissive, vec3(0.0)) *
        (uUseEmissiveTex ? texture(uEmissiveTex, vUV).rgb : vec3(1.0));

    if (uUnlit)
    {
        vec3 flat_ = baseColour + emissive;
        if (uUseLightmapTex) flat_ *= texture(uLightmapTex, vUV2).rgb;
        FragColor = vec4(flat_, 1.0);
        return;
    }

    float shadow = Aurora_SampleCSM(vWorldPos, n, l, vViewDepth);

    vec3 viewDir = normalize(uCameraPosition - vWorldPos);
    vec3 sun = Aurora_EvaluateDirectPBR(baseColour, metallic, roughness,
        n, viewDir, -l, uSunColour) * shadow;
    // Termo indirecto, por ordem de qualidade da fonte disponivel:
    //
    //   lightmap > IBL > uAmbient chapado
    //
    // Um lightmap E a iluminacao indirecta ja calculada para esta cena, com
    // oclusao e cor por texel - substitui o termo ambiente, nao se multiplica
    // por cima dele. Multiplicar no fim (como estava) escurecia duas vezes: o
    // interior recebe pouca luz directa, e o resultado ja fraco era outra vez
    // atenuado pelo lightmap. Numa cena interior cozida, o lightmap e
    // praticamente toda a luz que existe.
    vec3 ambient;
    if (uUseLightmapTex)
        ambient = baseColour * texture(uLightmapTex, vUV2).rgb;
    else if (uUseIBL)
        ambient = Aurora_EvaluateIBL(baseColour, metallic, roughness, ao, n, viewDir);
    else
        ambient = baseColour * uAmbient * ao;

    // Piso de luz por cima da fonte escolhida (ver uAmbientFill). So se soma
    // quando ha uma - sem lightmap nem IBL o ambiente ja E o termo todo, e
    // somar aqui contava-o duas vezes.
    if (uAmbientFill > 0.0 && (uUseLightmapTex || uUseIBL))
        ambient += baseColour * uAmbient * ao * uAmbientFill;

    // Every other light in the scene (point/spot LightComponents), already
    // culled to the ones that actually matter to this object on the CPU
    // (Scene::queueEntry -> LightCuller.h) - unshadowed, same as the old
    // hand-rolled "fill light" this replaces, but now a real Light instead
    // of one hardcoded uniform per demo.
    vec3 dynamicLights = Aurora_EvaluateLights(vWorldPos, n, viewDir,
                                                baseColour, metallic, roughness);

    vec3 litColour = ambient + sun + dynamicLights + emissive;

    if (uDebugShowCascades > 0.5)
    {
        int cascade = Aurora_SelectCascade(vViewDepth);
        vec3 tint = Aurora_CascadeDebugColour(cascade);
        litColour = mix(litColour, tint, 0.65);
    }

    // Caustics: luz projectada pela agua, soma-se por cima.
    if (uUseCausticTex) litColour += texture(uCausticTex, vUV).rgb;

    // O calculo todo acima e em espaco linear (e onde a fisica funciona), mas
    // o ecra espera sRGB. Sem esta reencodacao, um valor linear de 0.21 - que
    // e o cinzento medio - aparece quase preto. E a razao mais comum de um
    // render PBR parecer escuro.
    //
    // Nota: quando a cadeia de pos-processamento estiver ligada, o tonemap
    // faz isto e esta linha sai daqui.
    litColour = pow(max(litColour, vec3(0.0)), vec3(1.0 / 2.2));

    FragColor = vec4(litColour, 1.0);
}
