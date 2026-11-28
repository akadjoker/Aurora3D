/** ****************************************************************************
  SponzaDemo - o palácio Sponza, o cenário padrão da indústria para testar
  iluminação. É o teste real do caminho PBR: 25 materiais, normal maps
  autorados (_ddn), muitas superfícies e um interior com aberturas para o céu.

  O ficheiro tem 393 grupos mas só 25 materiais, por isso é carregado agrupado
  por material (splitByObject=false) - 25 submeshes em vez de 393, e cada uma
  liga-se sozinha ao seu material a partir de sponza.materials.json (gerado do
  .mtl por tools/mtl_to_materials.py).

  Nada aqui escolhe shaders: os materiais não nomeiam programas, e o
  MeshManager resolve a biblioteca companheira.

  RMB para olhar, WASD para andar. U alterna unlit.

  Os knobs das sombras são os mesmos do CascadeShadowDemo, para o mesmo
  ajuste se poder ler aqui e lá:
    H sombras   C tint por cascata   F fit simple/focused   B blend band
    1-4 nº de cascatas               R resolução 1024/2048/4096
    J/K bias constante  -/+          N/M normal-offset bias  -/+
    O/P split lambda                 setas esq/dir hora do sol
    G/T ambient fill  -/+            V/Y intensidade do ambiente  -/+
    Z/X distância das sombras  -/+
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
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/Platform/Input.h"

#include <cstdio>

using namespace Aurora;
using namespace Aurora::Scene;

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora SponzaDemo", 1280, 720))
    {
        Log::error("Failed to create window");
        return 1;
    }
    RenderSystem &renderSystem = device.getRenderSystem();

#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models");
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models/sponza");

    Aurora::Scene::Scene scene;

    // A cena mede 3720 x 1556 x 2288 unidades (medido no .obj), com o chão a
    // y=-126. A câmara arranca ao nível do piso, a olhar pelo átrio.
    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(1100.0f, 180.0f, -45.0f));
    camGo->lookAt(Vec3(0.0f, 250.0f, -45.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(1.0f);
    camera->setFarClip(6000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(400.0f);
    scene.setActiveCamera(camera);

    // Meio-dia: o Sponza é um pátio aberto, a luz entra por cima.
    scene.setSunHour(11.3f);
    scene.setAmbientColour(Vec3(0.25f, 0.27f, 0.32f));
    // O ambiente HDR passa a ser a luz indirecta E o ceu. E o que da cor as
    // zonas em sombra em vez do cinzento chapado do setAmbientColour().
    scene.setEnvironment("textures/hdr/dresden_square.hdr");
    // ...só que o átrio é fundo e estreito: as paredes de baixo só vêem uma
    // nesga de céu, o irradiance map dá-lhes quase nada, e assim que a sombra
    // corta o sol ficam pretas - e o setAmbientColour acima não as levanta,
    // porque montar um environment substitui o ambiente chapado em vez de o
    // somar. A fill devolve-o como piso, escalado pelo AO (ver
    // Scene::setAmbientFill).
    float ambientFill = 0.05f;
    float envIntensity = 1.0f;
    scene.setAmbientFill(ambientFill);
    scene.setEnvironmentIntensity(envIntensity);

    int resolution = 1024;
    int cascades = 4;
    float lambda = 0.95f;
    float constantBiasScale = 0.25f;
    float normalOffsetScale = 0.80f;
    bool blend = false;
    bool cascadeTint = false;
    // 0 = as cascatas vão até ao far clip da câmara, como sempre foram.
    // Encurtar isto para 1500 foi testado e saiu pior, por isso fica
    // desligado por omissão; Z/X continua lá para se experimentar.
    float shadowDistance = 0.0f;
    scene.getShadows().setMaxDistance(shadowDistance);
    scene.getShadows().enable(resolution, cascades);
    scene.getShadows().setFitMode(Aurora::Scene::SceneShadows::FIT_FOCUSED);
    scene.getShadows().setSplitLambda(lambda);

    MeshManager &meshMgr = MeshManager::getSingleton();
 
    Mesh *sponza = nullptr;
    if (FileSystem::getSingleton().exists("sponza/sponza_cache.mcf"))
    {
        sponza = meshMgr.load("sponza", "sponza/sponza_cache.mcf");
    }
    else
    {
        // splitByObject=false: agrupa por material em vez de por objeto, o que
        // dá 25 submeshes em vez de 393 - menos draw calls, uma por material.
        sponza = meshMgr.load("sponza", "sponza/sponza.obj", nullptr, false);
        // A leitura passa pelos search paths, a escrita não - um caminho
        // relativo iria parar ao cwd do binário, não aos assets.
        const std::string cachePath =
            std::string(AURORA_ENGINE_ASSET_DIR) + "/models/sponza/sponza_cache.mcf";
        if (sponza && !meshMgr.save(sponza, cachePath))
            Log::warning("SponzaDemo: não consegui gravar a cache (segue com o .obj)");
    }
    if (!sponza)
    {
        Log::error("SponzaDemo: falhou a carregar a mesh do Sponza");
        return 1;
    }
    Log::info("SponzaDemo: %zu submesh(es)", sponza->getSubMeshes().size());

    GameObject *go = scene.create("Sponza");
    go->addComponent<MeshRenderer>()->setMesh(sponza);
    go->setRotation(Quaternion::FromAxisAngle(Vec3(0, 1, 0), -90.0f * (float)M_PI / 180.0f));
    //go->setScale(Vec3(0.1f, 0.1f, 0.1f));
    

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    while (device.isOpen())
    {
        device.update();
        float dt = device.getDeltaTime();
        if (device.isMinimized())
            continue;

        using namespace Aurora::Platform;
        Aurora::Scene::SceneShadows &shadows = scene.getShadows();

        if (Input::IsKeyPressed(KEY_U))
            scene.setRenderMode(scene.getRenderMode() == Aurora::Scene::Scene::RM_LIT
                                    ? Aurora::Scene::Scene::RM_UNLIT
                                    : Aurora::Scene::Scene::RM_LIT);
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
            shadows.setFitMode(shadows.getFitMode() == Aurora::Scene::SceneShadows::FIT_SIMPLE
                                   ? Aurora::Scene::SceneShadows::FIT_FOCUSED
                                   : Aurora::Scene::SceneShadows::FIT_SIMPLE);
        if (Input::IsKeyPressed(KEY_B)) blend = !blend;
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

        // Os dois níveis de luz indirecta: a fill levanta o que o IBL deixou
        // a preto, a intensidade do ambiente escala o IBL todo. Qual dos dois
        // resolve uma zona escura diz logo se o problema é o HDR ser fraco ou
        // a geometria não ver céu nenhum.
        if (Input::IsKeyDown(KEY_G)) ambientFill -= dt * 0.6f;
        if (Input::IsKeyDown(KEY_T)) ambientFill += dt * 0.6f;
        if (ambientFill < 0.0f) ambientFill = 0.0f;
        scene.setAmbientFill(ambientFill);

        // Passo largo de propósito: a 0.8/s uma tecla tocada mexia 0.05 e o
        // ecrã não mudava nada, o que se lê como "isto não faz nada" em vez de
        // "andei pouco". A 2/s vai-se de 0 a 4 em dois segundos.
        // Escala com o valor actual: a 1500 um passo fixo de 100/s era lento
        // de mais, a 100 era grosseiro de mais.
        // 0 é "desligado" e não um valor na escala, por isso X parte do far
        // clip da câmara em vez de multiplicar zero, e Z desliga outra vez
        // ao chegar ao fundo em vez de encalhar no mínimo.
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

        if (Input::IsKeyDown(KEY_P))  lambda -= dt * 0.5f;
        if (Input::IsKeyDown(KEY_O)) lambda += dt * 0.5f;
        if (lambda < 0.0f) lambda = 0.0f;
        if (lambda > 1.0f) lambda = 1.0f;
        shadows.setSplitLambda(lambda);

        // O CascadedShadowMap é recriado sempre que a resolução ou o número
        // de cascatas muda, por isso os três knobs reaplicam-se todos os
        // frames em vez de uma vez no arranque.
        if (CascadedShadowMap *csm = shadows.getShadowMap())
        {
            csm->setConstantBiasScale(constantBiasScale);
            csm->setNormalOffsetBiasScale(normalOffsetScale);
            csm->setBlendBandFraction(blend ? 0.15f : 0.0f);
        }

        if (Input::IsKeyDown(KEY_LEFT))  scene.setSunHour(scene.getSunHour() - dt * 2.0f + 24.0f);
        if (Input::IsKeyDown(KEY_RIGHT)) scene.setSunHour(scene.getSunHour() + dt * 2.0f);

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
        snprintf(line, sizeof(line), "FPS: %d  %d/%d desenhados  hora %.1f  [U] %s  [H] sombras %s",
                 device.getFPS(), drawn, total, scene.getSunHour(),
                 scene.getRenderMode() == Aurora::Scene::Scene::RM_UNLIT ? "unlit" : "lit",
                 scene.getShadows().isEnabled() ? "on" : "off");
        batch.DrawText(10.0f, 10.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[C] tint %s  [F] fit %s  [B] blend %s  [R] %dx%d  [1-4] %d cascatas",
                 cascadeTint ? "on" : "off",
                 shadows.getFitMode() == Aurora::Scene::SceneShadows::FIT_SIMPLE ? "simple" : "focused",
                 blend ? "on" : "off", resolution, resolution, cascades);
        batch.DrawText(10.0f, 30.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[J/K] bias const %.2f   [N/M] normal offset %.2f   [ O/P ] lambda %.2f",
                 constantBiasScale, normalOffsetScale, lambda);
        batch.DrawText(10.0f, 50.0f, 16.0f, line);

        snprintf(line, sizeof(line),
                 "[G/T] ambient fill %.2f   [V/Y] env intensity %.2f   [Z/X] shadow dist %.0f",
                 ambientFill, envIntensity, shadowDistance);
        batch.DrawText(10.0f, 70.0f, 16.0f, line);

        // Uma costura visível cai sempre num destes valores - à escala do
        // Sponza (milhares de unidades) é aqui que se vê um lambda mau antes
        // de se procurar o artefacto no ecrã.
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
