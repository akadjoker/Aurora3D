#ifndef __Aurora_Scene_Loaders_MCFWriter_H__
#define __Aurora_Scene_Loaders_MCFWriter_H__

#include <string>

namespace Aurora { class Mesh; }

namespace Aurora { namespace Scene {

bool WriteMCFMesh(const Mesh* mesh, const std::string& path);

} }

#endif
