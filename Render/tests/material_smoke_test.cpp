#include "Aurora/Material.h"
#include <cstdio>

using namespace Aurora;

namespace
{
int gFailures = 0;

void check(bool condition, const char* message)
{
    if (condition)
    {
        std::printf("  ok   %s\n", message);
        return;
    }
    std::printf("  FAIL %s\n", message);
    ++gFailures;
}

void testForwardConvenienceTechnique()
{
    std::printf("-- forward convenience technique --\n");
    Material material("forward");
    Technique* first = material.createTechnique();
    Technique* second = material.createTechnique();
    first->createPass();

    check(first == second, "repeated convenience creation preserves the technique");
    check(material.getTechniques().size() == 1, "convenience API does not leak techniques");
    check(first->getScheme() == Technique::SCHEME_FORWARD, "regular materials are Forward");
    check(material.getTechnique() == first, "unqualified lookup selects Forward");
}

void testSchemedTechniques()
{
    std::printf("-- schemed techniques --\n");
    Material material("multi_pipeline");
    Technique* forward = material.createTechnique(Technique::SCHEME_FORWARD, "main_forward");
    Technique* gbuffer = material.createTechnique(Technique::SCHEME_GBUFFER, "main_gbuffer");
    Technique* shadow = material.createTechnique(Technique::SCHEME_SHADOW, "sun_shadow");
    Pass* forwardPass = forward->createPass();
    gbuffer->createPass();
    shadow->createPass();

    check(material.getTechniques().size() == 3, "one material owns pipeline-specific techniques");
    check(material.createTechnique(Technique::SCHEME_FORWARD) == forward &&
          material.getTechniques().size() == 3,
          "a scheme has one deterministic technique");
    check(material.getTechnique(Technique::SCHEME_FORWARD, false) == forward,
          "forward selection is exact");
    check(material.getTechnique(Technique::SCHEME_GBUFFER, false) == gbuffer,
          "G-buffer selection is exact");
    check(material.getTechnique(Technique::SCHEME_DEPTH_ONLY, false) == nullptr,
          "strict selection does not execute an incompatible technique");
    check(material.getTechnique(Technique::SCHEME_DEPTH_ONLY) == nullptr,
          "strict selection is the default contract");
    check(material.getBestPass(Technique::SCHEME_FORWARD, false) == forwardPass,
          "best pass is selected from the requested scheme");
}

void testClonePreservesSchemes()
{
    std::printf("-- clone --\n");
    Material source("source");
    Technique* forward = source.createTechnique(Technique::SCHEME_FORWARD, "forward");
    Pass* sourcePass = forward->createPass();
    sourcePass->setDepthWrite(false);
    source.createTechnique(Technique::SCHEME_GBUFFER, "gbuffer")->createPass();

    Material* clone = source.clone("clone");
    Technique* clonedForward = clone->getTechnique(Technique::SCHEME_FORWARD, false);
    check(clone->getTechniques().size() == 2, "clone preserves every technique");
    check(clonedForward && clonedForward->getName() == "forward", "clone preserves technique metadata");
    check(clonedForward && clonedForward->getPasses()[0] != sourcePass,
          "clone owns independent passes");
    check(clonedForward && !clonedForward->getPasses()[0]->getDepthWrite(),
          "clone preserves pass state");
    delete clone;
}

void testManagerIdentity()
{
    std::printf("-- manager identity --\n");
    MaterialManager& manager = MaterialManager::getSingleton();
    Material* first = manager.create("material_smoke_identity");
    Material* second = manager.create("material_smoke_identity");
    check(first == second, "creating the same resource name is idempotent");

    Material* clone = manager.clone("material_smoke_identity", "material_smoke_clone");
    check(clone != nullptr, "clone registers a new material name");
    check(manager.clone("material_smoke_identity", "material_smoke_clone") == nullptr,
          "clone refuses to overwrite an existing resource");
    manager.remove("material_smoke_clone");
    manager.remove("material_smoke_identity");
}
}

int main()
{
    testForwardConvenienceTechnique();
    testSchemedTechniques();
    testClonePreservesSchemes();
    testManagerIdentity();

    if (gFailures == 0)
    {
        std::printf("\nMaterialSmokeTest: all checks passed\n");
        return 0;
    }
    std::printf("\nMaterialSmokeTest: %d check(s) failed\n", gFailures);
    return 1;
}
