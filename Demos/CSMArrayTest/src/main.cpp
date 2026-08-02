/** ****************************************************************************
  CSMArrayTest - Fase 1 smoke test for the CSM infrastructure (see
  /home/djoker/.claude/plans/glowing-sprouting-umbrella.md).

  Creates a GL_TEXTURE_2D_ARRAY with 2 layers, clears layer 0 to red and
  layer 1 to green via glFramebufferTextureLayer (TextureBuffer's new
  layer-attach constructor), then displays whichever layer is selected
  through a fullscreen pass sampling sampler2DArray. Proves layered FBO
  attachment + indexed array sampling both work, in isolation from any
  shadow-mapping logic, before CascadedShadowMap is built on top of it.

  Keys: SPACE toggles between layer 0 (red) and layer 1 (green).
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Texture.h"
#include "Aurora/TextureBuffer.h"
#include "Aurora/FrameBufferObject.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/PostProcess.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "SDLPlatformWindow.h"

using namespace Aurora;

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("CSMArrayTest - SPACE: toggle layer 0(red)/1(green)", 800, 600, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    // Demos run from bin/ (CMAKE_RUNTIME_OUTPUT_DIRECTORY) - shared engine
    // shaders live in the top-level assets/shaders/, same convention as
    // ShadowsDemo.
    FileSystem::getSingleton().addSearchPath("../assets");

    // ----- Build the 2-layer array texture and clear each layer through the
    // new layer-attach TextureBuffer constructor -----
    const int kArrayW = 256, kArrayH = 256;
    Texture arrayTex("csmArrayTestTex", TEX_TYPE_2D_ARRAY);
    // Default filter is trilinear (needs mipmaps); createArrayBuffer() never
    // generates any, so a mipmap-incomplete array texture would sample as
    // black regardless of what was cleared into it. Must set this before
    // create*().
    arrayTex.setFilter(TFO_BILINEAR);
    if (!arrayTex.createArrayBuffer(kArrayW, kArrayH, /*layers=*/2, PF_R8G8B8A8))
    {
        Log::error("createArrayBuffer failed");
        return 1;
    }

    {
        FrameBufferObject fbo;
        fbo.create();

        TextureBuffer layer0(arrayTex.getHandle(), /*level=*/0, /*layer=*/0, kArrayW, kArrayH);
        fbo.attachColour(layer0, 0);
        fbo.setDrawBuffers(1);
        if (!fbo.checkComplete())
        {
            Log::error("Layer 0 FBO incomplete");
            return 1;
        }
        fbo.bind();
        glViewport(0, 0, kArrayW, kArrayH);
        glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        TextureBuffer layer1(arrayTex.getHandle(), /*level=*/0, /*layer=*/1, kArrayW, kArrayH);
        fbo.attachColour(layer1, 0);
        if (!fbo.checkComplete())
        {
            Log::error("Layer 1 FBO incomplete");
            return 1;
        }
        fbo.bind();
        glViewport(0, 0, kArrayW, kArrayH);
        glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        FrameBufferObject::unbind();
        fbo.release();
    }

    // ----- Display pass: fullscreen triangle sampling sampler2DArray -----
    std::string vs = FileSystem::getSingleton().readText("shaders/csm_test_fullscreen.vert");
    std::string fs = FileSystem::getSingleton().readText("shaders/csm_test_array_display.frag");
    if (vs.empty() || fs.empty())
    {
        Log::error("Failed to load shaders");
        return 1;
    }
    GpuProgramManager::getSingleton().createProgram("csmtest_vs", vs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("csmtest_fs", fs, GpuProgram::FRAGMENT_PROGRAM);

    Material* mat = MaterialManager::getSingleton().create("CSMArrayDisplay");
    Pass* pass = mat->createTechnique()->createPass();
    pass->setVertexProgram("csmtest_vs");
    pass->setFragmentProgram("csmtest_fs");
    pass->addTextureUnit(0, &arrayTex, "uArrayTex");

    int currentLayer = 0;
    Log::info("CSMArrayTest: layer 0 = red, layer 1 = green. SPACE to toggle.");

    while (window.isOpen())
    {
        window.pollEvents();
        if (window.isMinimized()) continue;

        if (Input::IsKeyPressed(KEY_SPACE))
        {
            currentLayer = 1 - currentLayer;
            Log::info("Displaying layer %d (%s)", currentLayer, currentLayer == 0 ? "red" : "green");
        }

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.05f, 0.05f, 0.08f, 1.0f);
        renderSystem.clear();

        pass->getFragmentProgramParameters()->setNamedConstant("uLayer", static_cast<float>(currentLayer));
        renderSystem.renderFullscreenPass(pass);

        window.swapBuffers();
    }

    arrayTex.release();
    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
