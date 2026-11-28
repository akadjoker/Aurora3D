/** ****************************************************************************
  CascadeShadowDemo - banco de ensaio das cascade shadow maps.


  O que cada artefacto parece:
    - acne     : listras/moiré nas superfícies iluminadas -> falta bias
    - peter-pan: a sombra descolada da base do objecto -> bias a mais
    - swimming : a sombra a ferver quando a câmara anda -> texel snapping
    - costura  : linha nítida onde a cascata muda -> ver com [C] ligado

  A main não constrói materiais: são dados em assets/materials/shadowlab.
  materials.json e a Scene é que escolhe o shader.

  RMB olhar, WASD andar.
    H sombras   C tint por cascata   F fit simple/focused   B blend band
    1-4 nº de cascatas               R resolução 1024/2048/4096
    J/K bias constante  -/+          N/M normal-offset bias  -/+
    [/] split lambda                 setas esq/dir hora do sol
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Material.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/Platform/Input.h"

#include <cstdio>
#include <cmath>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{
    // O plano tem 800 unidades de lado, e a câmara vê até 900: as cascatas
    // cobrem o alcance todo da vista, que é o ponto do ensaio.
    const float kGroundSize = 800.0f;

    // Espalhar com rand() dava uma cena diferente a cada arranque, e um
    // artefacto que se vê num sítio e não noutro é impossível de comparar
    // entre duas execuções. Esta LCG dá sempre a mesma cena.
    struct Rng
    {
        unsigned state = 12345u;
        float next(float lo, float hi)
        {
            state = state * 1664525u + 1013904223u;
            return lo + (hi - lo) * ((state >> 8) & 0xFFFFFF) / float(0x1000000);
        }
    };

    GameObject *spawn(Aurora::Scene::Scene &scene, const char *name, Mesh *mesh,
                      const char *material, const Vec3 &pos,
                      const Vec3 &scale = Vec3(1.0f, 1.0f, 1.0f))
    {
        GameObject *go = scene.create(name);
        go->setPosition(pos);
        go->setScale(scale);
        MeshRenderer *r = go->addComponent<MeshRenderer>();
        r->setMesh(mesh);
        r->setMaterial(MaterialManager::getSingleton().getByName(material));
        return go;
    }
}

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora CascadeShadowDemo", 1280, 720))
    {
        Log::error("Failed to create window");
        return 1;
    }
    RenderSystem &renderSystem = device.getRenderSystem();

#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);

    if (!MaterialSerializer::loadSimpleLibrary("materials/shadowlab.materials.json"))
    {
        Log::error("CascadeShadowDemo: falhou a carregar a biblioteca de materiais");
        return 1;
    }

    Aurora::Scene::Scene scene;

    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(0.0f, 14.0f, 60.0f));
    camGo->lookAt(Vec3(0.0f, 6.0f, -60.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(0.5f);
    camera->setFarClip(900.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(60.0f);
    scene.setActiveCamera(camera);

    // 9h e não meio-dia de propósito: um sol a pique dá sombras curtas por
    // baixo dos objectos, que é onde os erros de bias não se vêem. Rasante,
    // a mesma sombra atravessa cascatas e denuncia tudo.
    scene.setSunHour(9.0f);
    scene.setAmbientColour(Vec3(0.22f, 0.24f, 0.30f));
    scene.setEnvironment("textures/hdr/dresden_square.hdr");

    int resolution = 2048;
    int cascades = 4;
    scene.getShadows().enable(resolution, cascades);
    scene.getShadows().setFitMode(SceneShadows::FIT_SIMPLE);

    MeshManager &meshMgr = MeshManager::getSingleton();

    // uvTiles alto: um chão esticado sem repetição não mostra swimming, o
    // olho não tem referência fixa para o notar.
    spawn(scene, "Ground",
          meshMgr.createPlane("shadowlab_ground", kGroundSize, kGroundSize, 80.0f, 40, 40),
          "ShadowLab/GroundGrass", Vec3(0.0f, 0.0f, 0.0f));

    Mesh *box = meshMgr.createBox("shadowlab_box", 1.0f, 1.0f, 1.0f);
    Mesh *sphere = meshMgr.createSphere("shadowlab_sphere", 0.5f, 24, 32);
    Mesh *cylinder = meshMgr.createCylinder("shadowlab_cylinder", 0.5f, 1.0f, 24);
    Mesh *cone = meshMgr.createCone("shadowlab_cone", 0.5f, 1.0f, 24);
    Mesh *torus = meshMgr.createTorus("shadowlab_torus", 1.0f, 0.3f, 32, 16);

    // Corredor de pilares a afastar-se em -Z, com o espaçamento a crescer.
    // É a régua do demo: cobre as quatro cascatas de uma vez, por isso a
    // perda de nitidez de uma cascata para a seguinte vê-se lado a lado no
    // mesmo objecto repetido, e a costura da fronteira cai algures no meio.
    float z = -20.0f;
    float step = 12.0f;
    for (int i = 0; i < 18 && z > -kGroundSize * 0.5f; ++i)
    {
        const float h = 14.0f;
        for (int side = -1; side <= 1; side += 2)
        {
            char name[32];
            snprintf(name, sizeof(name), "Pillar%d_%d", i, side);
            spawn(scene, name, cylinder, "ShadowLab/Pillar",
                  Vec3(side * 18.0f, h * 0.5f, z), Vec3(3.0f, h, 3.0f));
        }
        z -= step;
        step *= 1.18f;
    }

    // Travessas por cima do corredor: sombra fina e comprida projectada de
    // alto, o caso que perde primeiro quando a resolução da cascata baixa.
    for (int i = 0; i < 6; ++i)
    {
        char name[32];
        snprintf(name, sizeof(name), "Beam%d", i);
        spawn(scene, name, box, "ShadowLab/Terracotta",
              Vec3(0.0f, 15.0f, -25.0f - i * 26.0f), Vec3(40.0f, 1.2f, 2.0f));
    }

    // Objectos soltos pelo plano todo, incluindo bem para lá do corredor:
    // dão receptores e projectores nas cascatas exteriores, onde o fit erra
    // com mais facilidade por ter menos geometria a apertá-lo.
    Rng rng;
    const char *palette[] = {"ShadowLab/Chalk", "ShadowLab/Teal",
                             "ShadowLab/Terracotta", "ShadowLab/Metal"};
    for (int i = 0; i < 70; ++i)
    {
        const float radius = 40.0f + rng.next(0.0f, kGroundSize * 0.45f);
        const float angle = rng.next(0.0f, 6.2831853f);
        const Vec3 pos(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
        const char *material = palette[int(rng.next(0.0f, 3.999f))];
        const float s = rng.next(2.0f, 9.0f);

        char name[32];
        snprintf(name, sizeof(name), "Prop%d", i);
        switch (i % 4)
        {
        case 0:
            spawn(scene, name, box, material,
                  Vec3(pos.x, s * 0.5f, pos.z), Vec3(s, s, s));
            break;
        case 1:
            spawn(scene, name, sphere, material,
                  Vec3(pos.x, s * 0.5f, pos.z), Vec3(s, s, s));
            break;
        case 2:
            spawn(scene, name, cone, material,
                  Vec3(pos.x, s * 0.5f, pos.z), Vec3(s * 0.8f, s * 1.6f, s * 0.8f));
            break;
        default:
            // Deitado, a pairar: o buraco no meio do toro é o teste mais
            // duro à resolução da cascata e a sombra não toca no objecto,
            // por isso o peter-panning fica óbvio.
            spawn(scene, name, torus, material,
                  Vec3(pos.x, s * 0.9f, pos.z), Vec3(s * 0.5f, s * 0.5f, s * 0.5f))
                ->setRotation(Quaternion::FromAxisAngle(Vec3(1, 0, 0), (float)M_PI * 0.5f));
            break;
        }
    }

    // Duas paredes compridas e baixas junto à câmara: a sombra de um plano
    // vertical sobre um plano horizontal é a forma mais limpa de ler acne -
    // qualquer listra na zona iluminada é bias a menos, e não textura.
    spawn(scene, "WallA", box, "ShadowLab/Chalk",
          Vec3(-45.0f, 5.0f, 10.0f), Vec3(1.5f, 10.0f, 70.0f));
    spawn(scene, "WallB", box, "ShadowLab/Chalk",
          Vec3(45.0f, 3.0f, -10.0f), Vec3(1.5f, 6.0f, 50.0f));

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    float lambda = scene.getShadows().getSplitLambda();
    // Aqui o céu está aberto de todos os lados, por isso o IBL sozinho já
    // chega e a fill arranca a zero - é o contraste com o Sponza, onde as
    // paredes do átrio não vêem céu e sem fill vão a preto. Comparar os dois
    // com o mesmo par de teclas é o ponto.
    // Plano de 800 e câmara com far 900, por isso aqui as duas distâncias já
    // quase coincidem - o knob está cá para se comparar com o Sponza, onde
    // não coincidem nada.
    float shadowDistance = 0.0f;
    scene.getShadows().setMaxDistance(shadowDistance);
    float ambientFill = 0.0f;
    float envIntensity = scene.getEnvironmentIntensity();
    float constantBiasScale = 1.0f;
    float normalOffsetScale = 1.0f;
    bool blend = true;
    bool cascadeTint = false;

    while (device.isOpen())
    {
        device.update();
        float dt = device.getDeltaTime();
        if (device.isMinimized())
            continue;

        using namespace Aurora::Platform;
        SceneShadows &shadows = scene.getShadows();

        if (Input::IsKeyPressed(KEY_H))
        {
            if (shadows.isEnabled()) shadows.disable();
            else shadows.enable(resolution, cascades);
        }
        if (Input::IsKeyPressed(KEY_C))
        {
            cascadeTint = !cascadeTint;
            renderSystem.setDebugShowCascades(cascadeTint);
        }
        if (Input::IsKeyPressed(KEY_F))
            shadows.setFitMode(shadows.getFitMode() == SceneShadows::FIT_SIMPLE
                                   ? SceneShadows::FIT_FOCUSED
                                   : SceneShadows::FIT_SIMPLE);
        if (Input::IsKeyPressed(KEY_R))
        {
            resolution = resolution >= 4096 ? 1024 : resolution * 2;
            shadows.enable(resolution, cascades);
        }
        for (int i = 0; i < 4; ++i)
        {
            if (Input::IsKeyPressed(static_cast<KeyCode>(KEY_ONE + i)))
            {
                cascades = i + 1;
                shadows.enable(resolution, cascades);
            }
        }
        if (Input::IsKeyDown(KEY_J)) constantBiasScale -= dt * 1.5f;
        if (Input::IsKeyDown(KEY_K)) constantBiasScale += dt * 1.5f;
        if (Input::IsKeyDown(KEY_N)) normalOffsetScale -= dt * 1.5f;
        if (Input::IsKeyDown(KEY_M)) normalOffsetScale += dt * 1.5f;
        if (constantBiasScale < 0.0f) constantBiasScale = 0.0f;
        if (normalOffsetScale < 0.0f) normalOffsetScale = 0.0f;

        if (Input::IsKeyDown(KEY_G)) ambientFill -= dt * 0.6f;
        if (Input::IsKeyDown(KEY_T)) ambientFill += dt * 0.6f;
        if (ambientFill < 0.0f) ambientFill = 0.0f;
        scene.setAmbientFill(ambientFill);

        // Passo largo de propósito: a 0.8/s uma tecla tocada mexia 0.05 e o
        // ecrã não mudava nada, o que se lê como "isto não faz nada" em vez de
        // "andei pouco". A 2/s vai-se de 0 a 4 em dois segundos.
        // 0 é "desligado" e não um valor na escala - ver a nota igual no
        // SponzaDemo.
        if (Input::IsKeyPressed(KEY_X) && shadowDistance <= 0.0f)
            shadowDistance = camera->getFarClip();
        if (shadowDistance > 0.0f)
        {
            if (Input::IsKeyDown(KEY_Z)) shadowDistance -= dt * shadowDistance;
            if (Input::IsKeyDown(KEY_X)) shadowDistance += dt * shadowDistance;
            if (shadowDistance < 10.0f) shadowDistance = 0.0f;
        }
        shadows.setMaxDistance(shadowDistance);

        if (Input::IsKeyDown(KEY_V)) envIntensity -= dt * 2.0f;
        if (Input::IsKeyDown(KEY_Y)) envIntensity += dt * 2.0f;
        if (envIntensity < 0.0f) envIntensity = 0.0f;
        if (envIntensity > 4.0f) envIntensity = 4.0f;
        scene.setEnvironmentIntensity(envIntensity);

        if (Input::IsKeyDown(KEY_LEFT_BRACKET))  lambda -= dt * 0.5f;
        if (Input::IsKeyDown(KEY_RIGHT_BRACKET)) lambda += dt * 0.5f;
        if (lambda < 0.0f) lambda = 0.0f;
        if (lambda > 1.0f) lambda = 1.0f;
        shadows.setSplitLambda(lambda);

        if (Input::IsKeyPressed(KEY_B)) blend = !blend;

        if (Input::IsKeyDown(KEY_LEFT))  scene.setSunHour(scene.getSunHour() - dt + 24.0f);
        if (Input::IsKeyDown(KEY_RIGHT)) scene.setSunHour(scene.getSunHour() + dt);

        // Os três knobs vivem no CascadedShadowMap, que é recriado sempre que
        // a resolução ou o número de cascatas muda - por isso reaplicam-se
        // aqui todos os frames em vez de uma vez no arranque.
        if (CascadedShadowMap *csm = shadows.getShadowMap())
        {
            csm->setConstantBiasScale(constantBiasScale);
            csm->setNormalOffsetBiasScale(normalOffsetScale);
            csm->setBlendBandFraction(blend ? 0.15f : 0.0f);
        }

        scene.update(dt);

        int width = device.getWidth();
        int height = device.getHeight();
        if (height <= 0)
            continue;

        renderSystem.resetFrameStats();
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        renderSystem.clear();
        int total = 0;
        int drawn = scene.render(renderSystem, width / static_cast<float>(height), &total);

        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);

        char line[256];
        snprintf(line, sizeof(line), "FPS %d  %d/%d desenhados  hora %.1f",
                 device.getFPS(), drawn, total, scene.getSunHour());
        batch.DrawText(10.0f, 10.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[H] sombras %s  [C] tint %s  [F] fit %s  [B] blend %s  [R] %dx%d  [1-4] %d cascatas",
                 shadows.isEnabled() ? "on" : "off", cascadeTint ? "on" : "off",
                 shadows.getFitMode() == SceneShadows::FIT_SIMPLE ? "simple" : "focused",
                 blend ? "on" : "off", resolution, resolution, cascades);
        batch.DrawText(10.0f, 30.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[J/K] bias const %.2f   [N/M] normal offset %.2f   [ [ / ] ] lambda %.2f",
                 constantBiasScale, normalOffsetScale, lambda);
        batch.DrawText(10.0f, 50.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[G/T] ambient fill %.2f   [V/Y] env intensity %.2f   [Z/X] shadow dist %.0f",
                 ambientFill, envIntensity, shadowDistance);
        batch.DrawText(10.0f, 70.0f, 16.0f, line);

        // As divisões em profundidade de vista são o número que explica tudo
        // o resto: uma costura visível está sempre num destes valores, e um
        // lambda mau lê-se aqui antes de se ver no ecrã.
        if (CascadedShadowMap *csm = shadows.getShadowMap())
        {
            char *cursor = line;
            cursor += snprintf(cursor, sizeof(line), "splits");
            for (int i = 0; i <= csm->getNumCascades(); ++i)
                cursor += snprintf(cursor, sizeof(line) - (cursor - line), " %.0f", csm->getSplitDepth(i));
            batch.DrawText(10.0f, 90.0f, 16.0f, line);
        }

        batch.EndFrame();
        batch.DrawRenderBatch();

        device.flip();
    }

    batch.Shutdown();
    MeshManager::getSingleton().removeAll();
    device.destroy();
    return 0;
}
